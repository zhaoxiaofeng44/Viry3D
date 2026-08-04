/*
* Viry3D Stellar Demo
* Stellar Blade-style action demo: 3D arena, character controller (Bullet),
* animation state machine + notifies, input buffering, hit-stop, lock-on camera,
* HDR pipeline + tonemapping + FXAA, outline/rim/SSS/hair shaders, enemy AI FSM.
*
* Keys:
*   WASD move / Space jump / J attack (x3 combo) / K heavy / Tab lock-on
*   LeftShift dodge / F1 HDR pipeline A/B / F2 outline A/B / F3 hair shader A/B
*   F4 orbit camera A/B (new ThirdPersonCamera vs old CameraFollow) / F5 free-fly
*/

#pragma once

#include "AppInclude.h"
#include "FighterPoses.h"
#include "graphics/SkinnedMeshRenderer.h"
#include "postprocessing/SSAO.h"
#include "postprocessing/Bloom.h"
#include "postprocessing/Tonemapping.h"
#include "postprocessing/FXAA.h"
#include "animation/Animator.h"
#include "physics/PhysicsWorld.h"
#include "physics/Collider.h"
#include "physics/Rigidbody.h"
#include "physics/CharacterController.h"
#include "gameplay/Scheduler.h"
#include "gameplay/InputManager.h"
#include "gameplay/EventSystem.h"
#include "gameplay/SaveSystem.h"
#include "gameplay/CameraFollow.h"
#include "gameplay/CameraShake.h"
#include "gameplay/LockOnCamera.h"
#include "gameplay/ThirdPersonCamera.h"
#include "ai/AIStateMachine.h"
#include "ai/Perception.h"
#include "container/ObjectPool.h"
#include <cmath>
#include <cstdlib>

namespace Viry3D
{
    static const int STELLAR_ENEMY_COUNT = 3;
    static const float STELLAR_PLAYER_HP = 150.0f;
    static const float STELLAR_ENEMY_HP = 60.0f;
    static const float STELLAR_MOVE_SPEED = 3.5f;
    static const float STELLAR_RUN_SPEED = 5.0f;

    // physics collision layers (bit per GameObject layer)
    static const uint32_t PHYS_WORLD  = 1 << 0;
    static const uint32_t PHYS_PLAYER = 1 << 3;
    static const uint32_t PHYS_ENEMY  = 1 << 4;
    static const uint32_t PHYS_CLIMB  = 1 << 5;   // climbable surfaces (layer 5)

    // animator pose ids
    enum StellarPoseId
    {
        POSE_IDLE = 0,
        POSE_RUN,
        POSE_JUMP,
        POSE_ATTACK1,
        POSE_ATTACK2,
        POSE_ATTACK3,
        POSE_HIT,
        POSE_DEAD,
        POSE_CLIMB_HANG,
        POSE_CLIMB_CYCLE,
        POSE_MANTLE,
        POSE_STAIRS,
        POSE_COUNT
    };

    struct DamageEvent
    {
        int attacker_id = 0;   // 0 = player, 1..N = enemies
        int victim_id = 0;
        float damage = 0;
        Vector3 point;
        bool heavy = false;
    };

    static MFFighterPose MFMirrorPose(const MFFighterPose& p)
    {
        MFFighterPose m = p;
        // mirror a local rotation across the sagittal plane: (x,y,z,w) -> (x,-y,-z,w),
        // so z-lean (e.g. raised arm) flips to the other side instead of crossing the body
        auto mirror = [](const Quaternion& q) { return Quaternion(q.x, -q.y, -q.z, q.w); };
        auto swap_bones = [&](MFBoneId l, MFBoneId r) {
            Quaternion ml = mirror(m.bones[l]);
            Quaternion mr = mirror(m.bones[r]);
            m.bones[l] = mr;
            m.bones[r] = ml;
        };
        swap_bones(MF_BONE_L_SHOULDER, MF_BONE_R_SHOULDER);
        swap_bones(MF_BONE_L_ARM, MF_BONE_R_ARM);
        swap_bones(MF_BONE_L_FOREARM, MF_BONE_R_FOREARM);
        swap_bones(MF_BONE_L_HAND, MF_BONE_R_HAND);
        swap_bones(MF_BONE_L_UPLEG, MF_BONE_R_UPLEG);
        swap_bones(MF_BONE_L_LEG, MF_BONE_R_LEG);
        swap_bones(MF_BONE_L_FOOT, MF_BONE_R_FOOT);
        return m;
    }

    // ─────────────── Actor (shared by player and enemies) ───────────────

    struct StellarActor
    {
        Ref<GameObject> model;
        Ref<Transform> bone_transforms[MF_BONE_COUNT];
        Quaternion base_bone_rotations[MF_BONE_COUNT];
        Vector3 base_hips_position;

        Ref<CharacterController> controller;
        Ref<Animator> animator;

        int id = 0;
        float hp = 100.0f;
        bool alive = true;

        Vector3 move_vel;        // desired horizontal velocity (gameplay/AI writes)
        Vector3 knockback_vel;   // decaying impulse from hits

        // combat hit window, driven by animator events
        bool hit_active = false;
        bool hit_done = false;

        bool FindBones()
        {
            if (!model) return false;
            auto root = model->GetTransform();
            for (int i = 0; i < MF_BONE_COUNT; ++i)
            {
                bone_transforms[i] = FindBoneRecursive(root, MF_BONE_NAMES[i]);
                if (!bone_transforms[i])
                {
                    Log("StellarDemo: bone not found: %s", MF_BONE_NAMES[i]);
                    return false;
                }
                base_bone_rotations[i] = bone_transforms[i]->GetLocalRotation();
            }
            base_hips_position = bone_transforms[MF_BONE_HIPS]->GetLocalPosition();
            return true;
        }

        static Ref<Transform> FindBoneRecursive(const Ref<Transform>& t, const char* name)
        {
            if (t->GetName() == name) return t;
            for (int i = 0; i < t->GetChildCount(); ++i)
            {
                auto found = FindBoneRecursive(t->GetChild(i), name);
                if (found) return found;
            }
            return Ref<Transform>();
        }

        void ApplyPosePart(const Quaternion* bones, const Vector3& hips_offset, const Vector<int>* bone_mask)
        {
            if (bone_mask)
            {
                for (int i = 0; i < bone_mask->Size(); ++i)
                {
                    int b = (*bone_mask)[i];
                    if (bone_transforms[b])
                        bone_transforms[b]->SetLocalRotation(base_bone_rotations[b] * bones[b]);
                }
            }
            else
            {
                for (int i = 0; i < MF_BONE_COUNT; ++i)
                {
                    if (bone_transforms[i])
                        bone_transforms[i]->SetLocalRotation(base_bone_rotations[i] * bones[i]);
                }
                if (bone_transforms[MF_BONE_HIPS])
                    bone_transforms[MF_BONE_HIPS]->SetLocalPosition(base_hips_position + hips_offset);
            }
        }

        Vector3 GetPosition() const
        {
            return model ? model->GetTransform()->GetPosition() : Vector3(0, 0, 0);
        }

        Vector3 GetForward() const
        {
            return model ? model->GetTransform()->GetForward() : Vector3(0, 0, 1);
        }

        void FaceDirection(const Vector3& dir)
        {
            if (!model || dir.SqrMagnitude() < 0.0001f) return;
            float yaw = -atan2f(dir.x, dir.z) * Mathf::Rad2Deg;
            model->GetTransform()->SetRotation(Quaternion::Euler(0, yaw, 0));
        }

        bool IsInAttackState() const
        {
            if (!animator) return false;
            const String& s = animator->GetCurrentStateName();
            return s.StartsWith("Attack");
        }
    };

    // ─────────────── Pose provider over the procedural pose library ───────────────

    class StellarPoseProvider : public PoseProvider
    {
    public:
        StellarActor* m_actor = nullptr;

        virtual int GetBoneCount() const override { return MF_BONE_COUNT; }

        virtual const String& GetBoneName(int bone) const override
        {
            static Vector<String> names;
            if (names.Size() == 0)
            {
                names.Resize(MF_BONE_COUNT);
                for (int i = 0; i < MF_BONE_COUNT; ++i)
                    names[i] = String(MF_BONE_NAMES[i]);
            }
            return names[bone];
        }

        virtual void SamplePose(int pose_id, float t, Quaternion* bones, Vector3& hips_offset) override
        {
            MFFighterPose p;
            float phase = sinf(t * 6.2831853f);

            switch (pose_id)
            {
                case POSE_IDLE:
                    p = MFPose_Idle();
                    // breathing
                    p.bones[MF_BONE_SPINE] = Quaternion::Euler(5.0f + phase * 2.0f, 0, 0);
                    break;
                case POSE_RUN:
                {
                    MFFighterPose a = MFPose_WalkForward();
                    MFFighterPose b = MFMirrorPose(a);
                    p = MFLerpPose(a, b, phase * 0.5f + 0.5f);
                    break;
                }
                case POSE_JUMP:
                    p = MFPose_Jump();
                    break;
                case POSE_ATTACK1:
                    p = (t < 0.35f) ? MFPose_LightPunchWindup() : MFPose_LightPunchStrike();
                    break;
                case POSE_ATTACK2:
                    p = (t < 0.35f) ? MFPose_LightKickWindup() : MFPose_LightKickStrike();
                    break;
                case POSE_ATTACK3:
                    p = (t < 0.35f) ? MFPose_HeavyPunchWindup() : MFPose_HeavyPunchStrike();
                    break;
                case POSE_HIT:
                    p = MFPose_HitLight();
                    break;
                case POSE_DEAD:
                    p = MFPose_Knockdown();
                    break;
                case POSE_CLIMB_HANG:
                    p = MFPose_ClimbHang();
                    // breathing sway while hanging
                    p.bones[MF_BONE_SPINE] = Quaternion::Euler(10.0f + phase * 2.0f, 0, 0);
                    break;
                case POSE_CLIMB_CYCLE:
                {
                    MFFighterPose a = MFPose_ClimbReach();
                    MFFighterPose b = MFMirrorPose(a);
                    p = MFLerpPose(a, b, phase * 0.5f + 0.5f);
                    break;
                }
                case POSE_MANTLE:
                    p = (t < 0.4f) ? MFPose_MantlePress() : MFPose_MantleUp();
                    break;
                case POSE_STAIRS:
                {
                    MFFighterPose a = MFPose_StairsStep();
                    MFFighterPose b = MFMirrorPose(a);
                    p = MFLerpPose(a, b, phase * 0.5f + 0.5f);
                    break;
                }
                default:
                    p = MFPose_Idle();
                    break;
            }

            for (int i = 0; i < MF_BONE_COUNT; ++i)
                bones[i] = p.bones[i];
            hips_offset = p.hips_offset;
        }

        virtual void ApplyPose(const Quaternion* bones, const Vector3& hips_offset, const Vector<int>* bone_mask) override
        {
            if (m_actor)
                m_actor->ApplyPosePart(bones, hips_offset, bone_mask);
        }
    };

    // ─────────────── Enemy AI ───────────────

    struct StellarEnemy;
    class AppStellarDemo;

    class PatrolState : public AIState<StellarEnemy>
    {
    public:
        virtual AIState<StellarEnemy>* Update(StellarEnemy* e, float dt) override;
    };
    class ChaseState : public AIState<StellarEnemy>
    {
    public:
        virtual AIState<StellarEnemy>* Update(StellarEnemy* e, float dt) override;
    };
    class AttackState : public AIState<StellarEnemy>
    {
    public:
        virtual void Enter(StellarEnemy* e) override;
        virtual AIState<StellarEnemy>* Update(StellarEnemy* e, float dt) override;
    };
    class StaggerState : public AIState<StellarEnemy>
    {
    public:
        virtual void Enter(StellarEnemy* e) override;
        virtual AIState<StellarEnemy>* Update(StellarEnemy* e, float dt) override;
    };
    class DeadState : public AIState<StellarEnemy>
    {
    public:
        virtual void Enter(StellarEnemy* e) override;
        virtual AIState<StellarEnemy>* Update(StellarEnemy* e, float dt) override;
    };

    struct StellarEnemy
    {
        StellarActor actor;
        Ref<Perception> perception;
        AIStateMachine<StellarEnemy> fsm;
        PatrolState* patrol_state = nullptr;
        ChaseState* chase_state = nullptr;
        AttackState* attack_state = nullptr;
        StaggerState* stagger_state = nullptr;
        DeadState* dead_state = nullptr;

        StellarActor* player_actor = nullptr;
        AppStellarDemo* demo = nullptr;

        Vector3 waypoints[2];
        int wp_index = 0;
        float attack_timer = 0;
        float stagger_timer = 0;
        float chase_timer = 0;
        bool stagger_flag = false;
        bool attack_landed = false;
    };

    // move an enemy horizontally toward a point, facing the move direction
    inline void StellarMoveToward(StellarEnemy& e, const Vector3& target, float speed)
    {
        Vector3 pos = e.actor.GetPosition();
        Vector3 dir = target - pos;
        dir.y = 0;
        float dist = dir.Magnitude();
        if (dist > 0.05f)
        {
            dir = dir * (1.0f / dist);
            e.actor.move_vel = dir * speed;
            e.actor.FaceDirection(dir);
        }
        else
        {
            e.actor.move_vel = Vector3(0, 0, 0);
        }
    }

    // ─────────────── Main demo ───────────────

    class AppStellarDemo : public AppImplement
    {
    public:
        Camera* m_camera = nullptr;
        CameraFollow* m_camera_follow = nullptr;
        ThirdPersonCamera* m_tps_camera = nullptr;
        CameraShake* m_camera_shake = nullptr;
        LockOnCamera* m_lock_on = nullptr;
        Bloom* m_bloom = nullptr;
        Tonemapping* m_tonemapping = nullptr;

        StellarActor m_player;
        StellarEnemy m_enemies[STELLAR_ENEMY_COUNT];
        StellarPoseProvider m_player_pose;
        StellarPoseProvider m_enemy_poses[STELLAR_ENEMY_COUNT];
        Ref<AnimatorController> m_controller;

        Ref<Texture> m_brdf_lut;
        Ref<Texture> m_sss_lut;
        Ref<Texture> m_env_cubemap;

        // UI
        CanvasRenderer* m_canvas = nullptr;
        Label* m_fps_label = nullptr;
        Label* m_announce_label = nullptr;
        Label* m_combo_label = nullptr;
        Label* m_help_label = nullptr;
        View* m_lock_marker = nullptr;
        struct HPBarViews { Ref<View> bg; Ref<View> bar; Ref<View> delay; };
        HPBarViews m_hp_bars[STELLAR_ENEMY_COUNT + 1];
        float m_hp_display[STELLAR_ENEMY_COUNT + 1];

        // damage numbers
        //  NOTE: life/active need explicit initializers — AppStellarDemo has a
        //  user-provided ctor, so make_shared does not zero-init the slot array,
        //  and a garbage active==true slot dereferences its null label on frame 1.
        static const int DMG_MAX = 16;
        struct DamageNumberSlot { Ref<Label> label; Vector3 world_pos; float life = 0; bool active = false; };
        DamageNumberSlot m_dmg_numbers[DMG_MAX];
        ObjectPool<Label> m_dmg_pool;

        // combat
        int m_combo_count = 0;
        float m_combo_timer = 0;
        int m_best_combo = 0;
        float m_bloom_flash = 0;
        float m_announce_timer = 0;
        bool m_hdr_enabled = true;
        bool m_outline_enabled = true;
        bool m_hair_shader_enabled = true;

        // climbing traversal state (tech verification: wall climb + mantle)
        Vector3 m_world_gravity = Vector3(0, -25, 0);
        enum ClimbState { CLIMB_NONE = 0, CLIMB_CLIMBING, CLIMB_MANTLE };
        ClimbState m_climb_state = CLIMB_NONE;
        Vector3 m_climb_normal;          // wall normal, pointing away from the wall
        Vector3 m_mantle_target;         // current mantle waypoint
        Vector3 m_mantle_t2;             // second waypoint (over the ledge)
        int m_mantle_phase = 0;
        bool m_can_climb = false;        // climbable wall detected this frame
        Label* m_climb_hint = nullptr;

        // material swap sets for F2/F3 toggles (player renderers)
        struct MaterialSwap { Ref<MeshRenderer> renderer; Ref<Material> on; Ref<Material> off; };
        Vector<MaterialSwap> m_outline_swaps;
        Vector<MaterialSwap> m_hair_swaps;

        // particles (same CPU scheme as the fight demos)
        static const int PARTICLE_MAX = 256;
        struct Particle
        {
            Vector3 pos;
            Vector3 vel;
            Color color;
            float size;
            float life;
            float max_life;
            bool active = false;
        };
        Particle m_particles[PARTICLE_MAX];
        Ref<Material> m_particle_mat;
        Ref<MeshRenderer> m_particle_renderer;
        Ref<Mesh> m_particle_mesh;

        AppStellarDemo()
        {
            srand((unsigned int) Time::GetTimeMS());

            this->GenerateBRDFLut();
            this->GenerateSSSLut();
            this->GenerateEnvCubemap();
            this->WarmupShaders();

            PhysicsWorld::Create(m_world_gravity);

            this->RegisterInput();
            this->InitCamera();
            this->InitSkybox();
            this->InitLights();
            this->InitArena();

            m_controller = this->BuildAnimatorController();

            this->InitPlayer();
            this->InitEnemies();
            this->InitCombat();
            this->InitUI();
            this->InitParticles();

            Json::Value save;
            if (SaveSystem::Load("stellar_demo", save) && save.isMember("best_combo"))
            {
                m_best_combo = save["best_combo"].asInt();
            }

            this->ShowAnnouncement("STELLAR DEMO", 2.5f);
            Log("StellarDemo: init done (best combo %d)", m_best_combo);
        }

        // ─────────────── LUT generation (same as fight demos) ───────────────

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

        void GenerateSSSLut()
        {
            const int size = 128;
            ByteBuffer pixels(size * size * 4);
            for (int y = 0; y < size; ++y)
            {
                float curvature = (float)(y + 0.5f) / size;
                float scatter = 0.1f + curvature * 3.0f;
                for (int x = 0; x < size; ++x)
                {
                    float NdotL_remapped = (float)(x + 0.5f) / size;
                    float NdotL = NdotL_remapped * 2.0f - 1.0f;
                    float diffuse = expf(-NdotL * NdotL / (2.0f * scatter * scatter + 0.001f));
                    float wrap = (NdotL + 0.5f) / 1.5f;
                    if (wrap < 0) wrap = 0;
                    float result = diffuse * 0.3f + wrap * 0.7f;
                    if (result > 1.0f) result = 1.0f;
                    float r_shift = result * 1.0f;
                    float g_shift = result * 0.85f + 0.05f * (1.0f - NdotL_remapped) * curvature;
                    float b_shift = result * 0.7f + 0.1f * (1.0f - NdotL_remapped) * curvature;
                    if (r_shift > 1.0f) r_shift = 1.0f;
                    if (g_shift > 1.0f) g_shift = 1.0f;
                    if (b_shift > 1.0f) b_shift = 1.0f;
                    int idx = (y * size + x) * 4;
                    pixels[idx + 0] = (byte)(r_shift * 255.0f);
                    pixels[idx + 1] = (byte)(g_shift * 255.0f);
                    pixels[idx + 2] = (byte)(b_shift * 255.0f);
                    pixels[idx + 3] = 255;
                }
            }
            m_sss_lut = Texture::CreateTexture2DFromMemory(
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
                        float r_val = 0.08f + sky_t * 0.25f;
                        float g_val = 0.08f + sky_t * 0.3f;
                        float b_val = 0.15f + sky_t * 0.45f;
                        if (dy < -0.05f)
                        {
                            r_val = 0.08f; g_val = 0.07f; b_val = 0.06f;
                        }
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

        void WarmupShaders()
        {
            Vector<std::pair<String, Vector<String>>> combos;

            Vector<String> hdr = { "HDR_ON" };
            Vector<String> skin_hdr = { "SKIN_ON", "HDR_ON" };
            Vector<String> skin_shadow_hdr = { "SKIN_ON", "RECIEVE_SHADOW_ON", "HDR_ON" };
            Vector<String> skin_sss_shadow_hdr = { "SKIN_ON", "SSS_ON", "RECIEVE_SHADOW_ON", "HDR_ON" };
            Vector<String> skin_add_hdr = { "SKIN_ON", "LIGHT_ADD_ON", "HDR_ON" };
            Vector<String> skin_shadow_add_hdr = { "SKIN_ON", "RECIEVE_SHADOW_ON", "LIGHT_ADD_ON", "HDR_ON" };
            Vector<String> shadow = { };
            Vector<String> shadow_skin = { "SKIN_ON" };

            combos.Add({ "PBR_Fighting", hdr });
            combos.Add({ "PBR_Fighting", skin_hdr });
            combos.Add({ "PBR_Fighting", skin_shadow_hdr });
            combos.Add({ "PBR_Fighting", skin_sss_shadow_hdr });
            combos.Add({ "PBR_Fighting", skin_add_hdr });
            combos.Add({ "PBR_Fighting", skin_shadow_add_hdr });
            combos.Add({ "PBR_Outline", skin_hdr });
            combos.Add({ "PBR_Outline", skin_shadow_hdr });
            combos.Add({ "PBR_Outline", skin_sss_shadow_hdr });
            combos.Add({ "PBR_Outline", skin_add_hdr });
            combos.Add({ "PBR_Outline", skin_shadow_add_hdr });
            combos.Add({ "HairAnisotropic", skin_hdr });
            combos.Add({ "HairAnisotropic", skin_shadow_hdr });
            combos.Add({ "HairAnisotropic", skin_add_hdr });
            combos.Add({ "HairAnisotropic", skin_shadow_add_hdr });
            combos.Add({ "ShadowMap", shadow });
            combos.Add({ "ShadowMap", shadow_skin });
            combos.Add({ "Skybox", { } });
            combos.Add({ "Particle", { } });
            combos.Add({ "PostProcessing/Tonemap", { } });
            combos.Add({ "PostProcessing/FXAA", { } });
            combos.Add({ "PostProcessing/SSAO", { } });
            combos.Add({ "PostProcessing/Bloom", { } });
            combos.Add({ "Blit", { } });

            Shader::Warmup(combos);
        }

        // ─────────────── Input ───────────────

        void RegisterInput()
        {
            InputManager::RegisterAxis("MoveH", KeyCode::A, KeyCode::D);
            InputManager::RegisterAxis("MoveV", KeyCode::S, KeyCode::W);
            InputManager::RegisterAction("Jump", { KeyCode::Space }, 0.15f);
            InputManager::RegisterAction("Attack", { KeyCode::J }, 0.2f);
            InputManager::RegisterAction("Heavy", { KeyCode::K }, 0.2f);
            InputManager::RegisterAction("LockOn", { KeyCode::Tab }, 0.1f);
            InputManager::RegisterAction("Dodge", { KeyCode::LeftShift }, 0.15f);
            InputManager::RegisterAction("Climb", { KeyCode::E }, 0.15f);
        }

        // ─────────────── Animator controller (code-authored asset) ───────────────

        Ref<AnimatorController> BuildAnimatorController()
        {
            auto c = RefMake<AnimatorController>();

            c->params.Add({ "Speed", AnimatorParamType::Float, 0, 0, false });
            c->params.Add({ "Attack", AnimatorParamType::Trigger, 0, 0, false });
            c->params.Add({ "AttackNext", AnimatorParamType::Trigger, 0, 0, false });
            c->params.Add({ "Heavy", AnimatorParamType::Trigger, 0, 0, false });
            c->params.Add({ "Jump", AnimatorParamType::Trigger, 0, 0, false });
            c->params.Add({ "Hit", AnimatorParamType::Trigger, 0, 0, false });
            c->params.Add({ "Dead", AnimatorParamType::Trigger, 0, 0, false });
            c->params.Add({ "Climb", AnimatorParamType::Trigger, 0, 0, false });
            c->params.Add({ "ClimbEnd", AnimatorParamType::Trigger, 0, 0, false });
            c->params.Add({ "Mantle", AnimatorParamType::Trigger, 0, 0, false });
            c->params.Add({ "ClimbSpeed", AnimatorParamType::Float, 0, 0, false });
            c->params.Add({ "Stairs", AnimatorParamType::Float, 0, 0, false });

            AnimatorLayer base;
            base.name = "Base";
            base.default_state = "Idle";

            auto add_state = [&](const char* name, int pose, float length, bool loop) {
                AnimatorState s;
                s.name = name;
                s.pose_id = pose;
                s.length = length;
                s.loop = loop;
                base.states.Add(s);
            };
            add_state("Idle", POSE_IDLE, 2.0f, true);
            add_state("Run", POSE_RUN, 0.7f, true);
            add_state("Jump", POSE_JUMP, 0.8f, false);
            add_state("Attack1", POSE_ATTACK1, 0.5f, false);
            add_state("Attack2", POSE_ATTACK2, 0.55f, false);
            add_state("Attack3", POSE_ATTACK3, 0.7f, false);
            add_state("Hit", POSE_HIT, 0.35f, false);
            add_state("Dead", POSE_DEAD, 1.0f, false);
            add_state("ClimbIdle", POSE_CLIMB_HANG, 1.5f, true);
            add_state("ClimbMove", POSE_CLIMB_CYCLE, 0.7f, true);
            add_state("Mantle", POSE_MANTLE, 0.8f, false);
            add_state("Stairs", POSE_STAIRS, 0.9f, true);

            // attack events = animation notifies (normalized time)
            for (int i = 0; i < base.states.Size(); ++i)
            {
                if (base.states[i].name.StartsWith("Attack"))
                {
                    base.states[i].events.Add({ 0.35f, "hit_start" });
                    base.states[i].events.Add({ 0.65f, "hit_end" });
                }
            }

            auto add_trans = [&](const char* from, const char* to, float duration,
                                 bool has_exit, float exit_time, bool interrupt,
                                 const Vector<AnimatorCondition>& conds) {
                AnimatorTransition t;
                t.from = from;
                t.to = to;
                t.duration = duration;
                t.has_exit_time = has_exit;
                t.exit_time = exit_time;
                t.interrupt_source = interrupt;
                t.conditions = conds;
                base.transitions.Add(t);
            };

            Vector<AnimatorCondition> speed_up = { { "Speed", CompareMode::Greater, 0.1f } };
            Vector<AnimatorCondition> speed_down = { { "Speed", CompareMode::Less, 0.1f } };
            Vector<AnimatorCondition> cond_attack = { { "Attack", CompareMode::Greater, 0.5f } };
            Vector<AnimatorCondition> cond_next = { { "AttackNext", CompareMode::Greater, 0.5f } };
            Vector<AnimatorCondition> cond_heavy = { { "Heavy", CompareMode::Greater, 0.5f } };
            Vector<AnimatorCondition> cond_jump = { { "Jump", CompareMode::Greater, 0.5f } };
            Vector<AnimatorCondition> cond_hit = { { "Hit", CompareMode::Greater, 0.5f } };
            Vector<AnimatorCondition> cond_dead = { { "Dead", CompareMode::Greater, 0.5f } };
            Vector<AnimatorCondition> cond_climb = { { "Climb", CompareMode::Greater, 0.5f } };
            Vector<AnimatorCondition> cond_climb_end = { { "ClimbEnd", CompareMode::Greater, 0.5f } };
            Vector<AnimatorCondition> cond_mantle = { { "Mantle", CompareMode::Greater, 0.5f } };
            Vector<AnimatorCondition> climb_speed_up = { { "ClimbSpeed", CompareMode::Greater, 0.1f } };
            Vector<AnimatorCondition> climb_speed_down = { { "ClimbSpeed", CompareMode::Less, 0.1f } };
            Vector<AnimatorCondition> stairs_on = { { "Stairs", CompareMode::Greater, 0.5f } };
            Vector<AnimatorCondition> stairs_to_idle = {
                { "Stairs", CompareMode::Less, 0.5f }, { "Speed", CompareMode::Less, 0.1f } };
            Vector<AnimatorCondition> stairs_to_run = {
                { "Stairs", CompareMode::Less, 0.5f }, { "Speed", CompareMode::Greater, 0.1f } };

            // stairs variants take priority over plain Idle/Run when active
            add_trans("Idle", "Stairs", 0.15f, false, 1.0f, false, stairs_on);
            add_trans("Run", "Stairs", 0.15f, false, 1.0f, false, stairs_on);
            add_trans("Stairs", "Idle", 0.15f, false, 1.0f, false, stairs_to_idle);
            add_trans("Stairs", "Run", 0.15f, false, 1.0f, false, stairs_to_run);
            add_trans("Stairs", "Jump", 0.1f, false, 1.0f, false, cond_jump);

            add_trans("Idle", "Run", 0.15f, false, 1.0f, false, speed_up);
            add_trans("Run", "Idle", 0.15f, false, 1.0f, false, speed_down);

            add_trans("Idle", "Jump", 0.1f, false, 1.0f, false, cond_jump);
            add_trans("Run", "Jump", 0.1f, false, 1.0f, false, cond_jump);
            add_trans("Jump", "Idle", 0.2f, true, 0.85f, false, { });

            add_trans("Idle", "Attack1", 0.08f, false, 1.0f, false, cond_attack);
            add_trans("Run", "Attack1", 0.08f, false, 1.0f, false, cond_attack);
            add_trans("Idle", "Attack3", 0.1f, false, 1.0f, false, cond_heavy);
            add_trans("Run", "Attack3", 0.1f, false, 1.0f, false, cond_heavy);

            // combo chain: buffered trigger consumed inside the exit-time window
            add_trans("Attack1", "Attack2", 0.08f, true, 0.5f, false, cond_next);
            add_trans("Attack2", "Attack3", 0.08f, true, 0.5f, false, cond_next);
            add_trans("Attack1", "Idle", 0.2f, true, 1.0f, false, { });
            add_trans("Attack2", "Idle", 0.2f, true, 1.0f, false, { });
            add_trans("Attack3", "Idle", 0.25f, true, 1.0f, false, { });

            add_trans("AnyState", "Hit", 0.06f, false, 1.0f, true, cond_hit);
            add_trans("Hit", "Idle", 0.2f, true, 1.0f, false, { });
            add_trans("AnyState", "Dead", 0.25f, false, 1.0f, true, cond_dead);

            // climbing (added after Hit/Dead so damage always wins the priority scan)
            add_trans("AnyState", "ClimbIdle", 0.1f, false, 1.0f, true, cond_climb);
            add_trans("ClimbIdle", "ClimbMove", 0.15f, false, 1.0f, false, climb_speed_up);
            add_trans("ClimbMove", "ClimbIdle", 0.15f, false, 1.0f, false, climb_speed_down);
            add_trans("ClimbIdle", "Idle", 0.2f, false, 1.0f, false, cond_climb_end);
            add_trans("ClimbMove", "Idle", 0.2f, false, 1.0f, false, cond_climb_end);
            add_trans("ClimbIdle", "Mantle", 0.1f, false, 1.0f, false, cond_mantle);
            add_trans("ClimbMove", "Mantle", 0.1f, false, 1.0f, false, cond_mantle);
            add_trans("Mantle", "Idle", 0.2f, true, 1.0f, false, { });

            c->layers.Add(base);
            return c;
        }

        // ─────────────── Scene setup ───────────────

        void InitCamera()
        {
            auto camera_go = GameObject::Create("MainCamera");
            auto camera = camera_go->AddComponent<Camera>();
            Camera::SetMainCamera(camera);
            camera->GetTransform()->SetPosition(Vector3(0, 3.0f, -6.0f));
            camera->GetTransform()->SetRotation(Quaternion::Euler(15, 0, 0));
            camera->SetNearClip(0.1f);
            camera->SetFarClip(200);
            camera->SetDepth(0);
            camera->SetCullingMask((1 << 0) | (1 << 3) | (1 << 4) | (1 << 5));
            camera->SetClearColor(Color(0.02f, 0.02f, 0.05f, 1));
            m_camera = camera.get();

            // HDR post chain: SSAO -> Bloom -> Tonemapping -> FXAA
            camera->SetPostProcessingFormat(TextureFormat::R16G16B16A16F);

            auto ssao = camera_go->AddComponent<SSAO>();
            ssao->SetRadius(0.5f);
            ssao->SetBias(0.025f);
            ssao->SetIntensity(1.2f);
            ssao->SetNearClip(camera->GetNearClip());
            ssao->SetFarClip(camera->GetFarClip());

            m_bloom = camera_go->AddComponent<Bloom>().get();
            m_bloom->SetIntensity(8.0f);
            m_bloom->SetThreshold(1.2f);   // only true HDR values bloom
            m_bloom->SetSoftKnee(0.5f);
            m_bloom->SetDiffusion(4.0f);

            m_tonemapping = camera_go->AddComponent<Tonemapping>().get();
            m_tonemapping->SetExposure(1.4f);
            m_tonemapping->SetSaturation(1.1f);
            m_tonemapping->SetContrast(1.05f);
            m_tonemapping->SetVignette(0.25f);
            m_tonemapping->SetGrain(0.03f);
            m_tonemapping->SetChromaticAberration(0.4f);

            camera_go->AddComponent<FXAA>();

            // camera rig (order matters: follow, then shake)
            m_camera_follow = camera_go->AddComponent<CameraFollow>().get();
            m_camera_follow->distance = 5.0f;
            m_camera_follow->height = 1.6f;
            m_camera_follow->pitch = 18.0f;
            m_camera_follow->collision_mask = PHYS_WORLD | PHYS_CLIMB;

            // new orbit camera model, on by default (F4 swaps with the old follow)
            m_tps_camera = camera_go->AddComponent<ThirdPersonCamera>().get();
            m_tps_camera->collision_mask = PHYS_WORLD | PHYS_CLIMB;
            m_camera_follow->Enable(false);

            m_camera_shake = camera_go->AddComponent<CameraShake>().get();
            m_lock_on = camera_go->AddComponent<LockOnCamera>().get();
        }

        void InitSkybox()
        {
            auto skybox = GameObject::Create("Skybox")->AddComponent<Skybox>();
            skybox->SetColor(Color(0.5f, 0.5f, 0.6f, 0.0f));
            skybox->SetTexture(Resources::LoadTexture("texture/env/dawn.tex"), 0.3f);
        }

        void InitLights()
        {
            int mask = (1 << 0) | (1 << 3) | (1 << 4) | (1 << 5);

            auto dir_light = GameObject::Create("DirLight")->AddComponent<Light>();
            dir_light->GetTransform()->SetRotation(Quaternion::Euler(45, 135, 0));
            dir_light->SetType(LightType::Directional);
            dir_light->SetColor(Color(1.0f, 0.95f, 0.85f, 1));
            dir_light->SetIntensity(2.5f);   // HDR intensity
            dir_light->EnableShadow(true);
            dir_light->SetShadowTextureSize(2048);
            dir_light->SetOrthographicSize(16);
            dir_light->SetNearClip(-15);
            dir_light->SetFarClip(15);
            dir_light->SetCullingMask(mask);

            auto p1 = GameObject::Create("PointLight1")->AddComponent<Light>();
            p1->GetTransform()->SetPosition(Vector3(-6, 3, -4));
            p1->SetType(LightType::Point);
            p1->SetColor(Color(0.4f, 0.5f, 1.2f, 1));
            p1->SetIntensity(3.0f);
            p1->SetRange(12);
            p1->SetCullingMask(mask);

            auto p2 = GameObject::Create("PointLight2")->AddComponent<Light>();
            p2->GetTransform()->SetPosition(Vector3(6, 3, 4));
            p2->SetType(LightType::Point);
            p2->SetColor(Color(1.2f, 0.5f, 0.4f, 1));
            p2->SetIntensity(3.0f);
            p2->SetRange(12);
            p2->SetCullingMask(mask);
        }

        Ref<Material> MakePBRMaterial(const Color& color, float metallic, float roughness, float emission = 0.0f)
        {
            auto mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
            mat->SetTexture(MaterialProperty::TEXTURE, Texture::GetSharedWhiteTexture());
            mat->SetTexture("u_normal_map", Texture::GetSharedNormalTexture());
            mat->SetTexture("u_emission_map", Texture::GetSharedWhiteTexture());
            mat->SetColor(MaterialProperty::COLOR, color);
            mat->SetVector("u_pbr_params", Vector4(metallic, roughness, 1.0f, emission));
            mat->SetVector("u_env_params", Vector4(0.4f, 1.0f, 0, 0));
            if (m_brdf_lut) mat->SetTexture("u_brdf_lut", m_brdf_lut);
            if (m_env_cubemap) mat->SetTexture("u_env_map", m_env_cubemap);
            return mat;
        }

        void AddStaticBox(const String& name, const Vector3& pos, const Vector3& size,
                          const Quaternion& rot, const Ref<Material>& mat, bool visible = true,
                          int layer = 0)
        {
            auto go = GameObject::Create(name);
            go->SetLayer(layer);
            if (visible)
            {
                auto mr = go->AddComponent<MeshRenderer>();
                mr->SetMesh(Resources::LoadMesh("Library/unity default resources.Cube.mesh"));
                mr->SetMaterial(mat);
                mr->EnableRecieveShadow(true);
                mr->EnableCastShadow(true);
            }
            go->GetTransform()->SetPosition(pos);
            go->GetTransform()->SetRotation(rot);

            auto rb = go->AddComponent<Rigidbody>();
            rb->SetMode(Rigidbody::Mode::Static);
            auto col = go->AddComponent<BoxCollider>(size);
            (void) col;
        }

        void InitArena()
        {
            // visible ground (scaled plane)
            auto ground_mat = MakePBRMaterial(Color(0.35f, 0.37f, 0.45f, 1), 0.0f, 0.7f);
            auto checker_tex = Resources::LoadTexture("texture/checkflag.png.tex");
            if (checker_tex)
                ground_mat->SetTexture(MaterialProperty::TEXTURE, checker_tex);
            ground_mat->SetVector(MaterialProperty::TEXTURE_SCALE_OFFSET, Vector4(8, 8, 0, 0));

            auto plane = GameObject::Create("Ground")->AddComponent<MeshRenderer>();
            plane->GetTransform()->SetScale(Vector3(3, 1, 3));
            plane->SetMesh(Resources::LoadMesh("Library/unity default resources.Plane.mesh"));
            plane->SetMaterial(ground_mat);
            plane->EnableRecieveShadow(true);

            // physics ground
            AddStaticBox("GroundPhysics", Vector3(0, -0.1f, 0), Vector3(40, 0.2f, 40),
                         Quaternion::Identity(), Ref<Material>(), false);

            auto wall_mat = MakePBRMaterial(Color(0.12f, 0.12f, 0.18f, 1), 0.1f, 0.5f);
            AddStaticBox("WallN", Vector3(0, 1.5f, 15), Vector3(30, 3, 0.4f), Quaternion::Identity(), wall_mat);
            AddStaticBox("WallS", Vector3(0, 1.5f, -15), Vector3(30, 3, 0.4f), Quaternion::Identity(), wall_mat);
            AddStaticBox("WallE", Vector3(15, 1.5f, 0), Vector3(0.4f, 3, 30), Quaternion::Identity(), wall_mat);
            AddStaticBox("WallW", Vector3(-15, 1.5f, 0), Vector3(0.4f, 3, 30), Quaternion::Identity(), wall_mat);

            // ramps: 30 deg walkable, 60 deg blocked by the slope limit
            auto ramp_mat = MakePBRMaterial(Color(0.3f, 0.4f, 0.5f, 1), 0.2f, 0.5f);
            AddStaticBox("Ramp30", Vector3(-8, 0.78f, 6), Vector3(3, 0.2f, 3.6f),
                         Quaternion::Euler(30, 0, 0), ramp_mat);
            AddStaticBox("Ramp60", Vector3(8, 1.05f, 6), Vector3(3, 0.2f, 2.6f),
                         Quaternion::Euler(60, 0, 0), ramp_mat);

            // steps: 0.15 / 0.3 walkable (step offset 0.35), 0.5 blocked
            auto step_mat = MakePBRMaterial(Color(0.4f, 0.45f, 0.55f, 1), 0.3f, 0.4f);
            AddStaticBox("Step1", Vector3(-2, 0.075f, 8), Vector3(1.5f, 0.15f, 1.5f), Quaternion::Identity(), step_mat);
            AddStaticBox("Step2", Vector3(0, 0.15f, 8), Vector3(1.5f, 0.3f, 1.5f), Quaternion::Identity(), step_mat);
            AddStaticBox("Step3", Vector3(2, 0.25f, 8), Vector3(1.5f, 0.5f, 1.5f), Quaternion::Identity(), step_mat);

            // staircase: 6 solid steps (rise 0.25 < step offset 0.35) up to a platform
            auto stair_mat = MakePBRMaterial(Color(0.35f, 0.5f, 0.55f, 1), 0.1f, 0.6f);
            const float stair_rise = 0.25f;
            const float stair_tread = 0.6f;
            for (int i = 0; i < 6; ++i)
            {
                float h = stair_rise * (i + 1);
                AddStaticBox(String::Format("Stair%d", i),
                             Vector3(-14.0f + stair_tread * 0.5f + i * stair_tread, h * 0.5f, -2),
                             Vector3(stair_tread, h, 3.0f), Quaternion::Identity(), stair_mat);
            }
            // platform: walk across the top (y=1.5), jump down off the far edge
            AddStaticBox("StairPlatform", Vector3(-8.9f, 0.75f, -2), Vector3(3.0f, 1.5f, 3.0f),
                         Quaternion::Identity(), stair_mat);

            // climb tower: 4 m box, south face covered by a climbable panel (layer 5)
            auto tower_mat = MakePBRMaterial(Color(0.16f, 0.16f, 0.22f, 1), 0.2f, 0.5f);
            AddStaticBox("ClimbTower", Vector3(6, 2, -9), Vector3(3, 4, 3), Quaternion::Identity(), tower_mat);
            auto climb_mat = MakePBRMaterial(Color(0.9f, 0.45f, 0.15f, 1), 0.0f, 0.6f, 1.5f);
            AddStaticBox("ClimbPanel", Vector3(6, 2, -10.65f), Vector3(3, 4, 0.3f),
                         Quaternion::Identity(), climb_mat, true, 5);

            // emissive pillars: HDR bloom sources (emission strength 4)
            auto pillar_mat = MakePBRMaterial(Color(0.15f, 0.15f, 0.2f, 1), 0.6f, 0.3f, 4.0f);
            pillar_mat->SetColor("u_color", Color(0.15f, 0.15f, 0.2f, 1));
            float pillar_pos[][2] = { { -10, -10 }, { 10, -10 }, { -10, 10 }, { 10, 10 } };
            for (int i = 0; i < 4; ++i)
            {
                auto go = GameObject::Create(String::Format("EmissivePillar%d", i));
                auto mr = go->AddComponent<MeshRenderer>();
                mr->SetMesh(Resources::LoadMesh("Library/unity default resources.Cube.mesh"));
                mr->SetMaterial(pillar_mat);
                mr->EnableCastShadow(true);
                go->GetTransform()->SetPosition(Vector3(pillar_pos[i][0], 1.5f, pillar_pos[i][1]));
                go->GetTransform()->SetScale(Vector3(0.5f, 3.0f, 0.5f));
            }
            for (int i = 0; i < 4; ++i)
            {
                // unscaled physics box matching the scaled pillar above
                AddStaticBox(String::Format("PillarPhys%d", i),
                             Vector3(pillar_pos[i][0], 1.5f, pillar_pos[i][1]),
                             Vector3(0.5f, 3.0f, 0.5f), Quaternion::Identity(), Ref<Material>(), false);
            }

            // kickable dynamic crates
            auto crate_mat = MakePBRMaterial(Color(0.6f, 0.5f, 0.35f, 1), 0.05f, 0.8f);
            for (int i = 0; i < 5; ++i)
            {
                auto go = GameObject::Create(String::Format("Crate%d", i));
                auto mr = go->AddComponent<MeshRenderer>();
                mr->SetMesh(Resources::LoadMesh("Library/unity default resources.Cube.mesh"));
                mr->SetMaterial(crate_mat);
                mr->EnableCastShadow(true);
                mr->EnableRecieveShadow(true);
                go->GetTransform()->SetPosition(Vector3(-4.0f + i * 2.0f, 1.0f + i * 0.8f, 2.0f));
                go->GetTransform()->SetScale(Vector3(0.6f, 0.6f, 0.6f));

                go->AddComponent<BoxCollider>(Vector3(0.6f, 0.6f, 0.6f));
                auto rb = go->AddComponent<Rigidbody>();
                rb->SetMode(Rigidbody::Mode::Dynamic);
                rb->SetMass(8.0f);
                rb->SetFriction(0.6f);
                rb->SetRestitution(0.1f);
            }
        }

        // ─────────────── Characters ───────────────

        void UpgradeCharacterMaterials(StellarActor& actor, bool is_player, const Color& tint)
        {
            auto renderers = actor.model->GetComponentsInChildren<MeshRenderer>();
            for (int i = 0; i < renderers.Size(); ++i)
            {
                auto old_mat = renderers[i]->GetMaterial();
                if (!old_mat) continue;

                String obj_name = renderers[i]->GetGameObject()->GetName();
                bool is_skin = (obj_name.Contains("skin") || obj_name.Contains("Skin") ||
                                obj_name.Contains("face") || obj_name.Contains("Face") ||
                                obj_name.Contains("body") || obj_name.Contains("Body"));
                bool is_hair = obj_name.Contains("hair");

                auto old_tex = old_mat->GetTexture(MaterialProperty::TEXTURE);
                auto old_normal = old_mat->GetTexture("u_normal_map");
                const Vector4* old_color = old_mat->GetVector(MaterialProperty::COLOR);
                const Vector4* old_scale = old_mat->GetVector(MaterialProperty::TEXTURE_SCALE_OFFSET);

                Color base_color = old_color
                    ? Color(old_color->x * tint.r, old_color->y * tint.g, old_color->z * tint.b, old_color->w)
                    : tint;

                auto apply_common = [&](const Ref<Material>& mat) {
                    mat->SetTexture(MaterialProperty::TEXTURE, old_tex ? old_tex : Ref<Texture>(Texture::GetSharedWhiteTexture()));
                    mat->SetTexture("u_normal_map", old_normal ? old_normal : Ref<Texture>(Texture::GetSharedNormalTexture()));
                    mat->SetColor(MaterialProperty::COLOR, base_color);
                    mat->SetVector(MaterialProperty::TEXTURE_SCALE_OFFSET, old_scale ? *old_scale : Vector4(1, 1, 0, 0));
                    mat->SetVector("u_env_params", Vector4(0.4f, 1.0f, 0, 0));
                    if (m_brdf_lut) mat->SetTexture("u_brdf_lut", m_brdf_lut);
                    if (m_env_cubemap) mat->SetTexture("u_env_map", m_env_cubemap);
                };

                if (is_hair)
                {
                    // Kajiya-Kay anisotropic hair
                    auto hair_mat = RefMake<Material>(Shader::Find("HairAnisotropic"));
                    apply_common(hair_mat);
                    hair_mat->SetVector("u_hair_params", Vector4(1.2f, 0.25f, 0.05f, -0.08f));
                    hair_mat->SetVector("u_hair_params2", Vector4(0.5f, 0.6f, 0, 0));
                    renderers[i]->SetMaterial(hair_mat);
                    renderers[i]->EnableShaderKeyword("HDR_ON");
                    renderers[i]->EnableRecieveShadow(true);

                    if (is_player)
                    {
                        auto off_mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
                        apply_common(off_mat);
                        off_mat->SetVector("u_pbr_params", Vector4(0.2f, 0.45f, 1.0f, 0.0f));
                        MaterialSwap swap;
                        swap.renderer = renderers[i];
                        swap.on = hair_mat;
                        swap.off = off_mat;
                        m_hair_swaps.Add(swap);
                    }
                }
                else
                {
                    Ref<Material> pbr_mat;
                    if (is_player && !is_skin)
                    {
                        // outlined body/costume
                        pbr_mat = RefMake<Material>(Shader::Find("PBR_Outline"));
                        pbr_mat->SetVector("u_outline_params", Vector4(0.012f, 0, 0, 0));
                        pbr_mat->SetColor("u_outline_color", Color(0.05f, 0.03f, 0.1f, 1));
                    }
                    else
                    {
                        pbr_mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
                    }
                    apply_common(pbr_mat);

                    if (is_skin)
                    {
                        pbr_mat->SetVector("u_pbr_params", Vector4(0.02f, 0.5f, 1.0f, 0.0f));
                        if (m_sss_lut)
                        {
                            pbr_mat->SetTexture("u_sss_lut", m_sss_lut);
                            pbr_mat->SetVector("u_sss_params", Vector4(0.7f, 0.8f, 0.5f, 0.0f));
                            renderers[i]->EnableShaderKeyword("SSS_ON");
                        }
                    }
                    else
                    {
                        bool is_metal = (obj_name.Contains("metal") || obj_name.Contains("Metal") ||
                                         obj_name.Contains("armor") || obj_name.Contains("Armor") ||
                                         obj_name.Contains("button") || obj_name.Contains("accessory"));
                        pbr_mat->SetVector("u_pbr_params", is_metal
                            ? Vector4(0.8f, 0.3f, 1.0f, 0.0f)
                            : Vector4(0.05f, 0.6f, 1.0f, 0.0f));
                    }

                    // rim light on characters
                    pbr_mat->SetVector("u_rim_params", Vector4(0.6f, 3.0f, 0, 0));
                    pbr_mat->SetColor("u_rim_color", Color(0.4f, 0.5f, 0.9f, 1));

                    renderers[i]->SetMaterial(pbr_mat);
                    renderers[i]->EnableShaderKeyword("HDR_ON");
                    renderers[i]->EnableRecieveShadow(true);

                    if (is_player && !is_skin)
                    {
                        auto off_mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
                        apply_common(off_mat);
                        off_mat->SetVector("u_pbr_params", pbr_mat->GetVector("u_pbr_params")
                            ? *pbr_mat->GetVector("u_pbr_params") : Vector4(0.05f, 0.6f, 1.0f, 0.0f));
                        off_mat->SetVector("u_rim_params", Vector4(0.6f, 3.0f, 0, 0));
                        off_mat->SetColor("u_rim_color", Color(0.4f, 0.5f, 0.9f, 1));
                        MaterialSwap swap;
                        swap.renderer = renderers[i];
                        swap.on = pbr_mat;
                        swap.off = off_mat;
                        m_outline_swaps.Add(swap);
                    }
                }
            }
        }

        Ref<Animator> AttachAnimator(StellarActor& actor, StellarPoseProvider& provider)
        {
            provider.m_actor = &actor;
            auto animator = actor.model->AddComponent<Animator>();
            animator->SetPoseProvider(&provider);
            animator->SetController(m_controller);
            animator->SetEventCallback([this, &actor](const String& event) {
                if (event == "hit_start") { actor.hit_active = true; actor.hit_done = false; }
                else if (event == "hit_end") { actor.hit_active = false; }
            });
            return animator;
        }

        void InitPlayer()
        {
            m_player.id = 0;
            m_player.hp = STELLAR_PLAYER_HP;
            m_player.model = Resources::LoadGameObject("Resources/res/model/unitychan/unitychan.go");
            if (!m_player.model)
            {
                Log("StellarDemo: failed to load player model");
                return;
            }

            m_player.model->SetLayer(3);
            auto anim = m_player.model->GetComponent<Animation>();
            if (anim) anim->Stop();
            m_player.FindBones();
            UpgradeCharacterMaterials(m_player, true, Color(1, 1, 1, 1));
            auto sm = m_player.model->GetComponent<SpringManager>();
            if (sm) sm->Init();

            m_player.model->GetTransform()->SetPosition(Vector3(0, 0, -6));

            auto controller = m_player.model->AddComponent<CharacterController>();
            controller->Setup(0.3f, 1.1f, 0.35f, 50.0f);
            controller->SetCollisionMask(PHYS_WORLD | PHYS_PLAYER | PHYS_ENEMY | PHYS_CLIMB);
            m_player.controller = controller;

            m_player.animator = this->AttachAnimator(m_player, m_player_pose);

            m_camera_follow->target = m_player.model->GetTransform();
            m_tps_camera->target = m_player.model->GetTransform();
        }

        void InitEnemies()
        {
            Color tints[STELLAR_ENEMY_COUNT] = {
                Color(1.2f, 0.7f, 0.7f, 1),
                Color(0.7f, 1.1f, 0.8f, 1),
                Color(1.1f, 0.95f, 0.6f, 1),
            };
            Vector3 spawns[STELLAR_ENEMY_COUNT] = {
                Vector3(5, 0, 4),
                Vector3(-6, 0, 3),
                Vector3(0, 0, 9),
            };

            Vector<WeakRef<Transform>> lock_targets;

            for (int i = 0; i < STELLAR_ENEMY_COUNT; ++i)
            {
                auto& e = m_enemies[i];
                e.actor.id = i + 1;
                e.actor.hp = STELLAR_ENEMY_HP;
                e.actor.model = Resources::LoadGameObject("Resources/res/model/unitychan/unitychan.go");
                if (!e.actor.model) continue;

                e.actor.model->SetLayer(4);
                auto anim = e.actor.model->GetComponent<Animation>();
                if (anim) anim->Stop();
                e.actor.FindBones();
                UpgradeCharacterMaterials(e.actor, false, tints[i]);
                auto sm = e.actor.model->GetComponent<SpringManager>();
                if (sm) sm->Init();

                e.actor.model->GetTransform()->SetPosition(spawns[i]);

                auto controller = e.actor.model->AddComponent<CharacterController>();
                controller->Setup(0.3f, 1.1f, 0.35f, 50.0f);
                controller->SetCollisionMask(PHYS_WORLD | PHYS_PLAYER | PHYS_ENEMY | PHYS_CLIMB);
                e.actor.controller = controller;

                e.actor.animator = this->AttachAnimator(e.actor, m_enemy_poses[i]);

                e.perception = e.actor.model->AddComponent<Perception>();
                e.perception->SetTarget(m_player.model->GetTransform());
                e.perception->sight_range = 11.0f;
                e.perception->sight_angle_deg = 140.0f;
                e.perception->los_mask = PHYS_WORLD | PHYS_CLIMB;

                e.waypoints[0] = spawns[i] + Vector3(-2, 0, -1);
                e.waypoints[1] = spawns[i] + Vector3(2, 0, 1);

                e.patrol_state = new PatrolState();
                e.chase_state = new ChaseState();
                e.attack_state = new AttackState();
                e.stagger_state = new StaggerState();
                e.dead_state = new DeadState();
                e.player_actor = &m_player;
                e.demo = this;
                e.fsm.Init(&e, e.patrol_state);

                lock_targets.Add(WeakRef<Transform>(e.actor.model->GetTransform()));
            }

            m_lock_on->SetTargets(lock_targets);
        }

        void InitCombat()
        {
            EventSystem::Subscribe<DamageEvent>([this](const DamageEvent& ev) {
                this->OnDamage(ev);
            });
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
            m_canvas = canvas.get();

            int w = Engine::Instance()->GetWidth();
            int h = Engine::Instance()->GetHeight();

            auto fps_label = RefMake<Label>();
            fps_label->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            fps_label->SetPivot(Vector2(0, 0));
            fps_label->SetOffset(Vector2i(10, 5));
            fps_label->SetColor(Color(1, 1, 0, 1));
            fps_label->SetFontSize(18);
            fps_label->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Top);
            canvas->AddView(fps_label);
            m_fps_label = fps_label.get();

            // HP bars: index 0 = player, 1..N = enemies
            int count = STELLAR_ENEMY_COUNT + 1;
            Color bar_colors[] = {
                Color(0.3f, 0.7f, 1.0f, 0.9f),
                Color(1.0f, 0.35f, 0.35f, 0.9f),
                Color(0.4f, 0.9f, 0.5f, 0.9f),
                Color(1.0f, 0.85f, 0.25f, 0.9f),
            };
            int gap = 10;
            int bar_w = (w - gap * (count + 1)) / count;
            int bar_h = 14;
            int bar_y = 34;
            for (int i = 0; i < count; ++i)
            {
                int bar_x = gap + i * (bar_w + gap);

                m_hp_bars[i].bg = RefMake<View>();
                m_hp_bars[i].bg->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
                m_hp_bars[i].bg->SetPivot(Vector2(0, 0));
                m_hp_bars[i].bg->SetOffset(Vector2i(bar_x, bar_y));
                m_hp_bars[i].bg->SetSize(Vector2i(bar_w, bar_h));
                m_hp_bars[i].bg->SetColor(Color(0.15f, 0.15f, 0.2f, 0.8f));
                canvas->AddView(m_hp_bars[i].bg);

                m_hp_bars[i].delay = RefMake<View>();
                m_hp_bars[i].delay->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
                m_hp_bars[i].delay->SetPivot(Vector2(0, 0));
                m_hp_bars[i].delay->SetOffset(Vector2i(bar_x, bar_y));
                m_hp_bars[i].delay->SetSize(Vector2i(bar_w, bar_h));
                m_hp_bars[i].delay->SetColor(Color(1.0f, 1.0f, 1.0f, 0.4f));
                canvas->AddView(m_hp_bars[i].delay);

                m_hp_bars[i].bar = RefMake<View>();
                m_hp_bars[i].bar->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
                m_hp_bars[i].bar->SetPivot(Vector2(0, 0));
                m_hp_bars[i].bar->SetOffset(Vector2i(bar_x, bar_y));
                m_hp_bars[i].bar->SetSize(Vector2i(bar_w, bar_h));
                m_hp_bars[i].bar->SetColor(bar_colors[i]);
                canvas->AddView(m_hp_bars[i].bar);

                m_hp_display[i] = (i == 0) ? STELLAR_PLAYER_HP : STELLAR_ENEMY_HP;
            }

            auto announce = RefMake<Label>();
            announce->SetAlignment(ViewAlignment::HCenter | ViewAlignment::VCenter);
            announce->SetPivot(Vector2(0.5f, 0.5f));
            announce->SetOffset(Vector2i(0, -40));
            announce->SetColor(Color(1, 1, 1, 1));
            announce->SetFontSize(44);
            announce->SetTextAlignment(ViewAlignment::HCenter | ViewAlignment::VCenter);
            announce->SetText("");
            canvas->AddView(announce);
            m_announce_label = announce.get();

            auto combo = RefMake<Label>();
            combo->SetAlignment(ViewAlignment::Right | ViewAlignment::VCenter);
            combo->SetPivot(Vector2(1, 0.5f));
            combo->SetOffset(Vector2i(-30, -20));
            combo->SetColor(Color(1, 0.9f, 0.3f, 1));
            combo->SetFontSize(30);
            combo->SetTextAlignment(ViewAlignment::Right | ViewAlignment::VCenter);
            combo->SetText("");
            canvas->AddView(combo);
            m_combo_label = combo.get();

            auto help = RefMake<Label>();
            help->SetAlignment(ViewAlignment::Left | ViewAlignment::Bottom);
            help->SetPivot(Vector2(0, 1));
            help->SetOffset(Vector2i(10, h - 10));
            help->SetColor(Color(0.8f, 0.85f, 1.0f, 0.85f));
            help->SetFontSize(15);
            help->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Bottom);
            help->SetText("WASD Move | Space Jump | J Attack x3 | K Heavy | Tab Lock-on | Shift Dodge | E Climb | RMB/Arrows Orbit | Wheel Zoom | F4 Camera A/B | F5 Free Fly | F1 HDR | F2 Outline | F3 Hair");
            canvas->AddView(help);
            m_help_label = help.get();

            // climb prompt (alpha toggled when a climbable wall is in reach)
            auto climb_hint = RefMake<Label>();
            climb_hint->SetAlignment(ViewAlignment::Left | ViewAlignment::Bottom);
            climb_hint->SetPivot(Vector2(0, 1));
            climb_hint->SetOffset(Vector2i(10, h - 36));
            climb_hint->SetColor(Color(1.0f, 0.7f, 0.3f, 0.0f));
            climb_hint->SetFontSize(20);
            climb_hint->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Bottom);
            climb_hint->SetText("E Climb | WASD on wall | Space Mantle (top) / Jump off");
            canvas->AddView(climb_hint);
            m_climb_hint = climb_hint.get();

            auto marker = RefMake<View>();
            marker->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            marker->SetPivot(Vector2(0.5f, 0.5f));
            marker->SetSize(Vector2i(14, 14));
            marker->SetColor(Color(1.0f, 0.4f, 0.2f, 0.0f));
            canvas->AddView(marker);
            m_lock_marker = marker.get();
        }

        void InitParticles()
        {
            m_particle_mat = RefMake<Material>(Shader::Find("Particle"));
            m_particle_mat->SetColor("u_color", Color(1, 1, 1, 1));
            m_particle_mat->SetTexture(MaterialProperty::TEXTURE, Texture::GetSharedWhiteTexture());
            for (int i = 0; i < PARTICLE_MAX; ++i)
                m_particles[i].active = false;

            Vector<Mesh::Vertex> verts(PARTICLE_MAX * 4);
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
            m_particle_mesh = RefMake<Mesh>(std::move(verts), std::move(indices), Vector<Mesh::Submesh>(), false, true);

            auto go = GameObject::Create("ParticleSystem");
            m_particle_renderer = go->AddComponent<MeshRenderer>();
            m_particle_renderer->SetMesh(m_particle_mesh);
            m_particle_renderer->SetMaterial(m_particle_mat);
        }

        // ─────────────── Combat ───────────────

        StellarActor* GetActor(int id)
        {
            if (id == 0) return &m_player;
            if (id >= 1 && id <= STELLAR_ENEMY_COUNT) return &m_enemies[id - 1].actor;
            return nullptr;
        }

        void DealDamage(StellarActor& attacker, StellarActor& victim, float damage, bool heavy)
        {
            if (!victim.alive) return;

            Vector3 point = victim.GetPosition() + Vector3(0, 1.2f, 0);

            // hit-stop: freeze both actors for a few frames
            int freeze = heavy ? 6 : 4;
            attacker.model->FreezeFrames(freeze);
            victim.model->FreezeFrames(freeze);

            // knockback
            Vector3 dir = victim.GetPosition() - attacker.GetPosition();
            dir.y = 0;
            if (dir.SqrMagnitude() > 0.001f)
                dir = dir.Normalized();
            victim.knockback_vel = victim.knockback_vel + dir * (heavy ? 7.0f : 4.0f);

            victim.animator->SetTrigger("Hit");

            if (m_camera_shake)
                m_camera_shake->AddTrauma(heavy ? 0.5f : 0.3f);
            m_bloom_flash = Mathf::Max(m_bloom_flash, heavy ? 0.5f : 0.3f);

            EmitParticles(point, heavy ? 18 : 10, Color(1.0f, 0.8f, 0.3f, 1), heavy ? 5.0f : 3.5f, 0.06f);

            DamageEvent ev;
            ev.attacker_id = attacker.id;
            ev.victim_id = victim.id;
            ev.damage = damage;
            ev.point = point;
            ev.heavy = heavy;
            EventSystem::Publish(ev);
        }

        void OnDamage(const DamageEvent& ev)
        {
            StellarActor* victim = GetActor(ev.victim_id);
            if (!victim) return;

            victim->hp -= ev.damage;

            SpawnDamageNumber(ev.point, ev.damage, ev.heavy);

            if (ev.attacker_id == 0)
            {
                m_combo_count++;
                m_combo_timer = 1.5f;
                if (m_combo_count > m_best_combo)
                {
                    m_best_combo = m_combo_count;
                    Json::Value save;
                    save["best_combo"] = m_best_combo;
                    SaveSystem::Save("stellar_demo", save);
                }
            }

            if (victim->hp <= 0 && victim->alive)
            {
                victim->alive = false;
                victim->animator->SetTrigger("Dead");

                if (ev.victim_id != 0)
                {
                    // KO slow motion
                    Time::SetTimeScale(0.3f);
                    Scheduler::Schedule(0.5f, []() { Time::SetTimeScale(1.0f); }, true);
                    ShowAnnouncement("K.O.", 1.5f);
                    EmitParticles(victim->GetPosition() + Vector3(0, 1, 0), 30, Color(1, 0.5f, 0.2f, 1), 6.0f, 0.08f);
                }
                else
                {
                    ShowAnnouncement("YOU DIED", 3.0f);
                    Scheduler::Schedule(3.0f, [this]() { this->RespawnPlayer(); }, true);
                }
            }
            else if (ev.victim_id != 0)
            {
                m_enemies[ev.victim_id - 1].stagger_flag = true;
            }
        }

        void RespawnPlayer()
        {
            m_player.hp = STELLAR_PLAYER_HP;
            m_player.alive = true;
            m_player.knockback_vel = Vector3(0, 0, 0);
            m_climb_state = CLIMB_NONE;
            m_can_climb = false;
            m_player.controller->SetGravity(m_world_gravity);
            // clear dangling traversal triggers so the fresh Idle doesn't re-enter climb
            m_player.animator->SetBool("Climb", false);
            m_player.animator->SetBool("ClimbEnd", false);
            m_player.animator->SetBool("Mantle", false);
            m_player.animator->SetFloat("ClimbSpeed", 0);
            m_player.animator->SetFloat("Stairs", 0);
            m_player.controller->Teleport(Vector3(0, 0, -6));
            m_player.animator->Play("Idle");
            ShowAnnouncement("RESTART", 1.5f);
        }

        void SpawnDamageNumber(const Vector3& world_pos, float damage, bool heavy)
        {
            for (int i = 0; i < DMG_MAX; ++i)
            {
                if (m_dmg_numbers[i].active) continue;

                auto label = m_dmg_pool.Acquire();
                label->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
                label->SetPivot(Vector2(0.5f, 0.5f));
                label->SetFontSize(heavy ? 26 : 20);
                label->SetTextAlignment(ViewAlignment::HCenter | ViewAlignment::VCenter);
                label->SetText(String::Format("%d", (int) damage));
                label->SetColor(heavy ? Color(1, 0.3f, 0.2f, 1) : Color(1, 0.9f, 0.4f, 1));
                if (m_canvas) m_canvas->AddView(label);

                m_dmg_numbers[i].label = label;
                m_dmg_numbers[i].world_pos = world_pos + Vector3(0, 0.3f, 0);
                m_dmg_numbers[i].life = 0.8f;
                m_dmg_numbers[i].active = true;
                return;
            }
        }

        // ─────────────── Climbing ───────────────

        static float StellarLerpAngle(float from, float to, float t)
        {
            float delta = fmodf(to - from + 540.0f, 360.0f) - 180.0f;
            return from + delta * Mathf::Clamp01(t);
        }

        // capsule-cast forward for a climbable surface (PHYS_CLIMB layer, near-vertical)
        bool DetectClimbWall(const Vector3& origin, const Vector3& dir, Vector3& normal)
        {
            RaycastHit hit;
            if (PhysicsWorld::Instance()->CapsuleCast(origin, origin + dir * 0.9f, 0.3f, 1.0f, PHYS_CLIMB, hit))
            {
                if (hit.normal.SqrMagnitude() > 0.5f && Mathf::Abs(hit.normal.y) < 0.3f)
                {
                    normal = hit.normal.Normalized();
                    return true;
                }
            }
            return false;
        }

        // while hanging: find a reachable ledge above the wall top.
        // cast from above the head, over the lip, down onto the surface behind it:
        // steep enough to clear the wall top edge, then an upward-facing hit within
        // (feet+0.3, feet+1.5) is mantle-able.
        bool DetectMantleLedge(Vector3& ledge_point)
        {
            Vector3 pos = m_player.GetPosition();
            Vector3 from = pos + Vector3(0, 2.2f, 0) + m_climb_normal * -0.05f;
            Vector3 to = from + m_climb_normal * -1.8f + Vector3(0, -3.0f, 0);
            RaycastHit hit;
            if (PhysicsWorld::Instance()->Raycast(from, to, PHYS_WORLD | PHYS_CLIMB, hit))
            {
                if (hit.normal.y > 0.92f && hit.point.y > pos.y + 0.3f && hit.point.y < pos.y + 1.5f)
                {
                    ledge_point = hit.point;
                    return true;
                }
            }
            return false;
        }

        void StartClimb(const Vector3& normal)
        {
            auto& p = m_player;
            m_climb_state = CLIMB_CLIMBING;
            m_climb_normal = normal;
            p.knockback_vel = Vector3(0, 0, 0);
            p.controller->SetGravity(Vector3(0, 0, 0));   // gravity off while on the wall
            p.FaceDirection(normal * -1.0f);
            p.animator->SetFloat("Speed", 0);
            p.animator->SetFloat("Stairs", 0);
            p.animator->SetFloat("ClimbSpeed", 0);
            p.animator->SetTrigger("Climb");
            ShowAnnouncement("CLIMB", 0.8f);
        }

        void ExitClimb(bool mantle_done)
        {
            auto& p = m_player;
            m_climb_state = CLIMB_NONE;
            m_can_climb = false;
            p.controller->SetGravity(m_world_gravity);
            p.animator->SetFloat("ClimbSpeed", 0);
            // mantle returns to Idle via its exit-time transition; no trigger needed
            if (!mantle_done)
                p.animator->SetTrigger("ClimbEnd");
        }

        void UpdateClimbing(float dt)
        {
            auto& p = m_player;

            if (m_climb_state == CLIMB_MANTLE)
            {
                Vector3 to_target = m_mantle_target - p.GetPosition();
                if (to_target.Magnitude() < 0.2f)
                {
                    if (m_mantle_phase == 0)
                    {
                        m_mantle_phase = 1;
                        m_mantle_target = m_mantle_t2;
                    }
                    else
                    {
                        this->ExitClimb(true);
                        return;
                    }
                }
                Vector3 dir = m_mantle_target - p.GetPosition();
                if (dir.SqrMagnitude() > 0.0001f)
                    p.controller->Move(dir.Normalized() * 2.5f);
                p.FaceDirection(m_climb_normal * -1.0f);
                return;
            }

            // CLIMB_CLIMBING
            p.FaceDirection(m_climb_normal * -1.0f);

            // refresh the wall normal (supports edging around corners)
            Vector3 n;
            Vector3 origin = p.GetPosition() + Vector3(0, 0.7f, 0);
            if (this->DetectClimbWall(origin, p.GetForward(), n))
                m_climb_normal = n;

            Vector2 move = InputManager::GetMoveAxis2D("MoveH", "MoveV");
            // right = up x forward, with forward = -normal
            Vector3 fwd = m_climb_normal * -1.0f;
            Vector3 right(fwd.z, 0, -fwd.x);
            // press-into-wall component is consumed by Bullet's slide projection,
            // keeping the capsule in touching contact with the panel
            Vector3 vel = right * (move.x * 1.4f) + Vector3(0, move.y * 1.6f, 0) + m_climb_normal * -1.0f;
            p.controller->Move(vel);
            p.animator->SetFloat("ClimbSpeed", (Mathf::Abs(move.x) + Mathf::Abs(move.y)) > 0.1f ? 1.0f : 0.0f);

            Vector3 ledge;
            bool can_mantle = this->DetectMantleLedge(ledge);

            if (InputManager::ConsumeBuffered("Jump"))
            {
                if (can_mantle)
                {
                    m_climb_state = CLIMB_MANTLE;
                    m_mantle_phase = 0;
                    m_mantle_target = ledge + Vector3(0, 0.2f, 0);
                    m_mantle_t2 = ledge + m_climb_normal * -0.75f + Vector3(0, 0.3f, 0);
                    p.animator->SetTrigger("Mantle");
                    ShowAnnouncement("MANTLE", 0.8f);
                }
                else
                {
                    this->ExitClimb(false);
                    p.knockback_vel = p.knockback_vel + m_climb_normal * 3.5f;  // push off the wall
                }
                return;
            }
            if (InputManager::ConsumeBuffered("Climb"))
            {
                this->ExitClimb(false);   // let go and drop
                return;
            }

            // camera assist: swing yaw behind the wall normal, shorten the spring arm
            if (m_tps_camera->IsEnable() && !m_tps_camera->free_fly)
            {
                float target_yaw = atan2f(m_climb_normal.x, m_climb_normal.z) * Mathf::Rad2Deg;
                m_tps_camera->yaw = StellarLerpAngle(m_tps_camera->yaw, target_yaw, 1.0f - expf(-6.0f * dt));
                m_tps_camera->distance = Mathf::Lerp(m_tps_camera->distance, 3.5f, 1.0f - expf(-4.0f * dt));
            }
        }

        // ─────────────── Update: player ───────────────

        void UpdatePlayer(float dt)
        {
            auto& p = m_player;
            if (!p.model)
                return;

            if (!p.alive)
            {
                // restore gravity if we died while hanging on a wall
                if (m_climb_state != CLIMB_NONE)
                    this->ExitClimb(false);
                if (p.controller) p.controller->Move(Vector3(0, 0, 0));
                return;
            }

            if (m_climb_state != CLIMB_NONE)
            {
                this->UpdateClimbing(dt);
                return;
            }

            // free-fly owns WASD/QE — park the player while inspecting the scene
            if (m_tps_camera->free_fly)
            {
                if (p.controller) p.controller->Move(Vector3(0, 0, 0));
                p.animator->SetFloat("Speed", 0);
                return;
            }

            // camera-relative movement
            Vector2 move = InputManager::GetMoveAxis2D("MoveH", "MoveV");
            Vector3 wish(0, 0, 0);
            if (move.x != 0 || move.y != 0)
            {
                Vector3 cam_fwd = m_camera->GetTransform()->GetForward();
                cam_fwd.y = 0;
                if (cam_fwd.SqrMagnitude() > 0.0001f) cam_fwd = cam_fwd.Normalized();
                Vector3 cam_right = m_camera->GetTransform()->GetRight();
                cam_right.y = 0;
                if (cam_right.SqrMagnitude() > 0.0001f) cam_right = cam_right.Normalized();
                wish = cam_fwd * move.y + cam_right * move.x;
                if (wish.SqrMagnitude() > 1.0f) wish = wish.Normalized();
            }

            bool attacking = p.IsInAttackState()
                || p.animator->GetCurrentStateName() == "Hit"
                || p.animator->IsInTransition();
            String state = p.animator->GetCurrentStateName();
            bool locked_state = attacking || state == "Dead";

            float speed = InputManager::GetAction("Dodge") ? STELLAR_RUN_SPEED : STELLAR_MOVE_SPEED;
            p.move_vel = locked_state ? Vector3(0, 0, 0) : wish * speed;
            p.animator->SetFloat("Speed", locked_state ? 0.0f : wish.Magnitude());

            // facing: move direction, or locked target
            if (!locked_state)
            {
                auto lock_target = m_lock_on->GetTarget();
                if (lock_target)
                {
                    p.FaceDirection(lock_target->GetPosition() - p.GetPosition());
                }
                else if (wish.SqrMagnitude() > 0.001f)
                {
                    p.FaceDirection(wish);
                }
            }

            // stairs: probe ground height under the feet and 0.5 m ahead — a flat
            // step up/down of > 0.08 m switches to the high-knee stairs cycle
            bool on_stairs = false;
            if (p.controller->IsGrounded() && wish.Magnitude() > 0.1f && !locked_state)
            {
                RaycastHit gh, ah;
                Vector3 feet = p.GetPosition() + Vector3(0, 0.3f, 0);
                Vector3 ahead = feet + p.GetForward() * 0.5f;
                if (PhysicsWorld::Instance()->Raycast(feet, feet + Vector3(0, -1.0f, 0), PHYS_WORLD | PHYS_CLIMB, gh) &&
                    PhysicsWorld::Instance()->Raycast(ahead, ahead + Vector3(0, -1.5f, 0), PHYS_WORLD | PHYS_CLIMB, ah) &&
                    ah.normal.y > 0.92f && Mathf::Abs(ah.point.y - gh.point.y) > 0.08f)
                {
                    on_stairs = true;
                }
            }
            p.animator->SetFloat("Stairs", on_stairs ? 1.0f : 0.0f);

            // climb: detect a climbable wall ahead, enter with E.
            // allow entry during short locomotion crossfades (IsInTransition),
            // otherwise the 0.15 s input buffer expires before the state settles
            bool climb_blocked = p.IsInAttackState() || state == "Hit" || state == "Dead";
            Vector3 climb_normal;
            Vector3 cast_origin = p.GetPosition() + Vector3(0, 0.7f, 0);
            m_can_climb = !climb_blocked
                && this->DetectClimbWall(cast_origin, p.GetForward(), climb_normal);
            if (m_can_climb && InputManager::ConsumeBuffered("Climb"))
            {
                this->StartClimb(climb_normal);
                return;
            }

            // jump (buffered)
            if (InputManager::ConsumeBuffered("Jump") && !locked_state && p.controller->IsGrounded())
            {
                p.animator->SetTrigger("Jump");
                p.controller->Jump(7.0f);
            }

            // attacks: start from neutral, chain during the combo window
            if (!locked_state)
            {
                if (InputManager::ConsumeBuffered("Attack"))
                    p.animator->SetTrigger("Attack");
                else if (InputManager::ConsumeBuffered("Heavy"))
                    p.animator->SetTrigger("Heavy");
            }
            else if (state.StartsWith("Attack"))
            {
                if (InputManager::ConsumeBuffered("Attack"))
                    p.animator->SetTrigger("AttackNext");
            }

            // dodge dash
            if (InputManager::ConsumeBuffered("Dodge") && !locked_state)
            {
                Vector3 dash_dir = wish.SqrMagnitude() > 0.001f ? wish : p.GetForward();
                p.knockback_vel = p.knockback_vel + dash_dir * 8.0f;
                EmitParticles(p.GetPosition() + Vector3(0, 0.2f, 0), 6, Color(0.7f, 0.8f, 1, 0.8f), 2.0f, 0.05f);
            }

            // knockback decay
            p.knockback_vel = p.knockback_vel * Mathf::Max(1.0f - 8.0f * dt, 0.0f);

            p.controller->Move(p.move_vel + p.knockback_vel);
        }

        // ─────────────── Update: enemies ───────────────

        void UpdateEnemies(float dt)
        {
            for (int i = 0; i < STELLAR_ENEMY_COUNT; ++i)
            {
                auto& e = m_enemies[i];
                if (!e.actor.model) continue;

                e.fsm.Update(dt);

                e.actor.knockback_vel = e.actor.knockback_vel * Mathf::Max(1.0f - 8.0f * dt, 0.0f);
                e.actor.controller->Move(e.actor.move_vel + e.actor.knockback_vel);
            }
        }

        // ─────────────── Update: combat ───────────────

        void UpdateCombat(float dt)
        {
            // player melee: sweep during the animator hit window
            auto& p = m_player;
            if (p.alive && p.hit_active && !p.hit_done)
            {
                Vector3 origin = p.GetPosition() + Vector3(0, 1.2f, 0);
                Vector3 fwd = p.GetForward();
                RaycastHit hit;
                if (PhysicsWorld::Instance()->SphereCast(origin, origin + fwd * 1.6f, 0.45f, PHYS_ENEMY, hit))
                {
                    if (hit.game_object)
                    {
                        for (int i = 0; i < STELLAR_ENEMY_COUNT; ++i)
                        {
                            if (m_enemies[i].actor.model == hit.game_object && m_enemies[i].actor.alive)
                            {
                                p.hit_done = true;
                                bool heavy = p.animator->GetCurrentStateName() == "Attack3";
                                DealDamage(p, m_enemies[i].actor, heavy ? 14.0f : 7.0f, heavy);
                                break;
                            }
                        }
                    }
                }
            }

            // combo timer
            if (m_combo_timer > 0)
            {
                m_combo_timer -= dt;
                if (m_combo_timer <= 0)
                    m_combo_count = 0;
            }
        }

        // ─────────────── Update: lock-on & camera ───────────────

        void UpdateLockOn()
        {
            if (InputManager::GetActionDown("LockOn"))
            {
                m_lock_on->CycleTarget();
                auto t = m_lock_on->GetTarget();
                if (t)
                    ShowAnnouncement("LOCK ON", 0.6f);
            }

            auto t = m_lock_on->GetTarget();
            m_camera_follow->lock_target = t ? WeakRef<Transform>(t) : WeakRef<Transform>();
            m_tps_camera->lock_target = t ? WeakRef<Transform>(t) : WeakRef<Transform>();

            if (m_lock_marker)
            {
                if (t && m_camera)
                {
                    Vector3 screen = m_camera->WorldToScreenPoint(t->GetPosition() + Vector3(0, 1.5f, 0));
                    if (screen.z > 0)
                    {
                        int h = Engine::Instance()->GetHeight();
                        m_lock_marker->SetColor(Color(1.0f, 0.4f, 0.2f, 0.9f));
                        m_lock_marker->SetOffset(Vector2i((int) screen.x, h - (int) screen.y));
                    }
                    else
                    {
                        m_lock_marker->SetColor(Color(1.0f, 0.4f, 0.2f, 0.0f));
                    }
                }
                else
                {
                    m_lock_marker->SetColor(Color(1.0f, 0.4f, 0.2f, 0.0f));
                }
            }
        }

        // ─────────────── Update: UI / effects / particles ───────────────

        void ShowAnnouncement(const String& text, float duration)
        {
            m_announce_timer = duration;
            if (m_announce_label)
            {
                m_announce_label->SetText(text);
                m_announce_label->SetColor(Color(1, 1, 1, 1));
            }
        }

        void UpdateUI(float dt)
        {
            if (m_fps_label)
                m_fps_label->SetText(String::Format("FPS %d  DC %d  CULL %d", Time::GetFPS(), Time::GetDrawCall(),
                    m_camera ? m_camera->GetCulledRendererCount() : 0));

            float hps[STELLAR_ENEMY_COUNT + 1];
            float hp_max[STELLAR_ENEMY_COUNT + 1];
            hps[0] = m_player.hp;
            hp_max[0] = STELLAR_PLAYER_HP;
            for (int i = 0; i < STELLAR_ENEMY_COUNT; ++i)
            {
                hps[i + 1] = m_enemies[i].actor.hp;
                hp_max[i + 1] = STELLAR_ENEMY_HP;
            }

            int w = Engine::Instance()->GetWidth();
            int count = STELLAR_ENEMY_COUNT + 1;
            int gap = 10;
            int bar_w = (w - gap * (count + 1)) / count;

            for (int i = 0; i < count; ++i)
            {
                float ratio = Mathf::Clamp01(hps[i] / hp_max[i]);
                // delayed white bar trails behind
                m_hp_display[i] = Mathf::Max(m_hp_display[i] - dt * 30.0f, hps[i]);
                float delay_ratio = Mathf::Clamp01(m_hp_display[i] / hp_max[i]);

                m_hp_bars[i].bar->SetSize(Vector2i((int) (bar_w * ratio), 14));
                m_hp_bars[i].delay->SetSize(Vector2i((int) (bar_w * delay_ratio), 14));
            }

            if (m_combo_label)
            {
                if (m_combo_count >= 2)
                    m_combo_label->SetText(String::Format("%d HITS!  (best %d)", m_combo_count, m_best_combo));
                else
                    m_combo_label->SetText("");
            }

            if (m_announce_timer > 0 && m_announce_label)
            {
                m_announce_timer -= dt;
                if (m_announce_timer < 0.4f)
                {
                    float a = Mathf::Clamp01(m_announce_timer / 0.4f);
                    m_announce_label->SetColor(Color(1, 1, 1, a));
                }
                if (m_announce_timer <= 0)
                    m_announce_label->SetText("");
            }

            if (m_climb_hint)
            {
                bool show = m_can_climb || m_climb_state != CLIMB_NONE;
                m_climb_hint->SetColor(Color(1.0f, 0.7f, 0.3f, show ? 0.9f : 0.0f));
            }
        }

        void UpdateEffects()
        {
            float dt = Time::GetDeltaTime();
            if (m_bloom && m_bloom_flash > 0)
            {
                m_bloom->SetIntensity(8.0f + m_bloom_flash * 15.0f);
                m_bloom_flash = Mathf::Max(m_bloom_flash - dt * 3.0f, 0.0f);
            }
        }

        void HandleDebugToggles()
        {
            if (Input::GetKeyDown(KeyCode::F1))
            {
                m_hdr_enabled = !m_hdr_enabled;
                m_camera->SetPostProcessingFormat(m_hdr_enabled
                    ? TextureFormat::R16G16B16A16F
                    : TextureFormat::R8G8B8A8);
                ShowAnnouncement(m_hdr_enabled ? "HDR PIPELINE ON" : "LDR PIPELINE (clipped)", 1.0f);
            }
            if (Input::GetKeyDown(KeyCode::F2))
            {
                m_outline_enabled = !m_outline_enabled;
                for (int i = 0; i < m_outline_swaps.Size(); ++i)
                {
                    m_outline_swaps[i].renderer->SetMaterial(m_outline_enabled
                        ? m_outline_swaps[i].on : m_outline_swaps[i].off);
                }
                ShowAnnouncement(m_outline_enabled ? "OUTLINE ON" : "OUTLINE OFF", 1.0f);
            }
            if (Input::GetKeyDown(KeyCode::F3))
            {
                m_hair_shader_enabled = !m_hair_shader_enabled;
                for (int i = 0; i < m_hair_swaps.Size(); ++i)
                {
                    m_hair_swaps[i].renderer->SetMaterial(m_hair_shader_enabled
                        ? m_hair_swaps[i].on : m_hair_swaps[i].off);
                }
                ShowAnnouncement(m_hair_shader_enabled ? "ANISOTROPIC HAIR ON" : "ANISOTROPIC HAIR OFF", 1.0f);
            }
            if (Input::GetKeyDown(KeyCode::F4))
            {
                bool use_new = !m_tps_camera->IsEnable();
                m_tps_camera->Enable(use_new);
                m_camera_follow->Enable(!use_new);
                if (!use_new)
                {
                    m_tps_camera->SetFreeFly(false);
                }
                ShowAnnouncement(use_new ? "CAMERA: ORBIT (new)" : "CAMERA: FOLLOW (old)", 1.0f);
            }
            if (Input::GetKeyDown(KeyCode::F5) && m_tps_camera->IsEnable())
            {
                m_tps_camera->SetFreeFly(!m_tps_camera->free_fly);
                ShowAnnouncement(m_tps_camera->free_fly ? "CAMERA: FREE FLY (WASD+QE, drag look)" : "CAMERA: ORBIT (new)", 1.5f);
            }
        }

        void EmitParticles(const Vector3& pos, int count, const Color& color, float speed, float size_base)
        {
            for (int c = 0; c < count; ++c)
            {
                int slot = -1;
                for (int i = 0; i < PARTICLE_MAX; ++i)
                {
                    if (!m_particles[i].active) { slot = i; break; }
                }
                if (slot < 0) break;

                Particle& p = m_particles[slot];
                p.active = true;
                p.pos = pos;
                float rx = ((rand() % 200 - 100) / 100.0f);
                float ry = ((rand() % 200 - 100) / 100.0f) * 0.5f + 0.5f;
                float rz = ((rand() % 200 - 100) / 100.0f);
                float len = sqrtf(rx * rx + ry * ry + rz * rz) + 0.001f;
                p.vel = Vector3(rx / len * speed, ry / len * speed, rz / len * speed);
                p.color = color;
                p.size = size_base * (0.5f + (rand() % 100) / 100.0f);
                p.life = 0.3f + (rand() % 100) / 100.0f * 0.2f;
                p.max_life = p.life;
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

            int active_count = 0;
            Vector<Mesh::Vertex> verts(PARTICLE_MAX * 4);
            Vector<unsigned int> indices(PARTICLE_MAX * 6);

            for (int i = 0; i < PARTICLE_MAX; ++i)
            {
                if (!m_particles[i].active) continue;
                Particle& p = m_particles[i];
                p.life -= dt;
                if (p.life <= 0) { p.active = false; continue; }
                p.vel.y += -25.0f * 0.3f * dt;
                p.pos = p.pos + p.vel * dt;
                p.vel = p.vel * 0.98f;

                float t = p.life / p.max_life;
                float alpha = t;
                float s = p.size * t;
                Vector3 r = cam_right * s;
                Vector3 u = cam_up * s;

                int vi = active_count * 4;
                int ii = active_count * 6;
                verts[vi + 0].vertex = Vector4(p.pos.x - r.x - u.x, p.pos.y - r.y - u.y, p.pos.z - r.z - u.z, 1);
                verts[vi + 1].vertex = Vector4(p.pos.x + r.x - u.x, p.pos.y + r.y - u.y, p.pos.z + r.z - u.z, 1);
                verts[vi + 2].vertex = Vector4(p.pos.x + r.x + u.x, p.pos.y + r.y + u.y, p.pos.z + r.z + u.z, 1);
                verts[vi + 3].vertex = Vector4(p.pos.x - r.x + u.x, p.pos.y - r.y + u.y, p.pos.z - r.z + u.z, 1);
                verts[vi + 0].uv = Vector2(0, 1);
                verts[vi + 1].uv = Vector2(1, 1);
                verts[vi + 2].uv = Vector2(1, 0);
                verts[vi + 3].uv = Vector2(0, 0);
                for (int v = 0; v < 4; ++v)
                {
                    verts[vi + v].normal = Vector3(p.color.r, p.color.g, p.color.b);
                    verts[vi + v].tangent = Vector4(alpha * p.color.a, 0, 0, 0);
                }
                indices[ii + 0] = vi + 0;
                indices[ii + 1] = vi + 1;
                indices[ii + 2] = vi + 2;
                indices[ii + 3] = vi + 0;
                indices[ii + 4] = vi + 2;
                indices[ii + 5] = vi + 3;
                active_count++;
            }

            if (active_count > 0 && m_particle_mesh)
            {
                verts.Resize(active_count * 4);
                indices.Resize(active_count * 6);
                m_particle_mesh->Update(std::move(verts), std::move(indices));
            }
            else if (m_particle_mesh)
            {
                Vector<Mesh::Vertex> empty_v(0);
                Vector<unsigned int> empty_i(0);
                m_particle_mesh->Update(std::move(empty_v), std::move(empty_i));
            }
        }

        void UpdateDamageNumbers(float dt)
        {
            if (!m_camera || !m_canvas) return;
            int h = Engine::Instance()->GetHeight();

            for (int i = 0; i < DMG_MAX; ++i)
            {
                auto& slot = m_dmg_numbers[i];
                if (!slot.active) continue;

                if (!slot.label)
                {
                    //  corrupted slot — heal instead of crashing in RemoveView
                    Log("UpdateDamageNumbers: slot %d active with null label, resetting", i);
                    slot.active = false;
                    continue;
                }

                slot.life -= dt;
                slot.world_pos = slot.world_pos + Vector3(0, 1.2f * dt, 0);

                if (slot.life <= 0)
                {
                    m_canvas->RemoveView(slot.label);
                    m_dmg_pool.Release(slot.label);
                    slot.label.reset();
                    slot.active = false;
                    continue;
                }

                Vector3 screen = m_camera->WorldToScreenPoint(slot.world_pos);
                float alpha = Mathf::Clamp01(slot.life / 0.3f);
                slot.label->SetOffset(Vector2i((int) screen.x, h - (int) screen.y));
                const Color& c = slot.label->GetColor();
                slot.label->SetColor(Color(c.r, c.g, c.b, alpha));
            }
        }

        // ─────────────── Main update ───────────────

        void Update()
        {
            float dt = Time::GetDeltaTime();

            HandleDebugToggles();
            UpdatePlayer(dt);
            UpdateEnemies(dt);
            UpdateCombat(dt);
            UpdateLockOn();
            UpdateUI(dt);
            UpdateEffects();
            UpdateParticles(dt);
            UpdateDamageNumbers(dt);
        }
    };

    // ─────────────── AI state implementations ───────────────

    inline AIState<StellarEnemy>* PatrolState::Update(StellarEnemy* e, float dt)
    {
        if (!e->actor.alive) return e->dead_state;
        if (e->stagger_flag) { e->stagger_flag = false; return e->stagger_state; }

        if (e->perception->CanSeeTarget() && e->perception->GetDistanceToTarget() < 12.0f)
            return e->chase_state;

        Vector3 wp = e->waypoints[e->wp_index];
        Vector3 to_wp = wp - e->actor.GetPosition();
        to_wp.y = 0;
        if (to_wp.Magnitude() < 0.6f)
        {
            e->wp_index = (e->wp_index + 1) % 2;
        }
        e->actor.animator->SetFloat("Speed", 0.4f);
        StellarMoveToward(*e, wp, 1.2f);
        return this;
    }

    inline AIState<StellarEnemy>* ChaseState::Update(StellarEnemy* e, float dt)
    {
        if (!e->actor.alive) return e->dead_state;
        if (e->stagger_flag) { e->stagger_flag = false; return e->stagger_state; }

        e->chase_timer += dt;
        float dist = e->perception->GetDistanceToTarget();

        if (dist < 1.7f)
            return e->attack_state;

        if (!e->perception->CanSeeTarget() && e->chase_timer > 5.0f)
        {
            e->chase_timer = 0;
            return e->patrol_state;
        }

        e->actor.animator->SetFloat("Speed", 1.0f);
        StellarMoveToward(*e, e->player_actor->GetPosition(), 2.6f);
        return this;
    }

    inline void AttackState::Enter(StellarEnemy* e)
    {
        e->attack_timer = 0;
        e->attack_landed = false;
        e->actor.move_vel = Vector3(0, 0, 0);
        e->actor.animator->SetFloat("Speed", 0.0f);
        e->actor.animator->SetTrigger("Attack");
    }

    inline AIState<StellarEnemy>* AttackState::Update(StellarEnemy* e, float dt)
    {
        if (!e->actor.alive) return e->dead_state;
        if (e->stagger_flag) { e->stagger_flag = false; return e->stagger_state; }

        e->attack_timer += dt;

        // face the player during the swing
        e->actor.FaceDirection(e->player_actor->GetPosition() - e->actor.GetPosition());

        // strike connects mid-animation
        if (!e->attack_landed && e->attack_timer >= 0.3f)
        {
            e->attack_landed = true;
            float dist = e->perception->GetDistanceToTarget();
            if (dist < 2.2f && e->player_actor->alive && e->demo)
            {
                e->demo->DealDamage(e->actor, *e->player_actor, 8.0f, false);
            }
        }

        if (e->attack_timer > 0.9f)
            return e->chase_state;
        return this;
    }

    inline void StaggerState::Enter(StellarEnemy* e)
    {
        e->stagger_timer = 0;
        e->actor.move_vel = Vector3(0, 0, 0);
        e->actor.animator->SetFloat("Speed", 0.0f);
    }

    inline AIState<StellarEnemy>* StaggerState::Update(StellarEnemy* e, float dt)
    {
        if (!e->actor.alive) return e->dead_state;
        e->stagger_timer += dt;
        if (e->stagger_timer > 0.4f)
            return e->chase_state;
        return this;
    }

    inline void DeadState::Enter(StellarEnemy* e)
    {
        e->actor.move_vel = Vector3(0, 0, 0);
        e->actor.animator->SetFloat("Speed", 0.0f);
    }

    inline AIState<StellarEnemy>* DeadState::Update(StellarEnemy* e, float dt)
    {
        return this;
    }
}
