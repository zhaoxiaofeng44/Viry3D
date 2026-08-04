/*
* Viry3D Rendering Showcase Demo
*
* Deliberately minimal scene, used as the baseline for diagnosing the framing /
* distortion problem: one straight-ahead camera with engine-default projection
* settings and no post processing at all, so anything wrong on screen comes from
* the plain forward render.
*   - character model at the origin on a slow turntable
*   - grid floor drawn as thin lit slabs, so the grid receives shadows
*   - a ring of primitives (sphere / cube / capsule / cylinder) with varying
*     metallic / roughness values
*   - ambient light (Light::SetAmbientColor) plus a key / fill / rim light rig
*
* Absent on purpose: skybox, background geometry, post-process chain, HDR render
* target, frustum culling, and any second camera over the 3D view. The on-screen
* label reports the live projection inputs (target size, aspect, fov, viewport).
*
* Keys: F5 pause the turntable.
*/

#pragma once

#include "AppInclude.h"
#include "graphics/SkinnedMeshRenderer.h"
#include "graphics/Texture.h"
#include "graphics/Material.h"
#include "graphics/Mesh.h"
#include <cmath>

namespace Viry3D
{
namespace Showcase
{
    class AppShowcaseDemo : public AppImplement
    {
    public:
        Camera* m_camera = nullptr;

        Ref<GameObject> m_turntable;
        Ref<GameObject> m_model;
        float m_turntable_yaw = 0;
        bool m_turntable_paused = false;

        Ref<Texture> m_brdf_lut;
        Ref<Texture> m_env_cubemap;

        // emissive markers bob so the bloom pass has something moving to pick up
        struct Marker
        {
            Ref<Transform> transform;
            float base_y = 0;
            float phase = 0;
        };
        Vector<Marker> m_markers;

        Label* m_fps_label = nullptr;
        Label* m_state_label = nullptr;

        AppShowcaseDemo()
        {
            this->WarmupShaders();
            this->GenerateBRDFLut();
            this->GenerateEnvCubemap();
            this->InitCamera();
            this->InitLights();
            this->InitFloor();
            this->InitModel();
            this->InitProps();
            this->InitUI();
            this->RefreshStateLabel();
            Log("Showcase: init done");
        }

        // ─────────────── Lookup textures ───────────────

        //  Split-sum BRDF lookup for the IBL specular term: x = scale, y = bias,
        //  indexed by (NdotV, roughness).
        void GenerateBRDFLut()
        {
            const int size = 128;
            ByteBuffer pixels(size * size * 4);
            for (int y = 0; y < size; ++y)
            {
                float roughness = (y + 0.5f) / size;
                for (int x = 0; x < size; ++x)
                {
                    float NdotV = (x + 0.5f) / size;
                    float a = roughness * roughness;
                    float a2 = a * a;
                    float scale = 0, bias = 0;
                    const int N = 64;
                    for (int i = 0; i < N; ++i)
                    {
                        float xi1 = (float) i / N;
                        float xi2 = fmodf(xi1 * 12.9898f, 1.0f);
                        float phi = 2.0f * 3.14159265f * xi2;
                        float cos_theta = sqrtf((1.0f - xi1) / (1.0f + (a2 - 1.0f) * xi1));
                        float sin_theta = sqrtf(1.0f - cos_theta * cos_theta);
                        float Hx = sin_theta * cosf(phi);
                        float Hz = cos_theta;
                        float VdotH = NdotV * Hz + sqrtf(1.0f - NdotV * NdotV) * Hx;
                        if (VdotH < 0) VdotH = 0;
                        float NdotL = 2.0f * VdotH * Hz - NdotV;
                        if (NdotL < 0) continue;
                        float k = a * 0.5f;
                        float G = (NdotV / (NdotV * (1.0f - k) + k)) * (NdotL / (NdotL * (1.0f - k) + k));
                        float vis = G * VdotH / (cos_theta * NdotV + 0.001f);
                        float Fc = powf(1.0f - VdotH, 5.0f);
                        scale += vis * (1.0f - Fc);
                        bias += vis * Fc;
                    }
                    scale = Mathf::Min(scale / N, 1.0f);
                    bias = Mathf::Min(bias / N, 1.0f);
                    int idx = (y * size + x) * 4;
                    pixels[idx + 0] = (byte) (scale * 255);
                    pixels[idx + 1] = (byte) (bias * 255);
                    pixels[idx + 2] = 0;
                    pixels[idx + 3] = 255;
                }
            }
            m_brdf_lut = Texture::CreateTexture2DFromMemory(
                pixels, size, size, TextureFormat::R8G8B8A8,
                FilterMode::Linear, SamplerAddressMode::ClampToEdge, false);
        }

        //  Achromatic studio dome: brighter above, darker below. Kept grey on
        //  purpose — a tinted environment shifts the albedo of every material.
        void GenerateEnvCubemap()
        {
            const int size = 32;
            int face_size = size * size * 4;
            ByteBuffer pixels(face_size * 6);
            Vector<int> face_offsets(6);
            for (int face = 0; face < 6; ++face)
            {
                face_offsets[face] = face * face_size;
                for (int y = 0; y < size; ++y)
                {
                    for (int x = 0; x < size; ++x)
                    {
                        float u = (float) x / (size - 1) * 2.0f - 1.0f;
                        float v = (float) y / (size - 1) * 2.0f - 1.0f;
                        float dx = 0, dy = 0, dz = 0;
                        switch (face)
                        {
                            case 0: dx= 1; dy=-v; dz=-u; break;
                            case 1: dx=-1; dy=-v; dz= u; break;
                            case 2: dx= u; dy= 1; dz= v; break;
                            case 3: dx= u; dy=-1; dz=-v; break;
                            case 4: dx= u; dy=-v; dz= 1; break;
                            case 5: dx=-u; dy=-v; dz=-1; break;
                        }
                        dy /= sqrtf(dx * dx + dy * dy + dz * dz);
                        float grey = 0.30f + (dy * 0.5f + 0.5f) * 0.55f;
                        int idx = face * face_size + (y * size + x) * 4;
                        pixels[idx + 0] = (byte) (grey * 255);
                        pixels[idx + 1] = (byte) (grey * 255);
                        pixels[idx + 2] = (byte) (grey * 255);
                        pixels[idx + 3] = 255;
                    }
                }
            }
            m_env_cubemap = Texture::CreateCubemap(size,
                TextureFormat::R8G8B8A8, FilterMode::Linear,
                SamplerAddressMode::ClampToEdge, false);
            m_env_cubemap->UpdateCubemap(pixels, 0, face_offsets);
        }

        Ref<Texture> MakeSolidTexture(const Color& c)
        {
            const int size = 4;
            ByteBuffer pixels(size * size * 4);
            for (int i = 0; i < size * size; ++i)
            {
                pixels[i * 4 + 0] = (byte) (c.r * 255);
                pixels[i * 4 + 1] = (byte) (c.g * 255);
                pixels[i * 4 + 2] = (byte) (c.b * 255);
                pixels[i * 4 + 3] = 255;
            }
            return Texture::CreateTexture2DFromMemory(
                pixels, size, size, TextureFormat::R8G8B8A8,
                FilterMode::Nearest, SamplerAddressMode::ClampToEdge, false);
        }

        //  No post chain here, so HDR_ON stays off and the PBR shader applies its
        //  own ACES curve. These are exactly the variants Light::CullRenderers
        //  selects for the lights in this scene.
        void WarmupShaders()
        {
            Vector<std::pair<String, Vector<String>>> combos;

            combos.Add({ "PBR_Fighting", { } });
            combos.Add({ "PBR_Fighting", { "RECIEVE_SHADOW_ON" } });
            combos.Add({ "PBR_Fighting", { "LIGHT_ADD_ON" } });
            combos.Add({ "PBR_Fighting", { "RECIEVE_SHADOW_ON", "LIGHT_ADD_ON" } });
            combos.Add({ "PBR_Fighting", { "SKIN_ON" } });
            combos.Add({ "PBR_Fighting", { "SKIN_ON", "RECIEVE_SHADOW_ON" } });
            combos.Add({ "PBR_Fighting", { "SKIN_ON", "LIGHT_ADD_ON" } });
            combos.Add({ "PBR_Fighting", { "SKIN_ON", "RECIEVE_SHADOW_ON", "LIGHT_ADD_ON" } });
            combos.Add({ "ShadowMap", { } });
            combos.Add({ "ShadowMap", { "SKIN_ON" } });
            combos.Add({ "Blit", { } });

            Shader::Warmup(combos);
        }

        // ─────────────── Camera ───────────────

        void InitCamera()
        {
            auto camera_go = GameObject::Create("MainCamera");
            auto camera = camera_go->AddComponent<Camera>();
            Camera::SetMainCamera(camera);

            //  Simplest possible camera: straight-ahead view down +Z, no rotation,
            //  engine-default field of view and aspect. Everything optional is off
            //  (no post chain, no frustum culling) so what reaches the screen is
            //  just the plain forward render.
            camera->GetTransform()->SetPosition(Vector3(0, 1.0f, -6.0f));
            camera->GetTransform()->SetRotation(Quaternion::Identity());
            camera->SetDepth(0);
            camera->SetCullingMask(1 << 0);
            camera->SetClearColor(Color(0.10f, 0.11f, 0.13f, 1));
            camera->EnableFrustumCulling(false);
            m_camera = camera.get();
        }

        // ─────────────── Lights ───────────────

        void InitLights()
        {
            //  Ambient is the base layer here: with no skybox and no light probes,
            //  a black ambient term leaves every surface facing away from the key
            //  light completely unlit.
            Light::SetAmbientColor(Color(0.42f, 0.44f, 0.48f, 1));

            auto key = GameObject::Create("KeyLight")->AddComponent<Light>();
            key->GetTransform()->SetRotation(Quaternion::Euler(45, 150, 0));
            key->SetType(LightType::Directional);
            key->SetColor(Color(1.0f, 0.97f, 0.92f, 1));
            key->SetIntensity(2.2f);
            key->EnableShadow(true);
            key->SetShadowTextureSize(2048);
            key->SetOrthographicSize(9);
            key->SetNearClip(-12);
            key->SetFarClip(12);
            key->SetCullingMask(1 << 0);

            auto fill = GameObject::Create("FillLight")->AddComponent<Light>();
            fill->GetTransform()->SetPosition(Vector3(-4.0f, 3.0f, -3.5f));
            fill->SetType(LightType::Point);
            fill->SetColor(Color(0.92f, 0.95f, 1.0f, 1));
            fill->SetIntensity(2.4f);
            fill->SetRange(14);
            fill->SetCullingMask(1 << 0);

            auto rim = GameObject::Create("RimLight")->AddComponent<Light>();
            rim->GetTransform()->SetPosition(Vector3(1.5f, 3.2f, 3.5f));
            rim->SetType(LightType::Point);
            rim->SetColor(Color(1.0f, 0.96f, 0.90f, 1));
            rim->SetIntensity(2.6f);
            rim->SetRange(12);
            rim->SetCullingMask(1 << 0);
        }

        // ─────────────── Materials ───────────────

        Ref<Material> MakeMaterial(const Color& color, float metallic, float roughness, float emission = 0.0f)
        {
            auto mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
            mat->SetTexture(MaterialProperty::TEXTURE, Texture::GetSharedWhiteTexture());
            mat->SetTexture("u_normal_map", Texture::GetSharedNormalTexture());
            mat->SetColor(MaterialProperty::COLOR, color);
            mat->SetVector("u_pbr_params", Vector4(metallic, roughness, 1.0f, emission));
            mat->SetVector("u_env_params", Vector4(0.45f, 1.0f, 0, 0));
            if (m_brdf_lut) mat->SetTexture("u_brdf_lut", m_brdf_lut);
            if (m_env_cubemap) mat->SetTexture("u_env_map", m_env_cubemap);
            if (emission > 0)
            {
                mat->SetTexture("u_emission_map", MakeSolidTexture(color));
            }
            return mat;
        }

        Ref<MeshRenderer> AddMesh(const String& name, const String& mesh_path,
                                  const Vector3& pos, const Vector3& scale,
                                  const Ref<Material>& mat, bool cast_shadow = true)
        {
            auto renderer = GameObject::Create(name)->AddComponent<MeshRenderer>();
            renderer->GetTransform()->SetPosition(pos);
            renderer->GetTransform()->SetScale(scale);
            renderer->SetMesh(Resources::LoadMesh(mesh_path));
            renderer->SetMaterial(mat);
            renderer->EnableCastShadow(cast_shadow);
            renderer->EnableRecieveShadow(true);
            return renderer;
        }

        // ─────────────── Grid floor ───────────────

        //  A dark base plane with thin bright slabs laid on top as grid lines.
        //  Slabs are real geometry rather than a line primitive so they take part
        //  in lighting and receive the character's shadow.
        void InitFloor()
        {
            const float half_extent = 8.0f;   // floor spans [-8, 8] on both axes
            const float cell = 1.0f;
            const float line_width = 0.02f;
            const float line_y = 0.006f;      // just above the base plane

            auto base_mat = MakeMaterial(Color(0.16f, 0.17f, 0.19f, 1), 0.0f, 0.85f);
            auto plane = AddMesh("Floor", "Library/unity default resources.Plane.mesh",
                                 Vector3(0, 0, 0),
                                 Vector3(half_extent * 0.2f, 1, half_extent * 0.2f),
                                 base_mat, false);
            (void) plane;

            auto line_mat = MakeMaterial(Color(0.40f, 0.43f, 0.48f, 1), 0.0f, 0.6f);
            auto axis_mat = MakeMaterial(Color(0.62f, 0.66f, 0.72f, 1), 0.0f, 0.5f);

            int steps = (int) (half_extent / cell);
            for (int i = -steps; i <= steps; ++i)
            {
                float offset = i * cell;
                const Ref<Material>& mat = (i == 0) ? axis_mat : line_mat;
                float width = (i == 0) ? line_width * 2.0f : line_width;

                AddMesh(String::Format("GridX%d", i), "Library/unity default resources.Cube.mesh",
                        Vector3(offset, line_y, 0),
                        Vector3(width, 0.012f, half_extent * 2.0f), mat, false);

                AddMesh(String::Format("GridZ%d", i), "Library/unity default resources.Cube.mesh",
                        Vector3(0, line_y, offset),
                        Vector3(half_extent * 2.0f, 0.012f, width), mat, false);
            }
        }

        // ─────────────── Character ───────────────

        void InitModel()
        {
            // turntable parent: yawed every frame so the fixed camera sees all sides
            m_turntable = GameObject::Create("Turntable");

            m_model = Resources::LoadGameObject("Resources/res/model/unitychan/unitychan.go");
            if (!m_model)
            {
                Log("Showcase: failed to load character model");
                return;
            }

            m_model->GetTransform()->SetParent(m_turntable->GetTransform());
            m_model->GetTransform()->SetLocalPosition(Vector3(0, 0, 0));
            m_model->GetTransform()->SetLocalRotation(Quaternion::Identity());

            //  The imported model ships unlit-ish materials; re-point them at the
            //  PBR shader so the character is lit by the same rig as the props.
            auto renderers = m_model->GetComponentsInChildren<MeshRenderer>();
            for (int i = 0; i < renderers.Size(); ++i)
            {
                auto old_mat = renderers[i]->GetMaterial();
                if (!old_mat) continue;

                auto old_tex = old_mat->GetTexture(MaterialProperty::TEXTURE);
                auto old_normal = old_mat->GetTexture("u_normal_map");
                const Vector4* old_scale = old_mat->GetVector(MaterialProperty::TEXTURE_SCALE_OFFSET);

                String obj_name = renderers[i]->GetGameObject()->GetName();
                bool is_metal = obj_name.Contains("metal") || obj_name.Contains("Metal") ||
                                obj_name.Contains("button") || obj_name.Contains("accessory");

                auto mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
                mat->SetTexture(MaterialProperty::TEXTURE,
                    old_tex ? old_tex : Ref<Texture>(Texture::GetSharedWhiteTexture()));
                mat->SetTexture("u_normal_map",
                    old_normal ? old_normal : Ref<Texture>(Texture::GetSharedNormalTexture()));
                mat->SetColor(MaterialProperty::COLOR, Color(1, 1, 1, 1));
                mat->SetVector(MaterialProperty::TEXTURE_SCALE_OFFSET,
                    old_scale ? *old_scale : Vector4(1, 1, 0, 0));
                mat->SetVector("u_pbr_params", is_metal
                    ? Vector4(0.8f, 0.3f, 1.0f, 0.0f)
                    : Vector4(0.04f, 0.55f, 1.0f, 0.0f));
                mat->SetVector("u_env_params", Vector4(0.45f, 1.0f, 0, 0));
                mat->SetVector("u_rim_params", Vector4(0.5f, 3.0f, 0, 0));
                mat->SetColor("u_rim_color", Color(0.85f, 0.88f, 0.95f, 1));
                if (m_brdf_lut) mat->SetTexture("u_brdf_lut", m_brdf_lut);
                if (m_env_cubemap) mat->SetTexture("u_env_map", m_env_cubemap);

                renderers[i]->SetMaterial(mat);
                renderers[i]->EnableCastShadow(true);
                renderers[i]->EnableRecieveShadow(true);
            }

            auto spring = m_model->GetComponent<SpringManager>();
            if (spring) spring->Init();

            // idle clip; Animation does not autoplay
            auto anim = m_model->GetComponent<Animation>();
            if (anim) anim->Play(0);
        }

        // ─────────────── Props ───────────────

        //  Primitives arranged on a circle around the model, walking the
        //  metallic/roughness space so the PBR response is visible at a glance.
        //  Unity's Sphere/Capsule/Cylinder are 1/2/2 units tall respectively, so
        //  each y position accounts for its own mesh height.
        void InitProps()
        {
            struct Prop
            {
                const char* name;
                const char* mesh;
                Color color;
                float metallic;
                float roughness;
                float scale;
                float y;
                float angle_deg;
            };

            const float radius = 2.6f;
            Prop props[8] = {
                { "PropSphereRough",   "Sphere",   Color(0.85f, 0.86f, 0.88f, 1), 1.0f, 0.55f, 0.7f, 0.35f,   0.0f },
                { "PropSphereMirror",  "Sphere",   Color(0.95f, 0.95f, 0.95f, 1), 1.0f, 0.08f, 0.7f, 0.35f,  45.0f },
                { "PropCubeGold",      "Cube",     Color(1.00f, 0.77f, 0.34f, 1), 1.0f, 0.22f, 0.7f, 0.35f,  90.0f },
                { "PropCapsuleCopper", "Capsule",  Color(0.96f, 0.64f, 0.54f, 1), 1.0f, 0.30f, 0.45f, 0.45f, 135.0f },
                { "PropCylinderMatte", "Cylinder", Color(0.55f, 0.58f, 0.62f, 1), 0.0f, 0.75f, 0.45f, 0.45f, 180.0f },
                { "PropCubePlastic",   "Cube",     Color(0.20f, 0.45f, 0.75f, 1), 0.0f, 0.35f, 0.7f, 0.35f, 225.0f },
                { "PropSphereChrome",  "Sphere",   Color(0.90f, 0.91f, 0.93f, 1), 1.0f, 0.15f, 0.7f, 0.35f, 270.0f },
                { "PropCubeRubber",    "Cube",     Color(0.18f, 0.19f, 0.21f, 1), 0.0f, 0.95f, 0.7f, 0.35f, 315.0f },
            };

            for (int i = 0; i < 8; ++i)
            {
                float rad = props[i].angle_deg * 3.14159265f / 180.0f;
                Vector3 pos(cosf(rad) * radius, props[i].y, sinf(rad) * radius);
                auto mat = MakeMaterial(props[i].color, props[i].metallic, props[i].roughness);
                AddMesh(props[i].name,
                        String::Format("Library/unity default resources.%s.mesh", props[i].mesh),
                        pos, Vector3(props[i].scale, props[i].scale, props[i].scale), mat);
            }

            //  Floating markers: emission 1.0 keeps them at the top of the LDR
            //  range without a bloom pass, and they are the only things moving
            //  besides the model, which makes a stuck frame obvious.
            struct MarkerConfig { Color color; float angle_deg; float y; };
            MarkerConfig marker_cfg[3] = {
                { Color(1.0f, 0.48f, 0.15f, 1),  30.0f, 2.1f },
                { Color(0.20f, 0.70f, 1.00f, 1), 150.0f, 2.4f },
                { Color(1.0f, 0.30f, 0.72f, 1), 270.0f, 2.2f },
            };
            for (int i = 0; i < 3; ++i)
            {
                float rad = marker_cfg[i].angle_deg * 3.14159265f / 180.0f;
                Vector3 pos(cosf(rad) * 3.4f, marker_cfg[i].y, sinf(rad) * 3.4f);
                auto mat = MakeMaterial(marker_cfg[i].color, 0.0f, 1.0f, 1.0f);
                auto renderer = AddMesh(String::Format("Marker%d", i),
                                        "Library/unity default resources.Sphere.mesh",
                                        pos, Vector3(0.22f, 0.22f, 0.22f), mat, false);

                Marker marker;
                marker.transform = renderer->GetTransform();
                marker.base_y = pos.y;
                marker.phase = i * 2.1f;
                m_markers.Add(marker);
            }
        }

        // ─────────────── UI ───────────────

        void InitUI()
        {
            auto ui_camera = GameObject::Create("UICamera")->AddComponent<Camera>();
            ui_camera->SetClearFlags(CameraClearFlags::Nothing);
            ui_camera->SetDepth(1);
            ui_camera->SetCullingMask(1 << 1);

            auto canvas = GameObject::Create("Canvas")->AddComponent<CanvasRenderer>(FilterMode::Linear);
            canvas->GetGameObject()->SetLayer(1);
            canvas->SetCamera(ui_camera);

            auto fps = RefMake<Label>();
            fps->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            fps->SetPivot(Vector2(0, 0));
            fps->SetOffset(Vector2i(12, 8));
            fps->SetColor(Color(1, 1, 0.4f, 1));
            fps->SetFontSize(18);
            fps->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Top);
            canvas->AddView(fps);
            m_fps_label = fps.get();

            auto state = RefMake<Label>();
            state->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            state->SetPivot(Vector2(0, 0));
            state->SetOffset(Vector2i(12, 34));
            state->SetColor(Color(0.82f, 0.88f, 1.0f, 0.92f));
            state->SetFontSize(14);
            state->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Top);
            canvas->AddView(state);
            m_state_label = state.get();
        }

        //  Shows the values that actually drive the projection, so a wrong aspect
        //  or viewport is visible on screen instead of having to be inferred.
        void RefreshStateLabel()
        {
            if (!m_state_label || !m_camera) return;

            const Rect& vp = m_camera->GetViewportRect();
            Vector3 pos = m_camera->GetTransform()->GetPosition();
            m_state_label->SetText(String::Format(
                "target %dx%d   aspect %.4f   fov %.1f\n"
                "viewport (%.2f, %.2f, %.2f, %.2f)\n"
                "camera pos (%.2f, %.2f, %.2f)   F5 turntable [%s]",
                m_camera->GetTargetWidth(), m_camera->GetTargetHeight(),
                m_camera->GetAspect(), m_camera->GetFieldOfView(),
                vp.x, vp.y, vp.w, vp.h,
                pos.x, pos.y, pos.z,
                m_turntable_paused ? "PAUSED" : "SPIN"));
        }

        // ─────────────── Update ───────────────

        void HandleToggles()
        {
            if (Input::GetKeyDown(KeyCode::F5))
            {
                m_turntable_paused = !m_turntable_paused;
            }
        }

        void Update()
        {
            float dt = Time::GetDeltaTime();

            HandleToggles();

            if (m_turntable && !m_turntable_paused)
            {
                m_turntable_yaw += 15.0f * dt;
                if (m_turntable_yaw >= 360.0f) m_turntable_yaw -= 360.0f;
                m_turntable->GetTransform()->SetLocalRotation(Quaternion::Euler(0, m_turntable_yaw, 0));
            }

            float t = Time::GetTime();
            for (int i = 0; i < m_markers.Size(); ++i)
            {
                auto& marker = m_markers[i];
                Vector3 pos = marker.transform->GetPosition();
                pos.y = marker.base_y + sinf(t * 1.1f + marker.phase) * 0.18f;
                marker.transform->SetPosition(pos);
            }

            if (m_fps_label)
            {
                m_fps_label->SetText(String::Format("FPS %d   DrawCall %d",
                    Time::GetFPS(), Time::GetDrawCall()));
            }

            // refreshed every frame so a resize shows up in the reported values
            RefreshStateLabel();
        }
    };
}
}
