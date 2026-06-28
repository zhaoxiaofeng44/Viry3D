/*
* Viry3D Motion Capture Demo
* Loads a skeletal model and drives it with OpenPose pose data.
* Controls: Space=play/pause, Left/Right=step frame, +/-=speed, R=restart, B=bones
*/

#pragma once

#include "AppInclude.h"
#include "graphics/SkinnedMeshRenderer.h"
#include "animation/PosePlayer.h"
#include <cmath>

namespace Viry3D
{
    class AppMotionCaptureDemo : public AppImplement
    {
    public:
        Camera* m_camera = nullptr;
        Ref<GameObject> m_model;
        PosePlayer m_player;
        Label* m_fps_label = nullptr;
        Label* m_info_label = nullptr;
        Label* m_status_label = nullptr;
        Label* m_help_label = nullptr;

        Ref<View> m_progress_bg;
        Ref<View> m_progress_bar;

        bool m_bone_draw_visible = false;
        Ref<GameObject> m_bone_draw_root;

        float m_cam_yaw = 0;
        float m_cam_pitch = 10.0f;
        float m_cam_dist = 4.5f;
        Vector3 m_cam_target = Vector3(0, 1.0f, 0);
        bool m_dragging = false;
        Vector3 m_last_mouse;

        Ref<Texture> m_brdf_lut;
        Ref<Texture> m_env_cubemap;

        AppMotionCaptureDemo()
        {
            GenerateBRDFLut();
            GenerateEnvCubemap();
            InitCamera();
            InitSkybox();
            InitLights();
            InitGround();
            InitModel();
            InitMotion();
            InitUI();

            m_player.Play();
            Log("MotionCapture Demo initialized");
        }

        void Update()
        {
            float dt = Time::GetDeltaTime();

            HandleInput();
            UpdateCamera();

            m_player.Update(dt);

            UpdateUI();
        }

    private:

        // ───────── Camera ─────────

        void InitCamera()
        {
            auto camera = GameObject::Create("MainCamera")->AddComponent<Camera>();
            Camera::SetMainCamera(camera);
            camera->SetNearClip(0.1f);
            camera->SetFarClip(100.0f);
            camera->SetDepth(0);
            camera->SetCullingMask(1 << 0);
            camera->SetClearColor(Color(0.12f, 0.12f, 0.15f, 1));
            m_camera = camera.get();
            UpdateCamera();
        }

        void UpdateCamera()
        {
            float yaw_rad = m_cam_yaw * Mathf::Deg2Rad;
            float pitch_rad = m_cam_pitch * Mathf::Deg2Rad;
            float cx = m_cam_dist * cosf(pitch_rad) * sinf(yaw_rad);
            float cy = m_cam_dist * sinf(pitch_rad);
            float cz = -m_cam_dist * cosf(pitch_rad) * cosf(yaw_rad);
            Vector3 pos = m_cam_target + Vector3(cx, cy, cz);

            m_camera->GetTransform()->SetPosition(pos);
            Vector3 dir = m_cam_target - pos;
            if (dir.SqrMagnitude() > 0.001f)
            {
                m_camera->GetTransform()->SetRotation(
                    Quaternion::LookRotation(Vector3::Normalize(dir), Vector3(0, 1, 0)));
            }
        }

        // ───────── Scene ─────────

        void InitSkybox()
        {
            auto sky_obj = GameObject::Create("Skybox");
            auto skybox = sky_obj->AddComponent<Skybox>();
            skybox->SetColor(Color(0.5f, 0.5f, 0.6f, 0.0f));
        }

        void InitLights()
        {
            auto dir_obj = GameObject::Create("DirLight");
            auto light = dir_obj->AddComponent<Light>();
            dir_obj->GetTransform()->SetRotation(Quaternion::Euler(45, 150, 0));
            light->SetColor(Color(1.0f, 0.95f, 0.9f, 1));
            light->EnableShadow(true);
            light->SetShadowTextureSize(2048);
            light->SetOrthographicSize(6);
            light->SetNearClip(-10);
            light->SetFarClip(10);
            light->SetCullingMask(1 << 0);

            auto fill_obj = GameObject::Create("FillLight");
            auto fill = fill_obj->AddComponent<Light>();
            fill_obj->GetTransform()->SetPosition(Vector3(-3, 3, -4));
            fill->SetType(LightType::Point);
            fill->SetColor(Color(0.4f, 0.5f, 0.8f, 1));
            fill->SetRange(12);
        }

        void InitGround()
        {
            auto shader = Shader::Find("PBR_Fighting");
            if (!shader)
            {
                Log("MotionCapture: PBR_Fighting shader not found, skipping ground");
                return;
            }
            auto mat = RefMake<Material>(shader);
            mat->SetColor(MaterialProperty::COLOR, Color(0.45f, 0.45f, 0.5f, 1));
            mat->SetTexture(MaterialProperty::TEXTURE, Texture::GetSharedWhiteTexture());
            mat->SetVector("u_pbr_params", Vector4(0.0f, 0.7f, 1.0f, 0));
            if (m_brdf_lut) mat->SetTexture("u_brdf_lut", m_brdf_lut);
            if (m_env_cubemap) mat->SetTexture("u_env_cubemap", m_env_cubemap);

            auto mesh = Resources::LoadMesh("Library/unity default resources.Plane.mesh");
            auto ground_obj = GameObject::Create("Ground");
            auto mr = ground_obj->AddComponent<MeshRenderer>();
            mr->SetMesh(mesh);
            mr->SetMaterial(mat);
            mr->EnableRecieveShadow(true);
            ground_obj->GetTransform()->SetScale(Vector3(1.5f, 1, 1.5f));
        }

        // ───────── Model ─────────

        void InitModel()
        {
            m_model = Resources::LoadGameObject("Resources/res/model/unitychan/unitychan.go");
            if (!m_model)
            {
                Log("MotionCapture: failed to load model");
                return;
            }

            auto anim = m_model->GetComponent<Animation>();
            if (anim) anim->Stop();

            UpgradeMaterials(m_model);

            m_model->GetTransform()->SetPosition(Vector3(0, 0, 0));
            m_model->GetTransform()->SetRotation(Quaternion::Euler(0, 180, 0));

            auto sm = m_model->GetComponent<SpringManager>();
            if (sm) sm->Init();
        }

        void UpgradeMaterials(const Ref<GameObject>& obj)
        {
            auto pbr_shader = Shader::Find("PBR_Fighting");
            if (!pbr_shader) return;

            auto renderers = obj->GetComponentsInChildren<MeshRenderer>();
            for (int i = 0; i < renderers.Size(); ++i)
            {
                auto old_mat = renderers[i]->GetMaterial();
                if (!old_mat) continue;

                auto pbr_mat = RefMake<Material>(pbr_shader);

                auto old_tex = old_mat->GetTexture(MaterialProperty::TEXTURE);
                if (old_tex)
                    pbr_mat->SetTexture(MaterialProperty::TEXTURE, old_tex);
                else
                    pbr_mat->SetTexture(MaterialProperty::TEXTURE, Texture::GetSharedWhiteTexture());

                auto old_normal = old_mat->GetTexture("u_normal_map");
                if (old_normal)
                    pbr_mat->SetTexture("u_normal_map", old_normal);
                else
                    pbr_mat->SetTexture("u_normal_map", Texture::GetSharedNormalTexture());

                const Vector4* old_color = old_mat->GetVector(MaterialProperty::COLOR);
                if (old_color)
                    pbr_mat->SetColor(MaterialProperty::COLOR, Color(old_color->x, old_color->y, old_color->z, old_color->w));

                const Vector4* old_scale = old_mat->GetVector(MaterialProperty::TEXTURE_SCALE_OFFSET);
                if (old_scale)
                    pbr_mat->SetVector(MaterialProperty::TEXTURE_SCALE_OFFSET, *old_scale);
                else
                    pbr_mat->SetVector(MaterialProperty::TEXTURE_SCALE_OFFSET, Vector4(1, 1, 0, 0));

                pbr_mat->SetVector("u_pbr_params", Vector4(0.05f, 0.55f, 1.0f, 0));
                if (m_brdf_lut) pbr_mat->SetTexture("u_brdf_lut", m_brdf_lut);
                if (m_env_cubemap)
                {
                    pbr_mat->SetTexture("u_env_map", m_env_cubemap);
                    pbr_mat->SetVector("u_env_params", Vector4(0.3f, 1.0f, 0, 0));
                }

                renderers[i]->SetMaterial(pbr_mat);
                renderers[i]->EnableRecieveShadow(true);
            }
        }

        // ───────── Motion ─────────

        void InitMotion()
        {
            if (!m_model) return;

            PoseSequence seq = PoseSequence::LoadFromFile(
                "Resources/res/motion/sample_dance.json");

            m_player.SetSequence(seq);
            m_player.SetSkeleton(m_model->GetTransform());
            m_player.SetLooping(true);
        }

        // ───────── Bone Visualization ─────────

        void ToggleBoneVis()
        {
            m_bone_draw_visible = !m_bone_draw_visible;

            if (m_bone_draw_visible && !m_bone_draw_root && m_model)
            {
                m_bone_draw_root = GameObject::Create("BoneVis");
                auto drawer = m_bone_draw_root->AddComponent<BoneDrawer>();
                drawer->root = m_model->GetTransform();
                drawer->Init();
            }

            if (m_bone_draw_root)
            {
                m_bone_draw_root->SetActive(m_bone_draw_visible);
            }
        }

        // ───────── Input ─────────

        void HandleInput()
        {
            if (Input::GetKeyDown(KeyCode::Space))
                m_player.TogglePlay();

            if (Input::GetKeyDown(KeyCode::LeftArrow))
                m_player.StepFrame(-1);
            if (Input::GetKeyDown(KeyCode::RightArrow))
                m_player.StepFrame(1);

            if (Input::GetKeyDown(KeyCode::Equals) || Input::GetKeyDown(KeyCode::KeypadPlus))
            {
                float s = m_player.GetSpeed() * 1.5f;
                if (s > 5.0f) s = 5.0f;
                m_player.SetSpeed(s);
            }
            if (Input::GetKeyDown(KeyCode::Minus) || Input::GetKeyDown(KeyCode::KeypadMinus))
            {
                float s = m_player.GetSpeed() * 0.67f;
                if (s < 0.1f) s = 0.1f;
                m_player.SetSpeed(s);
            }

            if (Input::GetKeyDown(KeyCode::R))
            {
                m_player.SetTime(0);
                m_player.Play();
            }

            if (Input::GetKeyDown(KeyCode::B))
                ToggleBoneVis();

            if (Input::GetKeyDown(KeyCode::Alpha1))
            { m_cam_yaw = 0; m_cam_pitch = 10; m_cam_dist = 4.5f; }
            if (Input::GetKeyDown(KeyCode::Alpha2))
            { m_cam_yaw = 45; m_cam_pitch = 20; m_cam_dist = 5.0f; }
            if (Input::GetKeyDown(KeyCode::Alpha3))
            { m_cam_yaw = 90; m_cam_pitch = 5; m_cam_dist = 4.0f; }

            HandleMouseOrbit();
        }

        void HandleMouseOrbit()
        {
            if (Input::GetMouseButtonDown(0))
            {
                m_dragging = true;
                m_last_mouse = Input::GetMousePosition();
            }
            if (Input::GetMouseButtonUp(0))
                m_dragging = false;

            if (m_dragging && Input::GetMouseButton(0))
            {
                Vector3 cur = Input::GetMousePosition();
                float dx = cur.x - m_last_mouse.x;
                float dy = cur.y - m_last_mouse.y;
                m_cam_yaw += dx * 0.3f;
                m_cam_pitch += dy * 0.3f;
                if (m_cam_pitch > 80) m_cam_pitch = 80;
                if (m_cam_pitch < -20) m_cam_pitch = -20;
                m_last_mouse = cur;
            }

            float scroll = Input::GetMouseScrollWheel();
            if (fabsf(scroll) > 0.001f)
            {
                m_cam_dist -= scroll * 0.5f;
                if (m_cam_dist < 1.5f) m_cam_dist = 1.5f;
                if (m_cam_dist > 15.0f) m_cam_dist = 15.0f;
            }
        }

        // ───────── UI ─────────

        void InitUI()
        {
            auto ui_camera = GameObject::Create("UICamera")->AddComponent<Camera>();
            ui_camera->SetClearFlags(CameraClearFlags::Nothing);
            ui_camera->SetDepth(1);
            ui_camera->SetCullingMask(1 << 1);

            auto canvas = GameObject::Create("Canvas")->AddComponent<CanvasRenderer>(FilterMode::Linear);
            canvas->GetGameObject()->SetLayer(1);
            canvas->SetCamera(ui_camera);

            auto fps_label = RefMake<Label>();
            fps_label->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            fps_label->SetPivot(Vector2(0, 0));
            fps_label->SetOffset(Vector2i(10, 5));
            fps_label->SetColor(Color(1, 1, 0, 1));
            fps_label->SetFontSize(18);
            fps_label->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Top);
            canvas->AddView(fps_label);
            m_fps_label = fps_label.get();

            auto info_label = RefMake<Label>();
            info_label->SetAlignment(ViewAlignment::Left | ViewAlignment::Bottom);
            info_label->SetPivot(Vector2(0, 1));
            info_label->SetOffset(Vector2i(10, -35));
            info_label->SetColor(Color(1, 1, 1, 1));
            info_label->SetFontSize(18);
            info_label->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Top);
            canvas->AddView(info_label);
            m_info_label = info_label.get();

            auto status_label = RefMake<Label>();
            status_label->SetAlignment(ViewAlignment::Left | ViewAlignment::Bottom);
            status_label->SetPivot(Vector2(0, 1));
            status_label->SetOffset(Vector2i(10, -10));
            status_label->SetColor(Color(0.5f, 1, 0.5f, 1));
            status_label->SetFontSize(16);
            status_label->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Top);
            canvas->AddView(status_label);
            m_status_label = status_label.get();

            auto help_label = RefMake<Label>();
            help_label->SetAlignment(ViewAlignment::Right | ViewAlignment::Top);
            help_label->SetPivot(Vector2(1, 0));
            help_label->SetOffset(Vector2i(-10, 5));
            help_label->SetColor(Color(0.7f, 0.7f, 0.7f, 0.8f));
            help_label->SetFontSize(14);
            help_label->SetTextAlignment(ViewAlignment::Right | ViewAlignment::Top);
            help_label->SetText("Space: Play/Pause\nArrows: Step frame\n+/-: Speed\nR: Restart\nB: Bones\n1-3: Camera\nDrag: Orbit");
            canvas->AddView(help_label);
            m_help_label = help_label.get();

            int screen_w = Engine::Instance()->GetWidth();
            int bar_w = screen_w - 40;

            m_progress_bg = RefMake<View>();
            m_progress_bg->SetAlignment(ViewAlignment::Left | ViewAlignment::Bottom);
            m_progress_bg->SetPivot(Vector2(0, 1));
            m_progress_bg->SetOffset(Vector2i(20, -60));
            m_progress_bg->SetSize(Vector2i(bar_w, 6));
            m_progress_bg->SetColor(Color(0.3f, 0.3f, 0.3f, 0.6f));
            canvas->AddView(m_progress_bg);

            m_progress_bar = RefMake<View>();
            m_progress_bar->SetAlignment(ViewAlignment::Left | ViewAlignment::Bottom);
            m_progress_bar->SetPivot(Vector2(0, 1));
            m_progress_bar->SetOffset(Vector2i(20, -60));
            m_progress_bar->SetSize(Vector2i(1, 6));
            m_progress_bar->SetColor(Color(0.3f, 0.8f, 1.0f, 0.9f));
            canvas->AddView(m_progress_bar);
        }

        void UpdateUI()
        {
            if (m_fps_label)
            {
                m_fps_label->SetText(String::Format("FPS: %d", Time::GetFPS()));
            }

            if (m_info_label)
            {
                m_info_label->SetText(String::Format(
                    "Frame: %d / %d  |  Speed: %.2fx",
                    m_player.GetCurrentFrame() + 1,
                    m_player.GetTotalFrames(),
                    m_player.GetSpeed()));
            }

            if (m_status_label)
            {
                if (m_player.GetTotalFrames() == 0)
                    m_status_label->SetText("No motion data loaded");
                else if (m_player.IsPlaying())
                    m_status_label->SetText("PLAYING");
                else
                    m_status_label->SetText("PAUSED");

                m_status_label->SetColor(m_player.IsPlaying()
                    ? Color(0.5f, 1, 0.5f, 1)
                    : Color(1, 0.8f, 0.3f, 1));
            }

            if (m_progress_bar && m_progress_bg && m_player.GetTotalFrames() > 0)
            {
                int screen_w = Engine::Instance()->GetWidth();
                int bar_w = screen_w - 40;
                m_progress_bg->SetSize(Vector2i(bar_w, 6));

                float progress = (float)(m_player.GetCurrentFrame()) /
                                 (float)(m_player.GetTotalFrames() - 1);
                if (progress < 0) progress = 0;
                if (progress > 1) progress = 1;
                int fill_w = (int)(bar_w * progress);
                if (fill_w < 1) fill_w = 1;
                m_progress_bar->SetSize(Vector2i(fill_w, 6));
            }
        }

        // ───────── LUT generation (same as FightingDemo) ─────────

        void GenerateBRDFLut()
        {
            const int size = 128;
            ByteBuffer pixels(size * size * 4);
            for (int y = 0; y < size; ++y)
            {
                float roughness = (float)(y + 0.5f) / size;
                for (int x = 0; x < size; ++x)
                {
                    float NdotV = (float)(x + 0.5f) / size;
                    float a = roughness * roughness;
                    float a2 = a * a;
                    float scale = 0.0f, bias = 0.0f;
                    const int N = 64;
                    for (int i = 0; i < N; ++i)
                    {
                        float xi1 = (float)i / N;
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
                        float G_V = NdotV / (NdotV * (1.0f - k) + k);
                        float G_L = NdotL / (NdotL * (1.0f - k) + k);
                        float G = G_V * G_L;
                        float vis = G * VdotH / (cos_theta * NdotV + 0.001f);
                        float Fc = powf(1.0f - VdotH, 5.0f);
                        scale += vis * (1.0f - Fc);
                        bias += vis * Fc;
                    }
                    scale /= N; bias /= N;
                    if (scale > 1.0f) scale = 1.0f;
                    if (bias > 1.0f) bias = 1.0f;
                    int idx = (y * size + x) * 4;
                    pixels[idx + 0] = (byte)(scale * 255.0f);
                    pixels[idx + 1] = (byte)(bias * 255.0f);
                    pixels[idx + 2] = 0;
                    pixels[idx + 3] = 255;
                }
            }
            m_brdf_lut = Texture::CreateTexture2DFromMemory(
                pixels, size, size, TextureFormat::R8G8B8A8,
                FilterMode::Linear, SamplerAddressMode::ClampToEdge, false);
        }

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
                        float u = (float)x / (size - 1) * 2.0f - 1.0f;
                        float v = (float)y / (size - 1) * 2.0f - 1.0f;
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
                        float len = sqrtf(dx*dx + dy*dy + dz*dz);
                        dy /= len;
                        float sky_t = dy * 0.5f + 0.5f;
                        float r_val = 0.10f + sky_t * 0.20f;
                        float g_val = 0.10f + sky_t * 0.25f;
                        float b_val = 0.15f + sky_t * 0.40f;
                        float ground_mask = dy < -0.05f ? 1.0f : 0.0f;
                        if (ground_mask > 0) { r_val = 0.08f; g_val = 0.07f; b_val = 0.06f; }
                        int idx = face * face_size + (y * size + x) * 4;
                        pixels[idx + 0] = (byte)(r_val * 255);
                        pixels[idx + 1] = (byte)(g_val * 255);
                        pixels[idx + 2] = (byte)(b_val * 255);
                        pixels[idx + 3] = 255;
                    }
                }
            }
            m_env_cubemap = Texture::CreateCubemap(size,
                TextureFormat::R8G8B8A8, FilterMode::Linear,
                SamplerAddressMode::ClampToEdge, false);
            m_env_cubemap->UpdateCubemap(pixels, 0, face_offsets);
        }
    };
}
