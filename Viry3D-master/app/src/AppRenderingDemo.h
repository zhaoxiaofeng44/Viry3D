/*
* Viry3D Comprehensive Rendering Demo
* Showcases all supported rendering effects on macOS Metal backend
*/

#include "AppInclude.h"
#include "postprocessing/Grayscale.h"
#include "postprocessing/ShowDepth.h"
#include "graphics/SkinnedMeshRenderer.h"
#include "graphics/Texture.h"
#include "graphics/Material.h"
#include "graphics/Mesh.h"
#include "graphics/RenderTarget.h"

namespace Viry3D
{
    class AppRenderingDemo : public AppImplement
    {
    public:
        Camera* m_camera = nullptr;
        Camera* m_rtt_camera = nullptr;
        Label* m_fps_label = nullptr;
        Label* m_info_label = nullptr;
        MeshRenderer* m_rtt_quad = nullptr;
        Ref<GameObject> m_model;
        Vector<Ref<SkinnedMeshRenderer>> m_blend_shape_renderers;
        Vector2 m_last_touch_pos;
        Vector3 m_camera_rot = Vector3(15, 0, 0);
        float m_time = 0;

        AppRenderingDemo()
        {
            this->InitRTTCamera();
            this->InitMainCamera();
            this->InitSkybox();
            this->InitLights();
            this->InitGeometry();
            this->InitAnimatedModel();
            this->InitRTTDisplay();
            this->InitPostProcessing();
            this->InitUI();
            Log("Viry3D Rendering Demo initialized (Metal)");
        }

        void InitMainCamera()
        {
            auto camera = GameObject::Create("MainCamera")->AddComponent<Camera>();
            Camera::SetMainCamera(camera);
            camera->GetTransform()->SetPosition(Vector3(0, 3, -8));
            camera->GetTransform()->SetRotation(Quaternion::Euler(m_camera_rot));
            camera->SetNearClip(0.1f);
            camera->SetFarClip(100);
            camera->SetDepth(1);
            camera->SetCullingMask((1 << 0) | (1 << 4));
            camera->SetClearColor(Color(0.1f, 0.1f, 0.15f, 1));
            m_camera = camera.get();
        }

        void InitRTTCamera()
        {
            const int texture_size = 512;
            auto color_texture = Texture::CreateRenderTexture(
                texture_size,
                texture_size,
                TextureFormat::R8G8B8A8,
                FilterMode::Linear,
                SamplerAddressMode::ClampToEdge);
            auto depth_texture = Texture::CreateRenderTexture(
                texture_size,
                texture_size,
                Texture::SelectDepthFormat(),
                FilterMode::Linear,
                SamplerAddressMode::ClampToEdge);

            auto camera = GameObject::Create("RTTCamera")->AddComponent<Camera>();
            camera->GetTransform()->SetPosition(Vector3(0, 2, 5));
            camera->GetTransform()->SetRotation(Quaternion::Euler(20, 180, 0));
            camera->SetNearClip(0.1f);
            camera->SetFarClip(100);
            camera->SetDepth(0);
            camera->SetCullingMask(1 << 0);
            camera->SetRenderTarget(color_texture, depth_texture);
            camera->SetClearColor(Color(0.05f, 0.05f, 0.1f, 1));
            m_rtt_camera = camera.get();
        }

        void InitSkybox()
        {
            auto skybox = GameObject::Create("Skybox")->AddComponent<Skybox>();
            skybox->SetColor(Color(1.0f, 1.0f, 1.0f, 0.0f));
            skybox->SetTexture(Resources::LoadTexture("texture/env/prefilter.tex"), 0.0f);
        }

        void InitLights()
        {
            // Directional light (warm sun)
            auto dir_light = GameObject::Create("DirLight")->AddComponent<Light>();
            dir_light->GetTransform()->SetRotation(Quaternion::Euler(50, 120, 0));
            dir_light->SetType(LightType::Directional);
            dir_light->SetColor(Color(1.0f, 0.9f, 0.7f, 1));
            dir_light->EnableShadow(true);
            dir_light->SetShadowTextureSize(2048);
            dir_light->SetOrthographicSize(10);
            dir_light->SetNearClip(-10);
            dir_light->SetFarClip(10);
            dir_light->SetCullingMask(1 << 0);

            // Spot light (green accent)
            auto spot_light = GameObject::Create("SpotLight")->AddComponent<Light>();
            spot_light->GetTransform()->SetPosition(Vector3(3, 5, -2));
            spot_light->GetTransform()->SetRotation(Quaternion::Euler(60, -30, 0));
            spot_light->SetType(LightType::Spot);
            spot_light->SetColor(Color(0.3f, 1.0f, 0.4f, 1));
            spot_light->SetRange(15);
            spot_light->EnableShadow(true);
            spot_light->SetShadowTextureSize(1024);
            spot_light->SetCullingMask(1 << 0);

            // Point light (blue accent)
            auto point_light = GameObject::Create("PointLight")->AddComponent<Light>();
            point_light->GetTransform()->SetPosition(Vector3(-3, 2, 0));
            point_light->SetType(LightType::Point);
            point_light->SetColor(Color(0.4f, 0.5f, 1.0f, 1));
            point_light->SetRange(10);
            point_light->SetCullingMask(1 << 0);
        }

        void InitGeometry()
        {
            auto material = RefMake<Material>(Shader::Find("Diffuse"));
            material->SetTexture(MaterialProperty::TEXTURE, Texture::GetSharedWhiteTexture());

            // Ground plane
            auto plane = GameObject::Create("Plane")->AddComponent<MeshRenderer>();
            plane->SetMesh(Resources::LoadMesh("Library/unity default resources.Plane.mesh"));
            plane->SetMaterial(material);
            plane->EnableRecieveShadow(true);

            // Sphere
            auto sphere = GameObject::Create("Sphere")->AddComponent<MeshRenderer>();
            sphere->GetTransform()->SetPosition(Vector3(-3, 1, 0));
            sphere->SetMesh(Resources::LoadMesh("Library/unity default resources.Sphere.mesh"));
            sphere->SetMaterial(material);
            sphere->EnableCastShadow(true);

            // Cube
            auto cube = GameObject::Create("Cube")->AddComponent<MeshRenderer>();
            cube->GetTransform()->SetPosition(Vector3(3, 0.5f, 0));
            cube->SetMesh(Resources::LoadMesh("Library/unity default resources.Cube.mesh"));
            cube->SetMaterial(material);
            cube->EnableCastShadow(true);

            // Capsule
            auto capsule = GameObject::Create("Capsule")->AddComponent<MeshRenderer>();
            capsule->GetTransform()->SetPosition(Vector3(0, 1, 3));
            capsule->SetMesh(Resources::LoadMesh("Library/unity default resources.Capsule.mesh"));
            capsule->SetMaterial(material);
            capsule->EnableCastShadow(true);

            // Cylinder
            auto cylinder = GameObject::Create("Cylinder")->AddComponent<MeshRenderer>();
            cylinder->GetTransform()->SetPosition(Vector3(-3, 0.5f, 3));
            cylinder->SetMesh(Resources::LoadMesh("Library/unity default resources.Cylinder.mesh"));
            cylinder->SetMaterial(material);
            cylinder->EnableCastShadow(true);

            // Second row with KTX texture
            auto texture = Texture::LoadFromKTXFile(
                Engine::Instance()->GetDataPath() + "/texture/ktx/logo_JPG_BC1_RGB.KTX",
                FilterMode::Linear,
                SamplerAddressMode::ClampToEdge);

            if (texture)
            {
                auto tex_material = RefMake<Material>(Shader::Find("Unlit/Texture"));
                tex_material->SetTexture(MaterialProperty::TEXTURE, texture);

                auto tex_cube = GameObject::Create("TexCube")->AddComponent<MeshRenderer>();
                tex_cube->GetTransform()->SetPosition(Vector3(3, 0.5f, 3));
                tex_cube->SetMesh(Resources::LoadMesh("Library/unity default resources.Cube.mesh"));
                tex_cube->SetMaterial(tex_material);
                tex_cube->EnableCastShadow(true);
            }
        }

        void InitAnimatedModel()
        {
            auto model = Resources::LoadGameObject("Resources/res/model/unitychan/unitychan.go");
            if (model)
            {
                model->GetTransform()->SetPosition(Vector3(0, 0, 0));
                model->GetTransform()->SetRotation(Quaternion::Euler(0, 180, 0));
                auto anim = model->GetComponent<Animation>();
                if (anim)
                {
                    anim->Play(0);
                }
                m_model = model;

                auto skinned = model->GetComponentsInChildren<SkinnedMeshRenderer>();
                for (int i = 0; i < skinned.Size(); ++i)
                {
                    auto& mesh = skinned[i]->GetMesh();
                    if (mesh && mesh->GetBlendShapes().Size() > 0)
                    {
                        m_blend_shape_renderers.Add(skinned[i]);
                    }
                }
            }
        }

        void InitRTTDisplay()
        {
            if (!m_rtt_camera) return;

            auto material = RefMake<Material>(Shader::Find("Unlit/Texture"));
            material->SetTexture(MaterialProperty::TEXTURE, m_rtt_camera->GetRenderTargetColor());
            if (Engine::Instance()->GetBackend() == filament::backend::Backend::OPENGL)
            {
                material->SetVector(MaterialProperty::TEXTURE_SCALE_OFFSET, Vector4(1, -1, 0, 1));
            }

            auto quad = GameObject::Create("RTTDisplay")->AddComponent<MeshRenderer>();
            quad->GetGameObject()->SetLayer(4);
            quad->GetTransform()->SetPosition(Vector3(-4, 3, 2));
            quad->GetTransform()->SetRotation(Quaternion::Euler(0, 40, 0));
            quad->GetTransform()->SetScale(Vector3(2, 2, 1));
            quad->SetMesh(Mesh::GetSharedQuadMesh());
            quad->SetMaterial(material);
            m_rtt_quad = quad.get();
        }

        void InitPostProcessing()
        {
            if (!m_camera) return;

            auto bloom = m_camera->GetGameObject()->AddComponent<Bloom>();
            bloom->SetIntensity(15.0f);
            bloom->SetThreshold(0.8f);
            bloom->SetSoftKnee(0.5f);
            bloom->SetDiffusion(5.0f);

            auto dof = m_camera->GetGameObject()->AddComponent<DepthOfField>();
            dof->SetFocusDistance(8.0f);
            dof->SetAperture(2.0f);
            dof->SetFocalLength(50);
        }

        void InitUI()
        {
            auto ui_camera = GameObject::Create("UICamera")->AddComponent<Camera>();
            ui_camera->SetClearFlags(CameraClearFlags::Nothing);
            ui_camera->SetDepth(2);
            ui_camera->SetCullingMask(1 << 1);

            auto canvas = GameObject::Create("Canvas")->AddComponent<CanvasRenderer>(FilterMode::Linear);
            canvas->GetGameObject()->SetLayer(1);
            canvas->SetCamera(ui_camera);

            // FPS label
            auto fps_label = RefMake<Label>();
            fps_label->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            fps_label->SetPivot(Vector2(0, 0));
            fps_label->SetOffset(Vector2i(10, 5));
            fps_label->SetColor(Color(1, 1, 0, 1));
            fps_label->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Top);
            canvas->AddView(fps_label);
            m_fps_label = fps_label.get();

            // Info label
            auto info_label = RefMake<Label>();
            info_label->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            info_label->SetPivot(Vector2(0, 0));
            info_label->SetOffset(Vector2i(10, 30));
            info_label->SetColor(Color(0.8f, 0.8f, 1.0f, 1));
            info_label->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Top);
            info_label->SetText(
                "Viry3D Rendering Demo - Metal Backend\n"
                "Effects: Skybox | MultiLight | Shadow | Bloom | DoF\n"
                "         Skeletal Anim | BlendShape | RTT | KTX Texture\n"
                "Controls: WASDQE + Mouse Drag");
            canvas->AddView(info_label);
            m_info_label = info_label.get();
        }

        void UpdateBlendShapes()
        {
            float blink_cycle = fmodf(m_time, 3.0f);
            float blink = (blink_cycle < 0.15f) ? sinf(blink_cycle / 0.15f * 3.14159f) : 0;

            for (int i = 0; i < m_blend_shape_renderers.Size(); ++i)
            {
                auto& smr = m_blend_shape_renderers[i];
                auto& mesh = smr->GetMesh();
                const auto& shapes = mesh->GetBlendShapes();
                for (int j = 0; j < shapes.Size(); ++j)
                {
                    const auto& name = shapes[j].name;
                    float weight = 0;
                    if (name.Contains("SMILE1"))
                    {
                        weight = (sinf(m_time * 0.8f) + 1.0f) * 0.35f;
                    }
                    else if (name.Contains("MTH_A"))
                    {
                        weight = (sinf(m_time * 3.0f) + 1.0f) * 0.25f;
                    }
                    else if (name.Contains("MTH_O"))
                    {
                        weight = (sinf(m_time * 3.0f + 1.5f) + 1.0f) * 0.2f;
                    }
                    else if (name.Contains("EYE_DEF_C"))
                    {
                        weight = blink;
                    }
                    else if (name.Contains("BLW_SAP"))
                    {
                        weight = blink * 0.5f;
                    }
                    smr->SetBlendShapeWeight(name, weight);
                }
            }
        }

        void Update()
        {
            m_time += Time::GetDeltaTime();

            if (m_fps_label)
            {
                m_fps_label->SetText(String::Format("FPS:%d  DC:%d", Time::GetFPS(), Time::GetDrawCall()));
            }

            this->UpdateBlendShapes();

            // Camera control - mouse drag
            if (Input::GetTouchCount() > 0)
            {
                const Touch& touch = Input::GetTouch(0);
                if (touch.phase == TouchPhase::Began)
                {
                    m_last_touch_pos = touch.position;
                }
                else if (touch.phase == TouchPhase::Moved)
                {
                    Vector2 delta = touch.position - m_last_touch_pos;
                    m_last_touch_pos = touch.position;
                    m_camera_rot.y += delta.x * 0.1f;
                    m_camera_rot.x += -delta.y * 0.1f;
                    m_camera->GetTransform()->SetRotation(Quaternion::Euler(m_camera_rot));
                }
            }

            // Keyboard camera movement
            float move_speed = 0.08f;
            if (Input::GetKey(KeyCode::W))
            {
                Vector3 forward = m_camera->GetTransform()->GetForward();
                m_camera->GetTransform()->SetPosition(m_camera->GetTransform()->GetPosition() + forward * move_speed);
            }
            if (Input::GetKey(KeyCode::S))
            {
                Vector3 forward = m_camera->GetTransform()->GetForward();
                m_camera->GetTransform()->SetPosition(m_camera->GetTransform()->GetPosition() - forward * move_speed);
            }
            if (Input::GetKey(KeyCode::A))
            {
                Vector3 right = m_camera->GetTransform()->GetRight();
                m_camera->GetTransform()->SetPosition(m_camera->GetTransform()->GetPosition() - right * move_speed);
            }
            if (Input::GetKey(KeyCode::D))
            {
                Vector3 right = m_camera->GetTransform()->GetRight();
                m_camera->GetTransform()->SetPosition(m_camera->GetTransform()->GetPosition() + right * move_speed);
            }
            if (Input::GetKey(KeyCode::Q))
            {
                Vector3 up = m_camera->GetTransform()->GetUp();
                m_camera->GetTransform()->SetPosition(m_camera->GetTransform()->GetPosition() + up * move_speed);
            }
            if (Input::GetKey(KeyCode::E))
            {
                Vector3 up = m_camera->GetTransform()->GetUp();
                m_camera->GetTransform()->SetPosition(m_camera->GetTransform()->GetPosition() - up * move_speed);
            }
        }
    };
}
