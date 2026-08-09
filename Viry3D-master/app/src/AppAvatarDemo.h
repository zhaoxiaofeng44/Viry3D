#pragma once

#include "AppInclude.h"
#include "avatar/BoneShapeDriver.h"
#include "ui/ImGuiRenderer.h"
#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"  // ClearActiveID for drag-scroll steal
#include "json/json.h"
#include "container/Map.h"
#include <cstdlib>
#include <cstring>

namespace Viry3D
{
    // Character-creation demo: loads the offline-converted HoneySelect models
    // (tool/fbx_export pipeline), assembles them exactly like the Unity
    // reference scene (Export.unity) and drives face/body shape categories
    // through BoneShapeDriver components.
    //
    // Assembly rules (from res/model/hs/attach.json, extracted from the scene):
    //   body/top/bot/shoe -> children of a common root, identical local TRS
    //   head              -> parented to the body's cf_J_Head_s bone,
    //                        TRS pos(0,-0.002935,0.00023) rot(0,1,0,0) scale(0.01)
    //   hair_f_1/hair_b   -> children of the head prefab root
    class AppAvatarDemo : public AppImplement
    {
    public:
        AppAvatarDemo()
        {
            const char* spin = getenv("AVATAR_SPIN");
            if (spin)
            {
                m_spin_mode = String(spin) == "head" ? 1 : 2;
            }
            const char* cam = getenv("AVATAR_CAM");  // TEMP: "yaw pitch dist targetY"
            if (cam)
            {
                float yaw = 0.0f, pitch = 0.0f, dist = 2.2f, ty = 0.9f;
                if (sscanf(cam, "%f %f %f %f", &yaw, &pitch, &dist, &ty) >= 2)
                {
                    m_camera_rot = Vector3(pitch, yaw, 0);
                    m_camera_distance = dist;
                    m_camera_target = Vector3(0, ty, 0);
                }
            }
            this->LoadAttachInfo();
            this->InitScene();
            this->LoadCharacter();
            this->InitDrivers();
            this->InitAnimations();
            // TEMP: AVATAR_ANIM=<index> plays a clip at startup (0=ani01 1=ani02 2=ani03 3=tachi)
            const char* anim_env = getenv("AVATAR_ANIM");
            if (anim_env)
            {
                this->PlayAnim(atoi(anim_env));
            }
            this->InitUI();
        }

        virtual ~AppAvatarDemo()
        {
        }

    private:
        struct AttachTRS
        {
            bool found = false;
            Vector3 pos;
            Quaternion rot;
            Vector3 scale = Vector3::One();
        };

        struct Part
        {
            String name;
            Ref<GameObject> go;
            BoneShapeDriver* driver = nullptr;
            // base local position (from attach.json or identity) + calibration
            // offset adjustable from the UI; applied as pos = base + cal
            Vector3 base_pos;
            Vector3 cal;
            float cal_to_cm = 10000.0f;  // display factor (head/hair: 1 unit = 1cm world)
        };

        void ApplyPartCal(Part& p)
        {
            if (p.go)
            {
                p.go->GetTransform()->SetLocalPosition(p.base_pos + p.cal);
            }
        }

        String CalPath() const
        {
            return Engine::Instance()->GetSavePath() + "/avatar_cal.json";
        }

        void SaveCals()
        {
            Json::Value root;
            for (Part* p : { &m_head, &m_hair_f, &m_hair_b, &m_top, &m_bot, &m_shoe })
            {
                if (p->go)
                {
                    Json::Value c;
                    c.append(p->cal.x); c.append(p->cal.y); c.append(p->cal.z);
                    root[p->name.CString()] = c;
                }
            }
            Json::StreamWriterBuilder writer;
            File::WriteAllText(this->CalPath(), Json::writeString(writer, root).c_str());
        }

        void LoadCals()
        {
            const String path = this->CalPath();
            if (!File::Exist(path))
            {
                return;
            }
            Json::Value root;
            Json::CharReaderBuilder builder;
            String text = File::ReadAllText(path);
            JSONCPP_STRING errs;
            std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
            if (!reader->parse(text.CString(), text.CString() + text.Size(), &root, &errs))
            {
                return;
            }
            for (Part* p : { &m_head, &m_hair_f, &m_hair_b, &m_top, &m_bot, &m_shoe })
            {
                const auto& c = root[p->name.CString()];
                if (p->go && c.isArray() && c.size() == 3)
                {
                    p->cal = Vector3(c[0].asFloat(), c[1].asFloat(), c[2].asFloat());
                    this->ApplyPartCal(*p);
                }
            }
        }

        static Ref<Transform> FindBone(const Ref<Transform>& t, const String& name)
        {
            if (!t)
            {
                return Ref<Transform>();
            }
            if (t->GetName() == name)
            {
                return t;
            }
            for (int i = 0; i < t->GetChildCount(); ++i)
            {
                auto found = FindBone(t->GetChild(i), name);
                if (found)
                {
                    return found;
                }
            }
            return Ref<Transform>();
        }

        // A SetParent quirk during .go loading can zero some bone scales.
        static void FixZeroScales(const Ref<Transform>& t)
        {
            if (!t) return;
            const auto& s = t->GetLocalScale();
            if (s.x == 0 || s.y == 0 || s.z == 0)
            {
                t->SetLocalScale(Vector3::One());
            }
            for (int i = 0; i < t->GetChildCount(); ++i)
            {
                FixZeroScales(t->GetChild(i));
            }
        }

        void LoadAttachInfo()
        {
            m_attach_trs.Clear();
            const String path = Engine::Instance()->GetDataPath() + "/Resources/res/model/hs/attach.json";
            if (!File::Exist(path))
            {
                Log("attach.json not found: %s", path.CString());
                return;
            }
            Json::Value root;
            Json::CharReaderBuilder builder;
            String text = File::ReadAllText(path);
            JSONCPP_STRING errs;
            std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
            if (!reader->parse(text.CString(), text.CString() + text.Size(), &root, &errs))
            {
                Log("attach.json parse error: %s", errs.c_str());
                return;
            }
            for (const auto& inst : root["instances"])
            {
                AttachTRS trs;
                trs.found = true;
                const auto& pos = inst["pos"];
                const auto& rot = inst["rot"];
                const auto& scale = inst["scale"];
                trs.pos = Vector3(pos[0].asFloat(), pos[1].asFloat(), pos[2].asFloat());
                trs.rot = Quaternion(rot[0].asFloat(), rot[1].asFloat(), rot[2].asFloat(), rot[3].asFloat());
                trs.scale = Vector3(scale[0].asFloat(), scale[1].asFloat(), scale[2].asFloat());
                m_attach_trs.Add(inst["prefab"].asString().c_str(), trs);
            }
        }

        AttachTRS GetAttachTRS(const String& prefab) const
        {
            const AttachTRS* trs = nullptr;
            if (m_attach_trs.TryGet(prefab, &trs))
            {
                return *trs;
            }
            return AttachTRS();
        }

        void InitScene()
        {
            auto camera = GameObject::Create("")->AddComponent<Camera>();
            Camera::SetMainCamera(camera);
            camera->GetTransform()->SetPosition(m_camera_target + Vector3(0, 0, m_camera_distance));
            camera->GetTransform()->SetRotation(Quaternion::Euler(m_camera_rot));
            camera->SetNearClip(0.03f);
            camera->SetFarClip(100);
            camera->SetDepth(0);
            camera->SetCullingMask(1 << 0);
            camera->SetClearColor(Color(0.10f, 0.11f, 0.13f, 1));
            camera->EnableFrustumCulling(false);
            m_camera = camera.get();

            // hemispherical environment fill (see HS/CharaCommon.lua skin_fs):
            // a soft, slightly warm ambient so shadowed skin keeps detail
            Light::SetAmbientColor(Color(0.62f, 0.59f, 0.57f, 1));

            // key light at the character's upper-left-front; the offset is
            // relative to the CAMERA (re-applied every frame in UpdateCamera)
            // so the light stays put on screen while the view orbits, like a
            // photographer's lamp carried with the camera
            auto light = GameObject::Create("")->AddComponent<Light>();
            light->GetTransform()->SetRotation(Quaternion::Euler(38, -35, 0));
            light->SetType(LightType::Directional);
            light->SetIntensity(0.75f);
            light->SetColor(Color(1.0f, 0.96f, 0.90f, 1));
            m_key_light = light.get();
        }

        Part LoadPart(const String& name)
        {
            Part part;
            part.name = name;
            part.go = Resources::LoadGameObject("Resources/res/model/hs/" + name + ".go");
            if (!part.go)
            {
                Log("failed to load %s.go", name.CString());
            }
            return part;
        }

        void LoadCharacter()
        {
            m_root = GameObject::Create("Player");

            // body + clothes share the same local TRS under the scene root;
            // the scene offset/rotation is dropped so the character stands at
            // the origin facing -Z
            m_body = this->LoadPart("body");
            m_top = this->LoadPart("top");
            m_bot = this->LoadPart("bot");
            m_shoe = this->LoadPart("shoe");
            for (Part* p : { &m_body, &m_top, &m_bot, &m_shoe })
            {
                if (p->go)
                {
                    p->go->GetTransform()->SetParent(m_root->GetTransform());
                    // clothes' local units are world meters under the identity root
                    p->cal_to_cm = 100.0f;
                }
            }
            // visually-tuned garment alignment defaults (world meters)
            m_top.cal = Vector3(0.0f, 0.0220f, 0.0039f);
            m_bot.cal = Vector3(0.0f, -0.0375f, 0.0194f);
            m_shoe.cal = Vector3(0.0f, -0.0246f, -0.0207f);
            for (Part* p : { &m_top, &m_bot, &m_shoe })
            {
                this->ApplyPartCal(*p);
            }

            // head -> body's cf_J_Head_s bone, with the scene's exact local TRS
            m_head = this->LoadPart("head");
            if (m_body.go && m_head.go)
            {
                auto head_bone = this->FindBone(m_body.go->GetTransform(), "cf_J_Head_s");
                if (head_bone)
                {
                    m_head.go->GetTransform()->SetParent(head_bone);
                    AttachTRS trs = this->GetAttachTRS("head");
                    m_head.base_pos = trs.pos;
                    m_head.cal = Vector3(0.0f, 0.0004f, -0.0003f);  // tuned: up 4cm, back 3cm
                    this->ApplyPartCal(m_head);
                    m_head.go->GetTransform()->SetLocalRotation(trs.rot);
                    m_head.go->GetTransform()->SetLocalScale(trs.scale);
                }
                else
                {
                    Log("cf_J_Head_s bone not found in body; head will not be attached");
                }
            }

            // hair -> head prefab root, scene local TRS
            m_hair_f = this->LoadPart("hair_f_1");
            m_hair_b = this->LoadPart("hair_b");
            for (Part* p : { &m_hair_f, &m_hair_b })
            {
                if (!p->go || !m_head.go)
                {
                    continue;
                }
                p->go->GetTransform()->SetParent(m_head.go->GetTransform());
                AttachTRS trs = this->GetAttachTRS(p->name);
                p->base_pos = trs.pos;
                // hair sits under the head root (world scale 1.0): local unit = 1 world meter
                p->cal_to_cm = 100.0f;
                // visually-tuned hair alignment defaults (world meters)
                if (p->name == "hair_f_1")
                {
                    p->cal = Vector3(0.0f, -0.0388f, -0.0207f);
                }
                else
                {
                    p->cal = Vector3(0.0f, -0.0970f, -0.0168f);
                }
                this->ApplyPartCal(*p);
                p->go->GetTransform()->SetLocalRotation(trs.rot);
                p->go->GetTransform()->SetLocalScale(trs.scale);
            }

            // eye stack draw order: the head is ONE SkinnedMeshRenderer mixing
            // opaque (face/teeth/socket) and transparent (white/iris/shadow/
            // lash/brow) materials; the renderer now draws submeshes in
            // material-queue order, so assign Unity-style queues to stack the
            // eye layers: white base < iris < shadow decal < lash/brow
            if (m_head.go)
            {
                auto queue_for = [](const String& n) -> int {
                    const int G = (int) Shader::Queue::Geometry;
                    if (n == "MatEyeWhite") return G + 1;
                    if (n == "MatEyeBall") return G + 2;
                    if (n == "MatEyeOut") return G + 3;
                    if (n == "MatEyelash" || n == "MatEyebow") return G + 4;
                    return -1;
                };
                auto smrs = m_head.go->GetComponentsInChildren<SkinnedMeshRenderer>();
                for (auto& smr : smrs)
                {
                    auto mats = smr->GetMaterials();
                    bool touched = false;
                    for (auto& m : mats)
                    {
                        if (m)
                        {
                            int q = queue_for(m->GetName());
                            if (q > 0)
                            {
                                m->SetQueue(q);
                                touched = true;
                            }
                        }
                    }
                    if (touched)
                    {
                        smr->SetMaterials(mats);
                    }
                }

                // TEMP isolation hook: AVATAR_EYE_DEBUG="EyeOut,EyeBag" nulls the
                // matching material slots to single-layer screenshots. Remove
                // before release.
                const char* eye_debug = getenv("AVATAR_EYE_DEBUG");
                if (eye_debug)
                {
                    for (auto& smr : smrs)
                    {
                        auto mats = smr->GetMaterials();
                        bool touched = false;
                        for (auto& m : mats)
                        {
                            if (!m) continue;
                            if (strstr(eye_debug, m->GetName().CString()) != nullptr)
                            {
                                m = Ref<Material>();
                                touched = true;
                            }
                        }
                        if (touched)
                        {
                            smr->SetMaterials(mats);
                        }
                    }
                }
            }

            FixZeroScales(m_root->GetTransform());
            this->LoadCals();

            // TEMP: AVATAR_HIDE="hair_f_1,hair_b,top,bot,shoe" hides parts
            const char* hide = getenv("AVATAR_HIDE");
            if (hide)
            {
                String spec(hide);
                auto tokens = spec.Split(",");
                for (Part* p : { &m_body, &m_head, &m_top, &m_bot, &m_shoe, &m_hair_f, &m_hair_b })
                {
                    for (auto& t : tokens)
                    {
                        if (p->go && t == p->name)
                        {
                            p->go->SetActive(false);
                        }
                    }
                }
            }
        }

        void InitAnimations()
        {
            Vector<Ref<AnimationClip>> clips;
            for (const char* name : { "ani01", "ani02", "ani03", "tachi_pose06" })
            {
                auto clip = Resources::LoadAnimationClip(String("Resources/res/anim/") + name + ".clip");
                if (clip)
                {
                    clips.Add(clip);
                }
                else
                {
                    Log("anim clip missing: %s", name);
                }
            }
            if (clips.Empty())
            {
                return;
            }
            for (Part* p : { &m_body, &m_top, &m_bot, &m_shoe })
            {
                if (!p->go)
                {
                    continue;
                }
                auto anim = p->go->AddComponent<Animation>();
                anim->SetClips(clips);
            }
        }

        void PlayAnim(int index)
        {
            for (Part* p : { &m_body, &m_top, &m_bot, &m_shoe })
            {
                if (!p->go)
                {
                    continue;
                }
                auto anim = p->go->GetComponent<Animation>();
                if (anim)
                {
                    if (index < 0)
                    {
                        anim->Stop();
                    }
                    else
                    {
                        anim->Play(index);
                    }
                }
            }
        }

        void InitDrivers()
        {
            const String dir = "Resources/res/avatar/";
            if (m_head.go)
            {
                auto driver = m_head.go->AddComponent<BoneShapeDriver>();
                if (driver->Load(BoneShapeSection::Head,
                                 m_head.go->GetTransform(),
                                 dir + "cf_headBoneOld.txt",
                                 dir + "cf_headBone.txt",
                                 dir + "cf_customhead.txt",
                                 dir + "cf_anmShapeHead.txt",
                                 dir + "cf_headCategory.txt"))
                {
                    m_head.driver = driver.get();
                }
                Log("head driver: %d categories, %d/%d bones bound",
                    driver->GetCategoryCount(),
                    driver->GetBoundBoneCount(),
                    driver->GetBoundBoneCount() + driver->GetMissingBoneCount());
            }

            // body categories drive body + all clothes (same cf_J_* skeletons)
            for (Part* p : { &m_body, &m_top, &m_bot, &m_shoe })
            {
                if (!p->go)
                {
                    continue;
                }
                auto driver = p->go->AddComponent<BoneShapeDriver>();
                if (driver->Load(BoneShapeSection::Body,
                                 p->go->GetTransform(),
                                 dir + "cf_bodyBoneOld.txt",
                                 dir + "cf_bodyBone.txt",
                                 dir + "cf_custombody.txt",
                                 dir + "cf_anmShapeBody.txt",
                                 dir + "cf_bodyCategory.txt"))
                {
                    p->driver = driver.get();
                }
                Log("%s driver: %d categories, %d/%d bones bound",
                    p->name.CString(),
                    driver->GetCategoryCount(),
                    driver->GetBoundBoneCount(),
                    driver->GetBoundBoneCount() + driver->GetMissingBoneCount());
            }

            // TEMP smoke-test hook: AVATAR_PROBE="head:0:1;body:0:0" applies
            // category values right after binding. Remove before release.
            const char* probe = getenv("AVATAR_PROBE");
            if (probe)
            {
                String spec(probe);
                auto tokens = spec.Split(";");
                for (auto& t : tokens)
                {
                    auto kv = t.Split(":");
                    if (kv.Size() == 2 && kv[0] == "presets")
                    {
                        if (kv[1] == "save") this->SavePresets();
                        if (kv[1] == "load") this->LoadPresets();
                        continue;
                    }
                    if (kv.Size() != 3) continue;
                    int id = atoi(kv[1].CString());
                    float val = (float) atof(kv[2].CString());
                    if (kv[0] == "head" && m_head.driver)
                    {
                        m_head.driver->SetCategoryValue(id, val);
                    }
                    else if (kv[0] == "body")
                    {
                        this->SetBodyCategoryValue(id, val);
                    }
                }
            }
        }

        // TEMP: dump runtime bone/root world positions for offline comparison
        void DumpWorldPositions(const char* tag)
        {
            auto dump_one = [tag](const String& label, const Ref<Transform>& t) {
                if (!t) { Log("%s %s: <null>", tag, label.CString()); return; }
                Vector3 p = t->GetLocalToWorldMatrix().MultiplyPoint3x4(Vector3(0, 0, 0));
                Log("%s %s world=(%.4f, %.4f, %.4f)", tag, label.CString(), p.x, p.y, p.z);
            };
            if (m_body.go)
            {
                dump_one("body.cf_J_Neck", FindBone(m_body.go->GetTransform(), "cf_J_Neck"));
                dump_one("body.cf_J_Head", FindBone(m_body.go->GetTransform(), "cf_J_Head"));
                dump_one("body.cf_J_Head_s", FindBone(m_body.go->GetTransform(), "cf_J_Head_s"));
                dump_one("body.cf_J_Spine02", FindBone(m_body.go->GetTransform(), "cf_J_Spine02"));
            }
            if (m_top.go)
            {
                dump_one("top.cf_J_Spine02", FindBone(m_top.go->GetTransform(), "cf_J_Spine02"));
                dump_one("top.cf_J_Hips", FindBone(m_top.go->GetTransform(), "cf_J_Hips"));
            }
            if (m_shoe.go)
            {
                dump_one("shoe.cf_J_Foot01_L", FindBone(m_shoe.go->GetTransform(), "cf_J_Foot01_L"));
            }

            // CPU-side skinning spot check: reproduce the shader's skinning for
            // a few vertices and print world positions, for offline comparison.
            auto skin_dump = [tag](const Ref<GameObject>& go, const String& part) {
                if (!go) return;
                auto smrs = go->GetComponentsInChildren<SkinnedMeshRenderer>();
                if (smrs.Empty()) return;
                auto smr = smrs[0];
                const auto& mesh = smr->GetMesh();
                if (!mesh) return;
                const auto& verts = mesh->GetVertices();
                const auto& bindposes = mesh->GetBindposes();
                const auto& bone_paths = smr->GetBonePaths();
                auto bones_root = smr->GetBonesRoot();
                if (!bones_root) return;
                const String& root_name = bones_root->GetName();
                int picked = 0;
                for (int i = 0; i < verts.Size() && picked < 3; i += 977)
                {
                    const auto& v = verts[i];
                    Vector3 acc(0, 0, 0);
                    for (int k = 0; k < 4; ++k)
                    {
                        float w = v.bone_weights[k];
                        int bi = (int) v.bone_indices[k];
                        if (w <= 0 || bi >= bindposes.Size() || bi >= bone_paths.Size()) continue;
                        const String& bp = bone_paths[bi];
                        if (!bp.StartsWith(root_name)) continue;
                        auto bone = bones_root->Find(bp.Substring(root_name.Size() + 1));
                        if (!bone) continue;
                        Matrix4x4 m = bone->GetLocalToWorldMatrix() * bindposes[bi];
                        acc += m.MultiplyPoint3x4(Vector3(v.vertex.x, v.vertex.y, v.vertex.z)) * w;
                    }
                    Log("%s %s skinvert[%d] world=(%.4f, %.4f, %.4f)", tag, part.CString(), i, acc.x, acc.y, acc.z);
                    picked++;
                }
            };
            skin_dump(m_body.go, "body");
            skin_dump(m_head.go, "head");
            skin_dump(m_top.go, "top");
            if (m_head.go)
            {
                dump_one("head.root", m_head.go->GetTransform());
                dump_one("head.cf_J_FaceBase", FindBone(m_head.go->GetTransform(), "cf_J_FaceBase"));
            }
        }

        void SetBodyCategoryValue(int category_id, float value)
        {
            for (Part* p : { &m_body, &m_top, &m_bot, &m_shoe })
            {
                if (p->driver)
                {
                    p->driver->SetCategoryValue(category_id, value);
                }
            }
        }

        void InitUI()
        {
            auto imgui_camera = GameObject::Create("")->AddComponent<Camera>();
            imgui_camera->SetClearFlags(CameraClearFlags::Nothing);
            imgui_camera->SetDepth(0x7fffffff);
            imgui_camera->SetCullingMask(1 << 31);

            auto imgui = GameObject::Create("")->AddComponent<ImGuiRenderer>();
            imgui->GetGameObject()->SetLayer(31);
            imgui->SetDrawAction([this]() { this->DrawUI(); });
            imgui->SetCamera(imgui_camera);
            m_imgui = imgui;

            // chunkier widgets so the panel is usable with touch
            ImGuiStyle& style = ImGui::GetStyle();
            style.FramePadding = ImVec2(10.0f, 6.0f);
            style.ItemSpacing = ImVec2(10.0f, 8.0f);
            style.ItemInnerSpacing = ImVec2(8.0f, 6.0f);
            style.GrabMinSize = 26.0f;
            style.ScrollbarSize = 24.0f;
            style.TouchExtraPadding = ImVec2(4.0f, 4.0f);
        }

        void DrawShapeSection(BoneShapeDriver* driver, bool broadcast_body)
        {
            if (driver == nullptr)
            {
                ImGui::TextDisabled("driver not loaded");
                return;
            }

            if (ImGui::Button("Reset"))
            {
                if (broadcast_body)
                {
                    for (Part* p : { &m_body, &m_top, &m_bot, &m_shoe })
                    {
                        if (p->driver) p->driver->SetAllCategoryValues(0.5f);
                    }
                }
                else
                {
                    driver->SetAllCategoryValues(0.5f);
                }
            }
            ImGui::SameLine();
            ImGui::Text("%d bones", driver->GetBoundBoneCount());

            const Vector<String>& labels = driver->GetTable().GetCategoryNames();
            for (int id = 0; id < driver->GetCategoryCount(); ++id)
            {
                if (driver->GetTable().GetCategoryEntries(id).Size() == 0)
                {
                    continue;
                }

                char name[64];
                if (id < labels.Size() && labels[id].Size() > 0)
                {
                    snprintf(name, sizeof(name), "%d %s", id, labels[id].CString());
                }
                else
                {
                    snprintf(name, sizeof(name), "category %d", id);
                }

                float value = driver->GetCategoryValue(id);
                if (ImGui::SliderFloat(name, &value, 0.0f, 1.0f))
                {
                    if (broadcast_body)
                    {
                        this->SetBodyCategoryValue(id, value);
                    }
                    else
                    {
                        driver->SetCategoryValue(id, value);
                    }
                }
            }
        }

        String PresetPath() const
        {
            return Engine::Instance()->GetSavePath() + "/avatar_presets.json";
        }

        void SavePresets()
        {
            Json::Value root;
            if (m_head.driver)
            {
                auto values = m_head.driver->SavePreset();
                for (auto v : values) root["head"].append(v);
            }
            if (m_body.driver)
            {
                auto values = m_body.driver->SavePreset();
                for (auto v : values) root["body"].append(v);
            }
            Json::StreamWriterBuilder writer;
            File::WriteAllText(this->PresetPath(), Json::writeString(writer, root).c_str());
            Log("presets saved to %s", this->PresetPath().CString());
        }

        void LoadPresets()
        {
            const String path = this->PresetPath();
            if (!File::Exist(path))
            {
                return;
            }
            Json::Value root;
            Json::CharReaderBuilder builder;
            String text = File::ReadAllText(path);
            JSONCPP_STRING errs;
            std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
            if (!reader->parse(text.CString(), text.CString() + text.Size(), &root, &errs))
            {
                Log("preset parse error: %s", errs.c_str());
                return;
            }
            auto read_values = [](const Json::Value& arr) {
                Vector<float> values;
                for (const auto& v : arr) values.Add(v.asFloat());
                return values;
            };
            if (m_head.driver && root.isMember("head"))
            {
                m_head.driver->LoadPreset(read_values(root["head"]));
            }
            if (root.isMember("body"))
            {
                auto values = read_values(root["body"]);
                for (Part* p : { &m_body, &m_top, &m_bot, &m_shoe })
                {
                    if (p->driver) p->driver->LoadPreset(values);
                }
            }
        }

        void DrawUI()
        {
            const float panel_w = 880.0f;  // ImGui units are device pixels here (440pt)
            const float win_w = (float) Engine::Instance()->GetWidth();
            const float win_h = (float) Engine::Instance()->GetHeight();

            if (!m_show_panel)
            {
                // collapsed: a thin rail pinned to the right edge with a
                // reopen button on top (same placement scheme as the panel)
                ImGui::SetNextWindowPos(ImVec2(win_w - 60.0f, 0.0f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(60.0f, win_h), ImGuiCond_Always);
                ImGui::Begin(u8"##panel_toggle", nullptr,
                             ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
                if (ImGui::Button(u8"面板", ImVec2(44.0f, 44.0f)))
                {
                    m_show_panel = true;
                }
                ImGui::End();
                return;
            }

            // control panel pinned to the right edge, full window height
            ImGui::SetNextWindowPos(ImVec2(win_w - panel_w, 0.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(panel_w, win_h), ImGuiCond_Always);
            ImGui::Begin(u8"捏人工具", nullptr, ImGuiWindowFlags_NoCollapse);

            // drag-to-scroll: a vertical-dominant drag anywhere on the panel
            // scrolls the list. Widgets that grabbed the press (slider grab,
            // button, tab) are released to the gesture; the slider's press
            // dead-zone (patched SliderBehaviorT) keeps values from smearing.
            // Presses on the scrollbar itself keep their native behavior.
            ImGuiIO& io = ImGui::GetIO();
            if (ImGui::IsWindowHovered() && io.MouseDown[0])
            {
                const float drag_dx = io.MousePos.x - io.MouseClickedPos[0].x;
                const float drag_dy = io.MousePos.y - io.MouseClickedPos[0].y;
                const float drag_adx = fabsf(drag_dx);
                const float drag_ady = fabsf(drag_dy);
                const float scrollbar_x0 = win_w - ImGui::GetStyle().ScrollbarSize - 4.0f;
                const bool on_scrollbar = io.MouseClickedPos[0].x >= scrollbar_x0;
                if (!on_scrollbar && drag_ady > 8.0f && drag_ady > drag_adx * 1.2f)
                {
                    if (ImGui::IsAnyItemActive())
                    {
                        ImGui::ClearActiveID();
                    }
                    ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
                }
            }
            // TEMP scroll diagnostics, remove before release
            if (getenv("AVATAR_SCROLL_DEBUG"))
            {
                ImGui::Text("hover=%d anyactive=%d dragging=%d scrollY=%.0f maxY=%.0f delta=%.1f,%.1f capture=%d",
                            (int) ImGui::IsWindowHovered(), (int) ImGui::IsAnyItemActive(),
                            (int) ImGui::IsMouseDragging(0), ImGui::GetScrollY(), ImGui::GetScrollMaxY(),
                            ImGui::GetIO().MouseDelta.x, ImGui::GetIO().MouseDelta.y,
                            (int) ImGui::GetIO().WantCaptureMouse);
            }

            if (ImGui::Button(u8"收起面板"))
            {
                m_show_panel = false;
            }
            ImGui::SameLine();
            ImGui::Text(u8"单指/左键: 旋转  双指滑动: 平移  捏合/滚轮: 缩放");
            ImGui::Separator();

            if (ImGui::BeginTabBar("sections"))
            {
                if (ImGui::BeginTabItem(u8"脸型"))
                {
                    this->DrawShapeSection(m_head.driver, false);
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem(u8"身体"))
                {
                    this->DrawShapeSection(m_body.driver, true);
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem(u8"发型"))
                {
                    bool hf = m_hair_f.go && m_hair_f.go->IsActiveSelf();
                    bool hb = m_hair_b.go && m_hair_b.go->IsActiveSelf();
                    if (ImGui::Checkbox(u8"前发", &hf) && m_hair_f.go)
                    {
                        m_hair_f.go->SetActive(hf);
                    }
                    if (ImGui::Checkbox(u8"后发", &hb) && m_hair_b.go)
                    {
                        m_hair_b.go->SetActive(hb);
                    }
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem(u8"预设"))
                {
                    if (ImGui::Button(u8"保存预设"))
                    {
                        this->SavePresets();
                    }
                    ImGui::SameLine();
                    if (ImGui::Button(u8"读取预设"))
                    {
                        this->LoadPresets();
                    }
                    ImGui::TextWrapped("%s", this->PresetPath().CString());
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }

            ImGui::Separator();
            if (ImGui::CollapsingHeader(u8"动画"))
            {
                ImGui::TextDisabled(u8"播放动作验证骨骼（站姿/三个动作）");
                const char* anims[] = { u8"站姿", u8"动作1", u8"动作2", u8"动作3" };
                int clip_index[] = { 3, 0, 1, 2 };  // tachi_pose06, ani01, ani02, ani03
                for (int i = 0; i < 4; ++i)
                {
                    if (i % 2 != 0) ImGui::SameLine();
                    if (ImGui::Button(anims[i]))
                    {
                        this->PlayAnim(clip_index[i]);
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button(u8"停止"))
                {
                    this->PlayAnim(-1);
                }
            }

            ImGui::Separator();
            if (ImGui::CollapsingHeader(u8"部件位置校准"))
            {
                ImGui::TextDisabled(u8"先选部件，再拖动微调装配位置（数值单位：厘米）");
                // part picker
                Part* parts[] = { &m_head, &m_hair_f, &m_hair_b, &m_top, &m_bot, &m_shoe };
                const char* labels[] = { u8"头部", u8"前发", u8"后发", u8"上衣", u8"下装", u8"鞋子" };
                for (int i = 0; i < 6; ++i)
                {
                    if (i % 3 != 0) ImGui::SameLine();
                    bool sel = (m_cal_part == i);
                    if (sel) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.5f, 0.8f, 1));
                    if (ImGui::Button(labels[i])) { m_cal_part = i; }
                    if (sel) ImGui::PopStyleColor();
                }
                Part* cp = parts[m_cal_part];
                if (!cp->go)
                {
                    ImGui::TextDisabled(u8"该部件未加载");
                }
                else
                {
                    float range = (cp->cal_to_cm > 1000.0f) ? 0.001f : 0.15f;
                    bool changed = false;
                    ImGui::PushID(m_cal_part);
                    changed |= ImGui::SliderFloat(u8"左/右", &cp->cal.x, -range, range, "%.5f");
                    changed |= ImGui::SliderFloat(u8"上/下", &cp->cal.y, -range, range, "%.5f");
                    changed |= ImGui::SliderFloat(u8"后/前", &cp->cal.z, -range, range, "%.5f");
                    if (ImGui::Button(u8"归零"))
                    {
                        cp->cal = Vector3(0, 0, 0);
                        changed = true;
                    }
                    ImGui::PopID();
                    if (changed)
                    {
                        this->ApplyPartCal(*cp);
                        this->SaveCals();
                    }
                    ImGui::Text(u8"当前: x=%.1f y=%.1f z=%.1f cm",
                                cp->cal.x * cp->cal_to_cm, cp->cal.y * cp->cal_to_cm, cp->cal.z * cp->cal_to_cm);
                }
            }

            ImGui::End();
        }

        // grab-the-world pan in the camera plane
        void PanCamera(float dx, float dy)
        {
            Quaternion rot = Quaternion::Euler(m_camera_rot);
            float speed = m_camera_distance * 0.0008f;
            m_camera_target = m_camera_target
                - (rot * Vector3(1, 0, 0)) * dx * speed
                - (rot * Vector3(0, 1, 0)) * dy * speed;
            m_camera_target.x = Mathf::Clamp(m_camera_target.x, -1.0f, 1.0f);
            m_camera_target.y = Mathf::Clamp(m_camera_target.y, 0.0f, 2.2f);
            m_camera_target.z = Mathf::Clamp(m_camera_target.z, -1.0f, 1.0f);
        }

        // the UI occupies a fixed strip on the right edge: full panel when
        // open, a thin rail when collapsed. Touch positions are device px.
        bool IsPointOverUI(const Vector2& p) const
        {
            const float win_w = (float) Engine::Instance()->GetWidth();
            return m_show_panel ? (p.x >= win_w - 880.0f) : (p.x >= win_w - 60.0f);
        }

        void UpdateCamera()
        {
            // while the pointer is over an ImGui window (dragging a slider,
            // clicking a tab), new gestures belong to the UI, not the scene
            bool ui_captures = false;
            if (ImGui::GetCurrentContext())
            {
                ui_captures = ImGui::GetIO().WantCaptureMouse;
            }

            // ingest this frame's touch events; on desktop a mouse drag also
            // arrives here as a fingerId-0 touch, so one path covers both
            for (int i = 0; i < Input::GetTouchCount(); ++i)
            {
                const Touch& t = Input::GetTouch(i);
                switch (t.phase)
                {
                    case TouchPhase::Began:
                        // classify by position as well: the hover-based capture
                        // flag lags a frame, which would misroute the first
                        // touch on a touchscreen (no hover there at all)
                        if (ui_captures || this->IsPointOverUI(t.position))
                        {
                            m_ui_fingers.Add(t.fingerId, true);
                        }
                        else if (!m_fingers.Contains(t.fingerId))
                        {
                            m_fingers.Add(t.fingerId, t.position);
                        }
                        break;
                    case TouchPhase::Moved:
                    case TouchPhase::Stationary:
                    {
                        Vector2* pos = nullptr;
                        if (m_fingers.TryGet(t.fingerId, &pos))
                        {
                            *pos = t.position;
                        }
                        break;
                    }
                    case TouchPhase::Ended:
                    case TouchPhase::Cancelled:
                        m_fingers.Remove(t.fingerId);
                        m_ui_fingers.Remove(t.fingerId);
                        break;
                }
            }

            const int finger_count = m_fingers.Size();
            if (finger_count != m_gesture_fingers)
            {
                // finger set changed: rebase so the next delta never jumps
                m_gesture_fingers = finger_count;
                m_gesture_valid = false;
            }

            if (finger_count == 1)
            {
                // single finger: orbit (shift+drag on desktop pans instead)
                const Vector2& pos = m_fingers.begin()->second;
                if (m_gesture_valid)
                {
                    float dx = pos.x - m_last_pos.x;
                    float dy = pos.y - m_last_pos.y;
                    bool pan = Input::GetKey(KeyCode::LeftShift) || Input::GetKey(KeyCode::RightShift);
                    if (pan)
                    {
                        this->PanCamera(dx, dy);
                    }
                    else
                    {
                        m_camera_rot.y -= dx * 0.3f;
                        m_camera_rot.x = Mathf::Clamp(m_camera_rot.x + dy * 0.3f, -80.0f, 80.0f);
                    }
                }
                m_last_pos = pos;
                m_gesture_valid = true;
            }
            else if (finger_count >= 2)
            {
                // two fingers: distance change zooms, midpoint movement pans
                auto it = m_fingers.begin();
                Vector2 p0 = it->second;
                ++it;
                Vector2 p1 = it->second;
                Vector2 mid = (p0 + p1) * 0.5f;
                float dist = (p1 - p0).Magnitude();
                if (m_gesture_valid)
                {
                    if (dist > 1.0f && m_pinch_dist > 1.0f)
                    {
                        m_camera_distance = Mathf::Clamp(
                            m_camera_distance * m_pinch_dist / dist, 0.3f, 10.0f);
                    }
                    this->PanCamera(mid.x - m_pinch_mid.x, mid.y - m_pinch_mid.y);
                }
                m_pinch_dist = dist;
                m_pinch_mid = mid;
                m_gesture_valid = true;
            }

            float wheel = Input::GetMouseScrollWheel();
            if (wheel != 0.0f && !ui_captures)
            {
                m_camera_distance = Mathf::Clamp(m_camera_distance - wheel * 0.3f, 0.3f, 10.0f);
            }

            // trackpad gestures: two-finger scroll pans, pinch zooms
            if (!ui_captures)
            {
                Vector2 gesture_pan = Input::GetGesturePan();
                if (gesture_pan.x != 0.0f || gesture_pan.y != 0.0f)
                {
                    this->PanCamera(gesture_pan.x, gesture_pan.y);
                }
                float magnify = Input::GetGestureMagnify();
                if (magnify != 0.0f)
                {
                    m_camera_distance = Mathf::Clamp(
                        m_camera_distance / (1.0f + magnify), 0.3f, 10.0f);
                }
            }

            Quaternion rotation = Quaternion::Euler(m_camera_rot);
            m_camera->GetTransform()->SetRotation(rotation);
            m_camera->GetTransform()->SetPosition(
                m_camera_target - rotation * Vector3(0, 0, m_camera_distance));

            // key light follows the view so the lit side stays on screen
            // upper-left however the camera orbits/pans
            if (m_key_light)
            {
                m_key_light->GetTransform()->SetRotation(rotation * Quaternion::Euler(38, -35, 0));
            }
        }

    public:
        void Update()
        {
            if (m_frame == 60)
            {
                this->DumpWorldPositions("runtime");
            }
            m_frame++;
            // TEMP soak hook: AVATAR_SPIN=<head|body> oscillates one category
            // every frame to exercise the driver->skinning->upload path.
            if (m_spin_mode != 0)
            {
                m_spin_time += Time::GetDeltaTime();
                float v = 0.5f + 0.5f * sinf(m_spin_time * 2.0f);
                if (m_spin_mode == 1 && m_head.driver)
                {
                    m_head.driver->SetCategoryValue(15, v);
                }
                else if (m_spin_mode == 2)
                {
                    this->SetBodyCategoryValue(1, v);
                }
            }
            this->UpdateCamera();

            auto imgui = m_imgui.lock();
            if (imgui)
            {
                imgui->UpdateImGui();
            }
        }

    private:
        Camera* m_camera = nullptr;
        Light* m_key_light = nullptr;
        Ref<GameObject> m_root;
        Part m_body, m_head, m_top, m_bot, m_shoe, m_hair_f, m_hair_b;
        WeakRef<ImGuiRenderer> m_imgui;
        Map<String, AttachTRS> m_attach_trs;

        Vector3 m_camera_target = Vector3(0, 0.9f, 0);
        Vector3 m_camera_rot = Vector3(0, 180, 0);
        float m_camera_distance = 2.2f;
        // active scene fingers (fingerId -> last position); fingers that began
        // on the UI live in m_ui_fingers and never drive the camera
        Map<int, Vector2> m_fingers;
        Map<int, bool> m_ui_fingers;
        Vector2 m_last_pos;
        Vector2 m_pinch_mid;
        float m_pinch_dist = 0.0f;
        int m_gesture_fingers = 0;
        bool m_gesture_valid = false;
        bool m_show_panel = true;
        int m_spin_mode = 0;
        float m_spin_time = 0.0f;
        int m_frame = 0;
        int m_cal_part = 0;
    };
}
