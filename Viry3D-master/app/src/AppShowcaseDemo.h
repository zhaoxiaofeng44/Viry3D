/*
* Viry3D Rendering Showcase Demo
*
* One straight-ahead camera on a studio set, showing every rendering feature the
* Stellar Blade-style action demo depends on, each toggleable so its
* contribution can be judged in isolation:
*
*   Lighting     ambient term, directional key light with a shadow map, point
*                fill and rim lights, spot light with its own shadow map
*   Materials    GGX PBR with a split-sum BRDF LUT and env cubemap IBL, a
*                metallic/roughness prop ring, pre-integrated skin SSS,
*                Kajiya-Kay anisotropic hair, cartoon outline, rim light,
*                HDR emissive surfaces
*   Character    skinned mesh, idle clip, spring-bone secondary motion
*   Post         HDR half-float chain, ACES tonemapping, bloom,
*                depth of field tracking the character, motion blur, FXAA
*   Effects      CPU particle system as camera-facing quads in one dynamic mesh
*
* SSAO is implemented and reachable on F4, but it distorts the framing of the
* whole image on the Metal backend, so it ships disabled; see the note above
* SSAO::OnRenderImage for what has already been ruled out.
*
* No skybox and no background geometry: the backdrop is a flat clear color and a
* grid floor, so the shading is judged without background interference. The
* on-screen label reports the live projection inputs and effect states.
*
* Keys: F1 HDR+tonemap, F2 FXAA, F3 bloom, F4 SSAO (broken), F5 depth of field,
*       F6 motion blur, F7 outline, F8 anisotropic hair, F9 skin SSS,
*       F10 pause the turntable.
*/

#pragma once

#include "AppInclude.h"
#include "graphics/SkinnedMeshRenderer.h"
#include "graphics/Texture.h"
#include "graphics/Material.h"
#include "graphics/Mesh.h"
#include "postprocessing/SSAO.h"
#include "postprocessing/Tonemapping.h"
#include "postprocessing/FXAA.h"
#include "postprocessing/MotionBlur.h"
#include <cmath>
#include <cstdlib>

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
        Ref<Texture> m_sss_lut;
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
        Label* m_help_label = nullptr;

        //  Post-processing chain. The camera runs every attached PostProcessing
        //  component regardless of its Enable() state, so the toggles rebuild the
        //  chain rather than disabling components in place.
        //  SSAO is off by default: it distorts the framing on the Metal backend
        //  even on its own, while every other pass renders correctly. It is the
        //  only pass that samples the depth attachment and the only one that runs
        //  at half resolution, so one of those is the cause. F4 still enables it
        //  for anyone working on that fix.
        struct PostConfig
        {
            bool hdr = true;         // HDR render target + ACES tonemapping
            bool ssao = false;
            bool bloom = true;
            bool dof = false;
            bool motion_blur = false;
            bool fxaa = true;
        };
        PostConfig m_post;
        Vector<Ref<PostProcessing>> m_post_components;
        Bloom* m_bloom = nullptr;
        DepthOfField* m_dof = nullptr;
        MotionBlur* m_motion_blur = nullptr;

        //  Character shading variants, swapped as whole materials because the
        //  outline needs a second pass and the hair needs a different shader.
        struct MaterialSwap
        {
            Ref<MeshRenderer> renderer;
            Ref<Material> on;
            Ref<Material> off;
        };
        Vector<MaterialSwap> m_outline_swaps;
        Vector<MaterialSwap> m_hair_swaps;
        Vector<MaterialSwap> m_sss_swaps;
        bool m_outline_on = true;
        bool m_hair_on = true;
        bool m_sss_on = true;

        //  CPU particle system: camera-facing quads rebuilt into one dynamic mesh
        //  every frame, which is how the fight demos drive hit sparks.
        static const int PARTICLE_MAX = 256;
        struct Particle
        {
            Vector3 pos;
            Vector3 vel;
            Color color;
            float size = 0;
            float life = 0;
            float max_life = 0;
            float gravity_scale = 1.0f;
            bool active = false;
        };
        Particle m_particles[PARTICLE_MAX];
        Ref<Material> m_particle_mat;
        Ref<Mesh> m_particle_mesh;
        Ref<MeshRenderer> m_particle_renderer;
        float m_emit_timer = 0;

        AppShowcaseDemo()
        {
            this->WarmupShaders();
            this->GenerateBRDFLut();
            this->GenerateSSSLut();
            this->GenerateEnvCubemap();
            this->InitCamera();
            this->InitLights();
            this->InitFloor();
            this->InitModel();
            this->InitProps();
            this->InitParticles();
            this->InitUI();
            // after the scene exists, so the HDR keyword reaches every renderer
            this->RebuildPostChain();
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

        //  Pre-integrated skin diffusion, indexed by (NdotL, curvature). Red
        //  bleeds furthest, so the terminator picks up the warm shift that makes
        //  skin read as translucent instead of as painted plastic.
        void GenerateSSSLut()
        {
            const int size = 128;
            ByteBuffer pixels(size * size * 4);
            for (int y = 0; y < size; ++y)
            {
                float curvature = (y + 0.5f) / size;
                float scatter = 0.1f + curvature * 3.0f;
                for (int x = 0; x < size; ++x)
                {
                    float NdotL_remapped = (x + 0.5f) / size;
                    float NdotL = NdotL_remapped * 2.0f - 1.0f;
                    float diffuse = expf(-NdotL * NdotL / (2.0f * scatter * scatter + 0.001f));
                    float wrap = Mathf::Max((NdotL + 0.5f) / 1.5f, 0.0f);
                    float result = Mathf::Min(diffuse * 0.3f + wrap * 0.7f, 1.0f);
                    float tail = (1.0f - NdotL_remapped) * curvature;
                    int idx = (y * size + x) * 4;
                    pixels[idx + 0] = (byte) (Mathf::Min(result, 1.0f) * 255);
                    pixels[idx + 1] = (byte) (Mathf::Min(result * 0.85f + 0.05f * tail, 1.0f) * 255);
                    pixels[idx + 2] = (byte) (Mathf::Min(result * 0.70f + 0.10f * tail, 1.0f) * 255);
                    pixels[idx + 3] = 255;
                }
            }
            m_sss_lut = Texture::CreateTexture2DFromMemory(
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

        //  Every keyword combination the scene can reach: HDR_ON is on while the
        //  post chain owns tonemapping and off when it does not, and the outline /
        //  hair / SSS variants each compile their own program.
        void WarmupShaders()
        {
            Vector<std::pair<String, Vector<String>>> combos;

            const char* pbr_shaders[] = { "PBR_Fighting", "PBR_Outline", "HairAnisotropic" };
            for (int s = 0; s < 3; ++s)
            {
                for (int hdr = 0; hdr < 2; ++hdr)
                {
                    for (int skin = 0; skin < 2; ++skin)
                    {
                        for (int shadow = 0; shadow < 2; ++shadow)
                        {
                            for (int add = 0; add < 2; ++add)
                            {
                                Vector<String> keys;
                                if (hdr) keys.Add("HDR_ON");
                                if (skin) keys.Add("SKIN_ON");
                                if (shadow) keys.Add("RECIEVE_SHADOW_ON");
                                if (add) keys.Add("LIGHT_ADD_ON");
                                combos.Add({ pbr_shaders[s], keys });

                                // skin surfaces additionally enable SSS
                                Vector<String> sss_keys = keys;
                                sss_keys.Add("SSS_ON");
                                combos.Add({ pbr_shaders[s], sss_keys });
                            }
                        }
                    }
                }
            }

            combos.Add({ "ShadowMap", { } });
            combos.Add({ "ShadowMap", { "SKIN_ON" } });
            combos.Add({ "Particle", { } });
            combos.Add({ "PostProcessing/Tonemap", { } });
            combos.Add({ "PostProcessing/FXAA", { } });
            combos.Add({ "PostProcessing/SSAO", { } });
            combos.Add({ "PostProcessing/Bloom", { } });
            combos.Add({ "PostProcessing/DepthOfField", { } });
            combos.Add({ "PostProcessing/MotionBlur", { } });
            combos.Add({ "Blit", { } });

            Shader::Warmup(combos);
        }

        // ─────────────── Camera ───────────────

        void InitCamera()
        {
            auto camera_go = GameObject::Create("MainCamera");
            auto camera = camera_go->AddComponent<Camera>();
            Camera::SetMainCamera(camera);

            //  Straight-ahead view down +Z with no yaw or pitch, on the engine's
            //  default field of view and aspect. This framing was verified to
            //  render correctly, so the effect work below builds on it unchanged.
            camera->GetTransform()->SetPosition(Vector3(0, 1.0f, -6.0f));
            camera->GetTransform()->SetRotation(Quaternion::Identity());
            camera->SetDepth(0);
            camera->SetCullingMask(1 << 0);
            camera->SetClearColor(Color(0.10f, 0.11f, 0.13f, 1));
            //  Frustum culling relies on per-renderer world AABBs that the grid
            //  slabs and the skinned model do not report accurately, which pops
            //  geometry in and out. Off until those bounds are trustworthy.
            camera->EnableFrustumCulling(false);
            m_camera = camera.get();
        }

        //  Rebuilt on every toggle: Camera::PostProcessing runs each attached
        //  component unconditionally, so a disabled component would still execute.
        //  Component add/remove is queued and flushed by the camera GameObject's
        //  Update before the render, so the swap lands on the same frame.
        void RebuildPostChain()
        {
            auto go = m_camera->GetGameObject();

            for (int i = 0; i < m_post_components.Size(); ++i)
            {
                go->RemoveComponent(m_post_components[i]);
            }
            m_post_components.Clear();
            m_bloom = nullptr;
            m_dof = nullptr;
            m_motion_blur = nullptr;

            //  HDR keeps the chain in half float so bloom and tonemapping see
            //  values above 1.0; in LDR the PBR shader tonemaps on its own.
            m_camera->SetPostProcessingFormat(m_post.hdr
                ? TextureFormat::R16G16B16A16F
                : TextureFormat::R8G8B8A8);
            this->ApplyHDRKeyword();

            // canonical order: SSAO -> Bloom -> DoF -> MotionBlur -> Tonemap -> FXAA
            if (m_post.ssao)
            {
                auto ssao = go->AddComponent<SSAO>();
                ssao->SetRadius(0.4f);
                ssao->SetBias(0.02f);
                ssao->SetIntensity(1.0f);
                ssao->SetNearClip(m_camera->GetNearClip());
                ssao->SetFarClip(m_camera->GetFarClip());
                m_post_components.Add(ssao);
            }
            if (m_post.bloom)
            {
                auto bloom = go->AddComponent<Bloom>();
                bloom->SetIntensity(m_post.hdr ? 5.0f : 2.5f);
                bloom->SetThreshold(m_post.hdr ? 1.1f : 0.75f);
                bloom->SetSoftKnee(0.5f);
                bloom->SetDiffusion(4.0f);
                m_bloom = bloom.get();
                m_post_components.Add(bloom);
            }
            if (m_post.dof)
            {
                auto dof = go->AddComponent<DepthOfField>();
                dof->SetFocusDistance(6.0f);   // tracked to the character each frame
                dof->SetAperture(2.8f);
                dof->SetFocalLength(50);
                m_dof = dof.get();
                m_post_components.Add(dof);
            }
            if (m_post.motion_blur)
            {
                auto mb = go->AddComponent<MotionBlur>();
                mb->SetStrength(0.6f);
                mb->SetSamples(8);
                m_motion_blur = mb.get();
                m_post_components.Add(mb);
            }
            if (m_post.hdr)
            {
                auto tonemap = go->AddComponent<Tonemapping>();
                tonemap->SetExposure(1.5f);
                tonemap->SetSaturation(1.05f);
                tonemap->SetContrast(1.0f);
                tonemap->SetVignette(0.12f);
                tonemap->SetGrain(0.0f);
                tonemap->SetChromaticAberration(0.0f);
                m_post_components.Add(tonemap);
            }
            if (m_post.fxaa)
            {
                m_post_components.Add(go->AddComponent<FXAA>());
            }
        }

        //  HDR_ON makes the PBR shaders emit linear values for the post chain to
        //  tonemap; without it they apply their own ACES curve. Every lit renderer
        //  has to agree with the chain or half the scene ends up double-tonemapped.
        //  Renderer only exposes EnableShaderKeyword, so removing a keyword means
        //  rewriting the whole list.
        void ApplyHDRKeyword()
        {
            const auto& renderers = Renderer::GetRenderers();
            for (auto i : renderers)
            {
                if (i->GetGameObject()->GetLayer() != 0)
                {
                    continue;
                }

                Vector<String> keywords = i->GetShaderKeywords();
                bool has_hdr = false;
                Vector<String> without_hdr;
                for (int k = 0; k < keywords.Size(); ++k)
                {
                    if (keywords[k] == "HDR_ON") has_hdr = true;
                    else without_hdr.Add(keywords[k]);
                }

                if (m_post.hdr && !has_hdr)
                {
                    i->EnableShaderKeyword("HDR_ON");
                }
                else if (!m_post.hdr && has_hdr)
                {
                    i->SetShaderKeywords(without_hdr);
                }
            }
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

            //  Spot light with its own shadow map, aimed at the character. Light
            //  direction is -forward, and a positive pitch tips forward downward,
            //  so from (0,5,-3) a 60 degree pitch lands the cone on the origin.
            auto spot = GameObject::Create("SpotLight")->AddComponent<Light>();
            spot->GetTransform()->SetPosition(Vector3(0, 5.0f, -3.0f));
            spot->GetTransform()->SetRotation(Quaternion::Euler(60, 0, 0));
            spot->SetType(LightType::Spot);
            spot->SetColor(Color(1.0f, 0.98f, 0.94f, 1));
            spot->SetIntensity(3.5f);
            spot->SetRange(18);
            spot->SetSpotAngle(45);
            spot->EnableShadow(true);
            spot->SetShadowTextureSize(1024);
            spot->SetNearClip(1.0f);
            spot->SetFarClip(18.0f);
            spot->SetCullingMask(1 << 0);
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
            //  PBR shaders so the character is lit by the same rig as the props,
            //  and classify each submesh so skin gets SSS, hair gets the
            //  anisotropic model and the costume gets the cartoon outline.
            auto renderers = m_model->GetComponentsInChildren<MeshRenderer>();
            for (int i = 0; i < renderers.Size(); ++i)
            {
                auto old_mat = renderers[i]->GetMaterial();
                if (!old_mat) continue;

                auto old_tex = old_mat->GetTexture(MaterialProperty::TEXTURE);
                auto old_normal = old_mat->GetTexture("u_normal_map");
                const Vector4* old_scale = old_mat->GetVector(MaterialProperty::TEXTURE_SCALE_OFFSET);

                String obj_name = renderers[i]->GetGameObject()->GetName();
                bool is_skin = obj_name.Contains("skin") || obj_name.Contains("Skin") ||
                               obj_name.Contains("face") || obj_name.Contains("Face") ||
                               obj_name.Contains("body") || obj_name.Contains("Body");
                bool is_hair = obj_name.Contains("hair") || obj_name.Contains("Hair");
                bool is_metal = obj_name.Contains("metal") || obj_name.Contains("Metal") ||
                                obj_name.Contains("button") || obj_name.Contains("accessory");

                auto setup_common = [&](const Ref<Material>& mat) {
                    mat->SetTexture(MaterialProperty::TEXTURE,
                        old_tex ? old_tex : Ref<Texture>(Texture::GetSharedWhiteTexture()));
                    mat->SetTexture("u_normal_map",
                        old_normal ? old_normal : Ref<Texture>(Texture::GetSharedNormalTexture()));
                    mat->SetColor(MaterialProperty::COLOR, Color(1, 1, 1, 1));
                    mat->SetVector(MaterialProperty::TEXTURE_SCALE_OFFSET,
                        old_scale ? *old_scale : Vector4(1, 1, 0, 0));
                    mat->SetVector("u_env_params", Vector4(0.45f, 1.0f, 0, 0));
                    mat->SetVector("u_rim_params", Vector4(0.5f, 3.0f, 0, 0));
                    mat->SetColor("u_rim_color", Color(0.85f, 0.88f, 0.95f, 1));
                    if (m_brdf_lut) mat->SetTexture("u_brdf_lut", m_brdf_lut);
                    if (m_env_cubemap) mat->SetTexture("u_env_map", m_env_cubemap);
                };

                Ref<Material> active_mat;

                if (is_hair)
                {
                    // Kajiya-Kay: two shifted specular lobes along the hair tangent
                    auto hair_mat = RefMake<Material>(Shader::Find("HairAnisotropic"));
                    setup_common(hair_mat);
                    hair_mat->SetVector("u_pbr_params", Vector4(0.2f, 0.45f, 1.0f, 0.0f));
                    hair_mat->SetVector("u_hair_params", Vector4(1.2f, 0.25f, 0.05f, -0.08f));
                    hair_mat->SetVector("u_hair_params2", Vector4(0.5f, 0.6f, 0, 0));
                    active_mat = hair_mat;

                    auto plain_mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
                    setup_common(plain_mat);
                    plain_mat->SetVector("u_pbr_params", Vector4(0.2f, 0.45f, 1.0f, 0.0f));

                    MaterialSwap swap;
                    swap.renderer = renderers[i];
                    swap.on = hair_mat;
                    swap.off = plain_mat;
                    m_hair_swaps.Add(swap);
                }
                else if (is_skin)
                {
                    auto skin_mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
                    setup_common(skin_mat);
                    skin_mat->SetVector("u_pbr_params", Vector4(0.02f, 0.5f, 1.0f, 0.0f));
                    skin_mat->SetTexture("u_sss_lut", m_sss_lut);
                    skin_mat->SetVector("u_sss_params", Vector4(0.7f, 0.8f, 0.5f, 0.0f));
                    active_mat = skin_mat;

                    //  SSS lives in a shader keyword rather than a material, so the
                    //  A/B pair here is the same material with the keyword toggled.
                    MaterialSwap swap;
                    swap.renderer = renderers[i];
                    swap.on = skin_mat;
                    swap.off = skin_mat;
                    m_sss_swaps.Add(swap);

                    renderers[i]->EnableShaderKeyword("SSS_ON");
                }
                else
                {
                    // costume / props on the character: outlined
                    auto outline_mat = RefMake<Material>(Shader::Find("PBR_Outline"));
                    setup_common(outline_mat);
                    outline_mat->SetVector("u_pbr_params", is_metal
                        ? Vector4(0.8f, 0.3f, 1.0f, 0.0f)
                        : Vector4(0.04f, 0.55f, 1.0f, 0.0f));
                    outline_mat->SetVector("u_outline_params", Vector4(0.012f, 0, 0, 0));
                    outline_mat->SetColor("u_outline_color", Color(0.04f, 0.03f, 0.06f, 1));
                    active_mat = outline_mat;

                    auto plain_mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
                    setup_common(plain_mat);
                    plain_mat->SetVector("u_pbr_params", is_metal
                        ? Vector4(0.8f, 0.3f, 1.0f, 0.0f)
                        : Vector4(0.04f, 0.55f, 1.0f, 0.0f));

                    MaterialSwap swap;
                    swap.renderer = renderers[i];
                    swap.on = outline_mat;
                    swap.off = plain_mat;
                    m_outline_swaps.Add(swap);
                }

                renderers[i]->SetMaterial(active_mat);
                renderers[i]->EnableCastShadow(true);
                renderers[i]->EnableRecieveShadow(true);
            }

            //  Spring bones: secondary motion on hair and skirt, driven by the
            //  skeleton rather than by the animation clip.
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

            //  Emissive markers: emission 3.0 clears the HDR bloom threshold (1.1),
            //  so they are the visible proof that bloom is running, and they move
            //  so a frozen frame is obvious.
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
                auto mat = MakeMaterial(marker_cfg[i].color, 0.0f, 1.0f, 3.0f);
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

        // ─────────────── Particles ───────────────

        //  One dynamic mesh holding every live particle as a camera-facing quad.
        //  Color and alpha ride in the normal and tangent attributes because the
        //  Particle shader reads them from there instead of from a vertex color.
        void InitParticles()
        {
            m_particle_mat = RefMake<Material>(Shader::Find("Particle"));
            m_particle_mat->SetColor("u_color", Color(1, 1, 1, 1));
            m_particle_mat->SetTexture(MaterialProperty::TEXTURE, Texture::GetSharedWhiteTexture());

            Vector<Mesh::Vertex> vertices(PARTICLE_MAX * 4);
            Vector<unsigned int> indices(PARTICLE_MAX * 6);
            for (int i = 0; i < PARTICLE_MAX; ++i)
            {
                indices[i * 6 + 0] = i * 4 + 0;
                indices[i * 6 + 1] = i * 4 + 1;
                indices[i * 6 + 2] = i * 4 + 2;
                indices[i * 6 + 3] = i * 4 + 0;
                indices[i * 6 + 4] = i * 4 + 2;
                indices[i * 6 + 5] = i * 4 + 3;
            }
            m_particle_mesh = RefMake<Mesh>(std::move(vertices), std::move(indices),
                                            Vector<Mesh::Submesh>(), false, true);

            auto go = GameObject::Create("ParticleSystem");
            m_particle_renderer = go->AddComponent<MeshRenderer>();
            m_particle_renderer->SetMesh(m_particle_mesh);
            m_particle_renderer->SetMaterial(m_particle_mat);
        }

        void EmitParticle(const Vector3& pos, const Color& color, float speed,
                          float size, float gravity_scale)
        {
            for (int i = 0; i < PARTICLE_MAX; ++i)
            {
                if (m_particles[i].active) continue;

                Particle& p = m_particles[i];
                p.active = true;
                p.pos = pos;
                float rx = (rand() % 200 - 100) / 100.0f;
                float ry = (rand() % 200 - 100) / 100.0f * 0.5f + 0.5f;
                float rz = (rand() % 200 - 100) / 100.0f;
                float len = sqrtf(rx * rx + ry * ry + rz * rz) + 0.001f;
                p.vel = Vector3(rx / len * speed, ry / len * speed, rz / len * speed);
                p.color = color;
                p.size = size * (0.5f + (rand() % 100) / 100.0f);
                p.life = 0.6f + (rand() % 100) / 100.0f * 0.8f;
                p.max_life = p.life;
                p.gravity_scale = gravity_scale;
                return;
            }
        }

        //  A steady trickle of embers rising off the floor, plus a burst at each
        //  marker, so both the additive blending and the bloom pass have input.
        void UpdateEmission(float dt)
        {
            m_emit_timer += dt;
            const float interval = 0.08f;
            while (m_emit_timer >= interval)
            {
                m_emit_timer -= interval;

                float angle = (rand() % 360) * 3.14159265f / 180.0f;
                float radius = 1.5f + (rand() % 250) / 100.0f;
                Vector3 pos(cosf(angle) * radius, 0.05f, sinf(angle) * radius);
                this->EmitParticle(pos, Color(1.0f, 0.72f, 0.35f, 0.8f), 0.5f, 0.035f, -0.06f);
            }
        }

        void UpdateParticles(float dt)
        {
            Vector3 cam_right(1, 0, 0);
            Vector3 cam_up(0, 1, 0);
            if (m_camera)
            {
                auto rot = m_camera->GetTransform()->GetRotation();
                cam_right = rot * Vector3(1, 0, 0);
                cam_up = rot * Vector3(0, 1, 0);
            }

            Vector<Mesh::Vertex> vertices(PARTICLE_MAX * 4);
            Vector<unsigned int> indices(PARTICLE_MAX * 6);
            int live = 0;

            for (int i = 0; i < PARTICLE_MAX; ++i)
            {
                if (!m_particles[i].active) continue;

                Particle& p = m_particles[i];
                p.life -= dt;
                if (p.life <= 0)
                {
                    p.active = false;
                    continue;
                }

                p.vel.y += -9.8f * p.gravity_scale * dt;
                p.pos = p.pos + p.vel * dt;
                p.vel = p.vel * 0.985f;

                float t = p.life / p.max_life;
                float alpha = Mathf::Min(t, (1.0f - t) * 5.0f);   // ramp in, fade out
                float s = p.size * (0.4f + t * 0.6f);
                Vector3 r = cam_right * s;
                Vector3 u = cam_up * s;

                int vi = live * 4;
                int ii = live * 6;
                vertices[vi + 0].vertex = Vector4(p.pos.x - r.x - u.x, p.pos.y - r.y - u.y, p.pos.z - r.z - u.z, 1);
                vertices[vi + 1].vertex = Vector4(p.pos.x + r.x - u.x, p.pos.y + r.y - u.y, p.pos.z + r.z - u.z, 1);
                vertices[vi + 2].vertex = Vector4(p.pos.x + r.x + u.x, p.pos.y + r.y + u.y, p.pos.z + r.z + u.z, 1);
                vertices[vi + 3].vertex = Vector4(p.pos.x - r.x + u.x, p.pos.y - r.y + u.y, p.pos.z - r.z + u.z, 1);
                vertices[vi + 0].uv = Vector2(0, 1);
                vertices[vi + 1].uv = Vector2(1, 1);
                vertices[vi + 2].uv = Vector2(1, 0);
                vertices[vi + 3].uv = Vector2(0, 0);
                for (int v = 0; v < 4; ++v)
                {
                    vertices[vi + v].normal = Vector3(p.color.r, p.color.g, p.color.b);
                    vertices[vi + v].tangent = Vector4(alpha * p.color.a, 0, 0, 0);
                }
                indices[ii + 0] = vi + 0;
                indices[ii + 1] = vi + 1;
                indices[ii + 2] = vi + 2;
                indices[ii + 3] = vi + 0;
                indices[ii + 4] = vi + 2;
                indices[ii + 5] = vi + 3;
                ++live;
            }

            if (!m_particle_mesh) return;

            vertices.Resize(live * 4);
            indices.Resize(live * 6);
            m_particle_mesh->Update(std::move(vertices), std::move(indices));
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

            auto help = RefMake<Label>();
            help->SetAlignment(ViewAlignment::Left | ViewAlignment::Bottom);
            help->SetPivot(Vector2(0, 1));
            help->SetOffset(Vector2i(12, -12));
            help->SetColor(Color(1, 1, 1, 0.55f));
            help->SetFontSize(13);
            help->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Bottom);
            help->SetText("F1 HDR+Tonemap   F2 FXAA   F3 Bloom   F4 SSAO (broken)   F5 DoF   F6 MotionBlur"
                          "   F7 Outline   F8 Hair Aniso   F9 Skin SSS   F10 Turntable");
            canvas->AddView(help);
            m_help_label = help.get();
        }

        //  Reports both the live projection inputs (so a bad aspect or viewport is
        //  visible directly) and which effects are currently active.
        void RefreshStateLabel()
        {
            if (!m_state_label || !m_camera) return;

            const Rect& vp = m_camera->GetViewportRect();
            m_state_label->SetText(String::Format(
                "target %dx%d  aspect %.4f  fov %.1f  viewport (%.2f, %.2f, %.2f, %.2f)\n"
                "POST   hdr+tonemap [%s]  fxaa [%s]  bloom [%s]  ssao [%s]  dof [%s]  motion blur [%s]\n"
                "SHADE  outline [%s]  hair aniso [%s]  skin sss [%s]   turntable [%s]",
                m_camera->GetTargetWidth(), m_camera->GetTargetHeight(),
                m_camera->GetAspect(), m_camera->GetFieldOfView(),
                vp.x, vp.y, vp.w, vp.h,
                m_post.hdr ? "ON" : "OFF",
                m_post.fxaa ? "ON" : "OFF",
                m_post.bloom ? "ON" : "OFF",
                m_post.ssao ? "ON" : "OFF",
                m_post.dof ? "ON" : "OFF",
                m_post.motion_blur ? "ON" : "OFF",
                m_outline_on ? "ON" : "OFF",
                m_hair_on ? "ON" : "OFF",
                m_sss_on ? "ON" : "OFF",
                m_turntable_paused ? "PAUSED" : "SPIN"));
        }

        // ─────────────── Update ───────────────

        void ApplySwaps(const Vector<MaterialSwap>& swaps, bool on)
        {
            for (int i = 0; i < swaps.Size(); ++i)
            {
                swaps[i].renderer->SetMaterial(on ? swaps[i].on : swaps[i].off);
            }
        }

        void HandleToggles()
        {
            bool rebuild = false;

            if (Input::GetKeyDown(KeyCode::F1)) { m_post.hdr = !m_post.hdr; rebuild = true; }
            if (Input::GetKeyDown(KeyCode::F2)) { m_post.fxaa = !m_post.fxaa; rebuild = true; }
            if (Input::GetKeyDown(KeyCode::F3)) { m_post.bloom = !m_post.bloom; rebuild = true; }
            if (Input::GetKeyDown(KeyCode::F4)) { m_post.ssao = !m_post.ssao; rebuild = true; }
            if (Input::GetKeyDown(KeyCode::F5)) { m_post.dof = !m_post.dof; rebuild = true; }
            if (Input::GetKeyDown(KeyCode::F6)) { m_post.motion_blur = !m_post.motion_blur; rebuild = true; }

            if (Input::GetKeyDown(KeyCode::F7))
            {
                m_outline_on = !m_outline_on;
                this->ApplySwaps(m_outline_swaps, m_outline_on);
                // material swaps drop the renderer keywords the chain relies on
                this->ApplyHDRKeyword();
            }
            if (Input::GetKeyDown(KeyCode::F8))
            {
                m_hair_on = !m_hair_on;
                this->ApplySwaps(m_hair_swaps, m_hair_on);
                this->ApplyHDRKeyword();
            }
            if (Input::GetKeyDown(KeyCode::F9))
            {
                //  SSS is a keyword, not a material, so rewrite the keyword list on
                //  the skin renderers instead of swapping their material.
                m_sss_on = !m_sss_on;
                for (int i = 0; i < m_sss_swaps.Size(); ++i)
                {
                    auto& renderer = m_sss_swaps[i].renderer;
                    if (m_sss_on)
                    {
                        renderer->EnableShaderKeyword("SSS_ON");
                    }
                    else
                    {
                        Vector<String> keywords = renderer->GetShaderKeywords();
                        Vector<String> without_sss;
                        for (int k = 0; k < keywords.Size(); ++k)
                        {
                            if (keywords[k] != "SSS_ON") without_sss.Add(keywords[k]);
                        }
                        renderer->SetShaderKeywords(without_sss);
                    }
                }
            }
            if (Input::GetKeyDown(KeyCode::F10))
            {
                m_turntable_paused = !m_turntable_paused;
            }

            if (rebuild)
            {
                this->RebuildPostChain();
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

            this->UpdateEmission(dt);
            this->UpdateParticles(dt);

            //  Keep the character in focus rather than a fixed plane, which is what
            //  makes the depth of field read as a lens rather than as a blur filter.
            if (m_dof && m_model)
            {
                Vector3 focus = m_model->GetTransform()->GetPosition() + Vector3(0, 1.2f, 0);
                Vector3 cam = m_camera->GetTransform()->GetPosition();
                m_dof->SetFocusDistance((cam - focus).Magnitude());
            }

            if (m_fps_label)
            {
                m_fps_label->SetText(String::Format("FPS %d   DrawCall %d   Culled %d",
                    Time::GetFPS(), Time::GetDrawCall(), m_camera->GetCulledRendererCount()));
            }

            // refreshed every frame so a resize shows up in the reported values
            RefreshStateLabel();
        }
    };
}
}
