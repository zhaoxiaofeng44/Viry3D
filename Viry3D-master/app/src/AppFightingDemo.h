/*
* Viry3D Fighting Game Demo
* 2.5D fighting game with procedural bone animation, hitbox collision,
* hit-freeze/screen-shake impact effects, and round-based game flow.
*/

#pragma once

#include "AppInclude.h"
#include "graphics/SkinnedMeshRenderer.h"
#include "graphics/Texture.h"
#include "graphics/Material.h"
#include "graphics/Mesh.h"
#include "postprocessing/SSAO.h"
#include "postprocessing/MotionBlur.h"
#include <cmath>
#include <cstdlib>

namespace Viry3D
{
    // ─────────────── Forward declarations & constants ───────────────

    static const float ARENA_LEFT = -4.0f;
    static const float ARENA_RIGHT = 4.0f;
    static const float FIGHTER_HP = 100.0f;
    static const int ROUNDS_TO_WIN = 2;
    static const float ROUND_TIME = 99.0f;
    static const float GRAVITY = -25.0f;
    static const float JUMP_VELOCITY = 10.0f;

    // ─────────────── Bone pose system ───────────────

    enum BoneId
    {
        BONE_HIPS = 0,
        BONE_SPINE,
        BONE_SPINE1,
        BONE_SPINE2,
        BONE_NECK,
        BONE_HEAD,
        BONE_L_SHOULDER,
        BONE_L_ARM,
        BONE_L_FOREARM,
        BONE_L_HAND,
        BONE_R_SHOULDER,
        BONE_R_ARM,
        BONE_R_FOREARM,
        BONE_R_HAND,
        BONE_L_UPLEG,
        BONE_L_LEG,
        BONE_L_FOOT,
        BONE_R_UPLEG,
        BONE_R_LEG,
        BONE_R_FOOT,
        BONE_COUNT
    };

    static const char* BONE_NAMES[BONE_COUNT] = {
        "Character1_Hips",
        "Character1_Spine",
        "Character1_Spine1",
        "Character1_Spine2",
        "Character1_Neck",
        "Character1_Head",
        "Character1_LeftShoulder",
        "Character1_LeftArm",
        "Character1_LeftForeArm",
        "Character1_LeftHand",
        "Character1_RightShoulder",
        "Character1_RightArm",
        "Character1_RightForeArm",
        "Character1_RightHand",
        "Character1_LeftUpLeg",
        "Character1_LeftLeg",
        "Character1_LeftFoot",
        "Character1_RightUpLeg",
        "Character1_RightLeg",
        "Character1_RightFoot",
    };

    struct FighterPose
    {
        Quaternion bones[BONE_COUNT];
        Vector3 hips_offset;

        FighterPose()
        {
            for (int i = 0; i < BONE_COUNT; ++i)
                bones[i] = Quaternion::Identity();
        }
    };

    static FighterPose MakePose_Idle()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.05f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(5, 0, 0);
        p.bones[BONE_SPINE1] = Quaternion::Euler(3, 0, 0);
        p.bones[BONE_SPINE2] = Quaternion::Euler(-5, 0, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(5, 0, 5);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-10, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(5, 0, -5);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-10, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(0, 0, 50);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 60, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(0, 0, -50);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -60, 0);
        return p;
    }

    static FighterPose MakePose_WalkForward()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.08f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(8, 0, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(-25, 0, 5);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-5, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(25, 0, -5);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-25, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(20, 0, 45);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 50, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(-20, 0, -45);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -50, 0);
        return p;
    }

    static FighterPose MakePose_WalkBackward()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.06f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(-3, 0, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(20, 0, 5);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-20, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(-15, 0, -5);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-5, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(-10, 0, 55);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 70, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(10, 0, -55);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -70, 0);
        return p;
    }

    static FighterPose MakePose_Crouch()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.35f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(15, 0, 0);
        p.bones[BONE_SPINE1] = Quaternion::Euler(10, 0, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(40, 0, 15);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-80, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(40, 0, -15);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-80, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(0, 0, 60);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 80, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(0, 0, -60);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -80, 0);
        return p;
    }

    static FighterPose MakePose_LightPunchWindup()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.05f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(5, -15, 0);
        p.bones[BONE_SPINE2] = Quaternion::Euler(0, -10, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(0, 30, -70);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -90, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(0, 0, 50);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 60, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(5, 0, 5);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-10, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(5, 0, -5);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-10, 0, 0);
        return p;
    }

    static FighterPose MakePose_LightPunchStrike()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.05f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(5, 20, 0);
        p.bones[BONE_SPINE2] = Quaternion::Euler(0, 15, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(0, 0, -85);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -5, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(0, 0, 50);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 60, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(5, 0, 5);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-10, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(10, 0, -5);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-8, 0, 0);
        return p;
    }

    static FighterPose MakePose_HeavyPunchWindup()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.08f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(10, -30, 0);
        p.bones[BONE_SPINE2] = Quaternion::Euler(0, -20, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(30, 40, -80);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -110, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(0, 0, 55);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 70, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(10, 0, 8);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-15, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(5, 0, -8);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-10, 0, 0);
        return p;
    }

    static FighterPose MakePose_HeavyPunchStrike()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.05f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(5, 35, 0);
        p.bones[BONE_SPINE2] = Quaternion::Euler(0, 25, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(-10, 0, -90);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(0, 0, 45);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 55, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(5, 0, 5);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-10, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(15, 0, -5);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-5, 0, 0);
        return p;
    }

    static FighterPose MakePose_LightKickWindup()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.03f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(-5, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(-50, 0, -10);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-60, 0, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(10, 0, 5);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-15, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(0, 0, 55);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 65, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(0, 0, -55);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -65, 0);
        return p;
    }

    static FighterPose MakePose_LightKickStrike()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.03f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(-8, 10, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(-80, 0, -5);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-5, 0, 0);
        p.bones[BONE_R_FOOT] = Quaternion::Euler(-10, 0, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(15, 0, 5);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-20, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(0, 0, 55);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 65, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(0, 0, -55);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -65, 0);
        return p;
    }

    static FighterPose MakePose_HeavyKickWindup()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, 0.0f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(-10, -10, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(-30, 30, -10);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-90, 0, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(15, 0, 5);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-20, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(-20, 0, 60);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 70, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(20, 0, -60);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -70, 0);
        return p;
    }

    static FighterPose MakePose_HeavyKickStrike()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, 0.05f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(-10, 20, 5);
        p.bones[BONE_HIPS] = Quaternion::Euler(0, 15, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(-90, 20, 0);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-5, 0, 0);
        p.bones[BONE_R_FOOT] = Quaternion::Euler(-15, 0, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(20, 0, 5);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-25, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(-30, 0, 65);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 75, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(30, 0, -65);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -75, 0);
        return p;
    }

    static FighterPose MakePose_Block()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.1f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(10, -5, 0);
        p.bones[BONE_SPINE1] = Quaternion::Euler(5, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(0, 30, 70);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 100, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(0, -30, -70);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -100, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(15, 0, 8);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-25, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(15, 0, -8);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-25, 0, 0);
        return p;
    }

    static FighterPose MakePose_HitLight()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.08f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(-15, 0, 0);
        p.bones[BONE_SPINE1] = Quaternion::Euler(-10, 0, 0);
        p.bones[BONE_NECK] = Quaternion::Euler(-10, 0, 0);
        p.bones[BONE_HEAD] = Quaternion::Euler(-15, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(10, 0, 40);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 40, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(10, 0, -40);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -40, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(8, 0, 5);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-15, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(8, 0, -5);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-15, 0, 0);
        return p;
    }

    static FighterPose MakePose_HitHeavy()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.15f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(-25, 0, 5);
        p.bones[BONE_SPINE1] = Quaternion::Euler(-15, 0, 0);
        p.bones[BONE_SPINE2] = Quaternion::Euler(-10, 0, 0);
        p.bones[BONE_NECK] = Quaternion::Euler(-15, 0, 0);
        p.bones[BONE_HEAD] = Quaternion::Euler(-20, 5, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(20, 0, 30);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 30, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(20, 0, -30);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -30, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(15, 0, 5);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-25, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(15, 0, -5);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-25, 0, 0);
        return p;
    }

    static FighterPose MakePose_Knockdown()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, -0.6f, 0);
        p.bones[BONE_HIPS] = Quaternion::Euler(-70, 0, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(-10, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(0, 0, 20);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 20, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(0, 0, -20);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -20, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(60, 0, 5);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-10, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(70, 0, -5);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-20, 0, 0);
        return p;
    }

    static FighterPose MakePose_Victory()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, 0.0f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(-5, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(0, 0, 120);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 30, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(0, 0, -120);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -30, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(0, 0, 5);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(0, 0, -5);
        return p;
    }

    static FighterPose MakePose_Jump()
    {
        FighterPose p;
        p.hips_offset = Vector3(0, 0.0f, 0);
        p.bones[BONE_SPINE] = Quaternion::Euler(-5, 0, 0);
        p.bones[BONE_L_UPLEG] = Quaternion::Euler(-20, 0, 10);
        p.bones[BONE_L_LEG] = Quaternion::Euler(-30, 0, 0);
        p.bones[BONE_R_UPLEG] = Quaternion::Euler(15, 0, -10);
        p.bones[BONE_R_LEG] = Quaternion::Euler(-15, 0, 0);
        p.bones[BONE_L_ARM] = Quaternion::Euler(0, 0, 60);
        p.bones[BONE_L_FOREARM] = Quaternion::Euler(0, 50, 0);
        p.bones[BONE_R_ARM] = Quaternion::Euler(0, 0, -60);
        p.bones[BONE_R_FOREARM] = Quaternion::Euler(0, -50, 0);
        return p;
    }

    // ─────────────── Pose interpolation ───────────────

    static FighterPose LerpPose(const FighterPose& a, const FighterPose& b, float t)
    {
        FighterPose result;
        t = t < 0 ? 0 : (t > 1 ? 1 : t);
        result.hips_offset = Vector3::Lerp(a.hips_offset, b.hips_offset, t);
        for (int i = 0; i < BONE_COUNT; ++i)
            result.bones[i] = Quaternion::SLerp(a.bones[i], b.bones[i], t);
        return result;
    }

    // ─────────────── Fighter state machine ───────────────

    enum class FighterState
    {
        Idle, WalkForward, WalkBackward, Crouch, Jump,
        LightPunch, HeavyPunch, LightKick, HeavyKick,
        Block,
        HitStun, BlockStun, Knockdown, GetUp,
        KO, Victory
    };

    struct MoveData
    {
        int startup;
        int active;
        int recovery;
        int damage;
        int hitstun;
        int blockstun;
        float pushback;
        float hitbox_radius;
        int hit_freeze_frames;
    };

    static MoveData GetMoveData(FighterState state)
    {
        MoveData m = {};
        switch (state)
        {
            case FighterState::LightPunch:
                m = { 4, 3, 8, 5, 12, 8, 0.3f, 0.15f, 3 }; break;
            case FighterState::HeavyPunch:
                m = { 10, 4, 16, 12, 20, 14, 0.5f, 0.18f, 5 }; break;
            case FighterState::LightKick:
                m = { 5, 3, 10, 6, 14, 10, 0.35f, 0.18f, 3 }; break;
            case FighterState::HeavyKick:
                m = { 12, 5, 20, 15, 24, 16, 0.6f, 0.2f, 6 }; break;
            default: break;
        }
        return m;
    }

    // ─────────────── Fighter struct ───────────────

    struct Fighter
    {
        Ref<GameObject> model;
        Ref<Transform> bone_transforms[BONE_COUNT];
        Quaternion base_bone_rotations[BONE_COUNT];
        Vector3 base_hips_position;

        float pos_x = 0;
        float pos_y = 0;
        float vel_x = 0;
        float vel_y = 0;
        bool facing_right = true;
        float hp = FIGHTER_HP;
        int wins = 0;

        FighterState state = FighterState::Idle;
        int state_frame = 0;
        int freeze_frames = 0;
        bool hit_applied = false;

        FighterPose current_pose;
        FighterPose target_pose;
        float pose_blend = 1.0f;
        float pose_blend_speed = 10.0f;

        int combo_count = 0;
        float combo_timer = 0;
        bool block_held = false;

        bool FindBones()
        {
            if (!model) return false;
            auto root = model->GetTransform();

            for (int i = 0; i < BONE_COUNT; ++i)
            {
                bone_transforms[i] = FindBoneRecursive(root, BONE_NAMES[i]);
                if (!bone_transforms[i])
                {
                    Log("Warning: bone not found: %s", BONE_NAMES[i]);
                    return false;
                }
                base_bone_rotations[i] = bone_transforms[i]->GetLocalRotation();
            }
            base_hips_position = bone_transforms[BONE_HIPS]->GetLocalPosition();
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

        void ApplyPose(const FighterPose& pose)
        {
            for (int i = 0; i < BONE_COUNT; ++i)
            {
                if (bone_transforms[i])
                {
                    bone_transforms[i]->SetLocalRotation(base_bone_rotations[i] * pose.bones[i]);
                }
            }
            if (bone_transforms[BONE_HIPS])
            {
                bone_transforms[BONE_HIPS]->SetLocalPosition(base_hips_position + pose.hips_offset);
            }
        }

        void SetTargetPose(const FighterPose& pose, float speed = 10.0f)
        {
            target_pose = pose;
            pose_blend = 0;
            pose_blend_speed = speed;
        }

        void UpdatePose(float dt)
        {
            if (pose_blend < 1.0f)
            {
                pose_blend += dt * pose_blend_speed;
                if (pose_blend > 1.0f) pose_blend = 1.0f;
                current_pose = LerpPose(current_pose, target_pose, pose_blend);
            }
            else
            {
                current_pose = target_pose;
            }
            ApplyPose(current_pose);
        }

        void UpdatePosition()
        {
            if (model)
            {
                model->GetTransform()->SetPosition(Vector3(pos_x, pos_y, 0));
                float y_rot = facing_right ? -90.0f : 90.0f;
                model->GetTransform()->SetRotation(Quaternion::Euler(0, y_rot, 0));
            }
        }

        Vector3 GetBoneWorldPos(BoneId id)
        {
            if (bone_transforms[id])
                return bone_transforms[id]->GetPosition();
            return Vector3(pos_x, 1.0f, 0);
        }

        bool IsAttacking() const
        {
            return state == FighterState::LightPunch || state == FighterState::HeavyPunch ||
                   state == FighterState::LightKick || state == FighterState::HeavyKick;
        }

        bool IsInActiveFrames() const
        {
            if (!IsAttacking()) return false;
            MoveData md = GetMoveData(state);
            return state_frame >= md.startup && state_frame < md.startup + md.active;
        }

        bool IsInRecovery() const
        {
            if (!IsAttacking()) return false;
            MoveData md = GetMoveData(state);
            return state_frame >= md.startup + md.active;
        }

        BoneId GetAttackBone() const
        {
            if (state == FighterState::LightPunch || state == FighterState::HeavyPunch)
                return BONE_R_HAND;
            return BONE_R_FOOT;
        }

        bool CanAct() const
        {
            return state == FighterState::Idle ||
                   state == FighterState::WalkForward ||
                   state == FighterState::WalkBackward ||
                   state == FighterState::Crouch;
        }

        bool IsGrounded() const { return pos_y <= 0.001f; }
    };

    // ─────────────── Game flow ───────────────

    enum class GamePhase
    {
        Title,
        RoundIntro,
        FightAnnounce,
        Fighting,
        KO,
        RoundEnd,
        Victory
    };

    // ─────────────── Main demo class ───────────────

    class AppFightingDemo : public AppImplement
    {
    public:
        Camera* m_camera = nullptr;
        Fighter m_p1, m_p2;
        Label* m_fps_label = nullptr;
        Label* m_timer_label = nullptr;
        Label* m_announce_label = nullptr;
        Label* m_combo_label = nullptr;
        Label* m_p1_name_label = nullptr;
        Label* m_p2_name_label = nullptr;

        Ref<View> m_p1_hp_bg;
        Ref<View> m_p1_hp_bar;
        Ref<View> m_p1_hp_delay;
        Ref<View> m_p2_hp_bg;
        Ref<View> m_p2_hp_bar;
        Ref<View> m_p2_hp_delay;
        Ref<View> m_p1_round_dot1;
        Ref<View> m_p1_round_dot2;
        Ref<View> m_p2_round_dot1;
        Ref<View> m_p2_round_dot2;

        Bloom* m_bloom = nullptr;
        float m_base_bloom_intensity = 10.0f;
        float m_bloom_flash = 0;

        GamePhase m_phase = GamePhase::Title;
        float m_phase_timer = 0;
        int m_current_round = 0;
        float m_round_timer = ROUND_TIME;

        Vector3 m_camera_shake;
        float m_shake_intensity = 0;
        float m_time_scale = 1.0f;
        float m_slow_mo_timer = 0;

        float m_p1_hp_display = FIGHTER_HP;
        float m_p2_hp_display = FIGHTER_HP;

        float m_announce_alpha = 0;
        float m_announce_timer = 0;
        String m_announce_text;

        SSAO* m_ssao = nullptr;
        bool m_ssao_enabled = true;
        MotionBlur* m_motion_blur = nullptr;
        Vector3 m_prev_camera_pos;
        Ref<Texture> m_brdf_lut;
        Ref<Texture> m_sss_lut;
        Ref<Texture> m_env_cubemap;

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

        struct FighterAI
        {
            bool enabled = false;
            float decision_timer = 0;
            float decision_interval = 0.5f;
            float attack_range = 1.8f;
            float aggression = 0.6f;
            float block_chance = 0.15f;

            bool out_up = false;
            bool out_down = false;
            bool out_left = false;
            bool out_right = false;
            bool out_light_p = false;
            bool out_heavy_p = false;
            bool out_light_k = false;
            bool out_heavy_k = false;
            bool out_block = false;
        };

        FighterAI m_p1_ai;
        FighterAI m_p2_ai;

        AppFightingDemo()
        {
            this->GenerateBRDFLut();
            this->GenerateSSSLut();
            this->GenerateEnvCubemap();
            this->InitCamera();
            this->InitSkybox();
            this->InitLights();
            this->InitArena();
            this->InitFighters();
            this->InitPostProcessing();
            this->InitParticles();
            this->InitUI();

            m_p1_ai.enabled = true;
            m_p1_ai.aggression = 0.55f;
            m_p1_ai.block_chance = 0.18f;
            m_p2_ai.enabled = true;
            m_p2_ai.aggression = 0.6f;
            m_p2_ai.block_chance = 0.15f;

            StartNewMatch();
            Log("Fighting Demo initialized (AI mode)");
        }

        // ─────────────── LUT generation ───────────────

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
                    scale /= N;
                    bias /= N;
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
                pixels, size, size,
                TextureFormat::R8G8B8A8,
                FilterMode::Linear,
                SamplerAddressMode::ClampToEdge,
                false);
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
                pixels, size, size,
                TextureFormat::R8G8B8A8,
                FilterMode::Linear,
                SamplerAddressMode::ClampToEdge,
                false);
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
                        float ground_mask = dy < -0.05f ? 1.0f : 0.0f;
                        if (ground_mask > 0)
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
                TextureFormat::R8G8B8A8,
                FilterMode::Linear,
                SamplerAddressMode::ClampToEdge,
                false);
            m_env_cubemap->UpdateCubemap(pixels, 0, face_offsets);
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

        // ─────────────── Init methods ───────────────

        void InitCamera()
        {
            auto camera = GameObject::Create("MainCamera")->AddComponent<Camera>();
            Camera::SetMainCamera(camera);
            camera->GetTransform()->SetPosition(Vector3(0, 2.0f, -6.0f));
            camera->GetTransform()->SetRotation(Quaternion::Euler(10, 0, 0));
            camera->SetNearClip(0.1f);
            camera->SetFarClip(100);
            camera->SetDepth(0);
            camera->SetCullingMask(1 << 0);
            camera->SetClearColor(Color(0.05f, 0.05f, 0.08f, 1));
            m_camera = camera.get();
        }

        void InitSkybox()
        {
            auto skybox = GameObject::Create("Skybox")->AddComponent<Skybox>();
            skybox->SetColor(Color(0.6f, 0.6f, 0.7f, 0.0f));
            skybox->SetTexture(Resources::LoadTexture("texture/env/dawn.tex"), 0.0f);
        }

        void InitLights()
        {
            auto dir_light = GameObject::Create("DirLight")->AddComponent<Light>();
            dir_light->GetTransform()->SetRotation(Quaternion::Euler(40, 150, 0));
            dir_light->SetType(LightType::Directional);
            dir_light->SetColor(Color(1.0f, 0.95f, 0.85f, 1));
            dir_light->EnableShadow(true);
            dir_light->SetShadowTextureSize(2048);
            dir_light->SetOrthographicSize(10);
            dir_light->SetNearClip(-10);
            dir_light->SetFarClip(10);
            dir_light->SetCullingMask(1 << 0);

            auto left_light = GameObject::Create("LeftLight")->AddComponent<Light>();
            left_light->GetTransform()->SetPosition(Vector3(-5, 3, -3));
            left_light->SetType(LightType::Point);
            left_light->SetColor(Color(0.3f, 0.4f, 0.8f, 1));
            left_light->SetRange(12);
            left_light->SetCullingMask(1 << 0);

            auto right_light = GameObject::Create("RightLight")->AddComponent<Light>();
            right_light->GetTransform()->SetPosition(Vector3(5, 3, -3));
            right_light->SetType(LightType::Point);
            right_light->SetColor(Color(0.8f, 0.5f, 0.3f, 1));
            right_light->SetRange(12);
            right_light->SetCullingMask(1 << 0);
        }

        void InitArena()
        {
            auto ground_mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
            auto checker_tex = Resources::LoadTexture("texture/checkflag.png.tex");
            if (checker_tex)
                ground_mat->SetTexture(MaterialProperty::TEXTURE, checker_tex);
            else
                ground_mat->SetTexture(MaterialProperty::TEXTURE, Texture::GetSharedWhiteTexture());
            ground_mat->SetVector(MaterialProperty::TEXTURE_SCALE_OFFSET, Vector4(4, 4, 0, 0));
            ground_mat->SetVector("u_pbr_params", Vector4(0.0f, 0.7f, 1.0f, 0.0f));
            ground_mat->SetVector("u_env_params", Vector4(0.3f, 1.0f, 0, 0));
            if (m_brdf_lut) ground_mat->SetTexture("u_brdf_lut", m_brdf_lut);
            if (m_env_cubemap) ground_mat->SetTexture("u_env_map", m_env_cubemap);
            ground_mat->SetColor(MaterialProperty::COLOR, Color(0.5f, 0.5f, 0.55f, 1));

            auto plane = GameObject::Create("Ground")->AddComponent<MeshRenderer>();
            plane->GetTransform()->SetScale(Vector3(2, 1, 1));
            plane->SetMesh(Resources::LoadMesh("Library/unity default resources.Plane.mesh"));
            plane->SetMaterial(ground_mat);
            plane->EnableRecieveShadow(true);

            auto wall_mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
            wall_mat->SetTexture(MaterialProperty::TEXTURE, Texture::GetSharedWhiteTexture());
            wall_mat->SetColor(MaterialProperty::COLOR, Color(0.15f, 0.15f, 0.2f, 1));
            wall_mat->SetVector("u_pbr_params", Vector4(0.1f, 0.5f, 1.0f, 0.0f));
            wall_mat->SetVector("u_env_params", Vector4(0.2f, 1.0f, 0, 0));
            if (m_brdf_lut) wall_mat->SetTexture("u_brdf_lut", m_brdf_lut);
            if (m_env_cubemap) wall_mat->SetTexture("u_env_map", m_env_cubemap);

            auto back_wall = GameObject::Create("BackWall")->AddComponent<MeshRenderer>();
            back_wall->GetTransform()->SetPosition(Vector3(0, 1.5f, 5));
            back_wall->GetTransform()->SetScale(Vector3(12, 3, 0.2f));
            back_wall->SetMesh(Resources::LoadMesh("Library/unity default resources.Cube.mesh"));
            back_wall->SetMaterial(wall_mat);

            auto left_pillar = GameObject::Create("LeftPillar")->AddComponent<MeshRenderer>();
            left_pillar->GetTransform()->SetPosition(Vector3(-5.5f, 1.5f, 2));
            left_pillar->GetTransform()->SetScale(Vector3(0.5f, 3, 6));
            left_pillar->SetMesh(Resources::LoadMesh("Library/unity default resources.Cube.mesh"));
            left_pillar->SetMaterial(wall_mat);

            auto right_pillar = GameObject::Create("RightPillar")->AddComponent<MeshRenderer>();
            right_pillar->GetTransform()->SetPosition(Vector3(5.5f, 1.5f, 2));
            right_pillar->GetTransform()->SetScale(Vector3(0.5f, 3, 6));
            right_pillar->SetMesh(Resources::LoadMesh("Library/unity default resources.Cube.mesh"));
            right_pillar->SetMaterial(wall_mat);
        }

        void InitFighters()
        {
            m_p1.model = Resources::LoadGameObject("Resources/res/model/unitychan/unitychan.go");
            if (m_p1.model)
            {
                auto anim = m_p1.model->GetComponent<Animation>();
                if (anim) anim->Stop();
                m_p1.FindBones();
                m_p1.pos_x = -2.0f;
                m_p1.facing_right = true;

                TintModel(m_p1.model, Color(0.7f, 0.8f, 1.2f, 1.0f));
                UpgradeMaterialsPBR(m_p1.model);
                auto sm1 = m_p1.model->GetComponent<SpringManager>();
                if (sm1) sm1->Init();
            }

            m_p2.model = Resources::LoadGameObject("Resources/res/model/unitychan/unitychan.go");
            if (m_p2.model)
            {
                auto anim = m_p2.model->GetComponent<Animation>();
                if (anim) anim->Stop();
                m_p2.FindBones();
                m_p2.pos_x = 2.0f;
                m_p2.facing_right = false;

                TintModel(m_p2.model, Color(1.2f, 0.7f, 0.7f, 1.0f));
                UpgradeMaterialsPBR(m_p2.model);
                auto sm2 = m_p2.model->GetComponent<SpringManager>();
                if (sm2) sm2->Init();
            }

            auto idle = MakePose_Idle();
            m_p1.current_pose = idle; m_p1.target_pose = idle;
            m_p2.current_pose = idle; m_p2.target_pose = idle;
            m_p1.UpdatePosition();
            m_p2.UpdatePosition();
            m_p1.ApplyPose(idle);
            m_p2.ApplyPose(idle);
        }

        void UpgradeMaterialsPBR(const Ref<GameObject>& model)
        {
            auto pbr_shader = Shader::Find("PBR_Fighting");
            auto renderers = model->GetComponentsInChildren<MeshRenderer>();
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

                if (m_brdf_lut)
                    pbr_mat->SetTexture("u_brdf_lut", m_brdf_lut);

                String obj_name = renderers[i]->GetGameObject()->GetName();
                bool is_skin = (obj_name.Contains("skin") || obj_name.Contains("Skin") ||
                                obj_name.Contains("face") || obj_name.Contains("Face") ||
                                obj_name.Contains("body") || obj_name.Contains("Body"));
                if (is_skin)
                {
                    pbr_mat->SetVector("u_pbr_params", Vector4(0.02f, 0.5f, 1.0f, 0.0f));
                    if (m_sss_lut)
                    {
                        pbr_mat->SetTexture("u_sss_lut", m_sss_lut);
                        pbr_mat->SetVector("u_sss_params", Vector4(0.6f, 0.8f, 0.5f, 0.0f));
                        renderers[i]->EnableShaderKeyword("SSS_ON");
                    }
                }
                else
                {
                    bool is_metal = (obj_name.Contains("metal") || obj_name.Contains("Metal") ||
                                     obj_name.Contains("armor") || obj_name.Contains("Armor") ||
                                     obj_name.Contains("button") || obj_name.Contains("accessory"));
                    if (is_metal)
                        pbr_mat->SetVector("u_pbr_params", Vector4(0.8f, 0.3f, 1.0f, 0.0f));
                    else
                        pbr_mat->SetVector("u_pbr_params", Vector4(0.05f, 0.6f, 1.0f, 0.0f));
                }

                pbr_mat->SetVector("u_env_params", Vector4(0.3f, 1.0f, 0, 0));
                if (m_env_cubemap) pbr_mat->SetTexture("u_env_map", m_env_cubemap);
                pbr_mat->SetVector("u_sss_params", pbr_mat->GetVector("u_sss_params") ? *pbr_mat->GetVector("u_sss_params") : Vector4(0, 0, 0, 0));
                pbr_mat->SetVector("u_detail_params", Vector4(1, 0, 0, 0));

                renderers[i]->SetMaterial(pbr_mat);
                renderers[i]->EnableRecieveShadow(true);
            }
        }

        void TintModel(const Ref<GameObject>& model, const Color& tint)
        {
            auto renderers = model->GetComponentsInChildren<MeshRenderer>();
            for (int i = 0; i < renderers.Size(); ++i)
            {
                auto mat = renderers[i]->GetMaterial();
                if (mat)
                {
                    const Vector4* existing = mat->GetVector(MaterialProperty::COLOR);
                    if (existing)
                    {
                        Color c(existing->x * tint.r, existing->y * tint.g, existing->z * tint.b, existing->w * tint.a);
                        mat->SetColor(MaterialProperty::COLOR, c);
                    }
                    else
                    {
                        mat->SetColor(MaterialProperty::COLOR, tint);
                    }
                }
            }
        }

        void InitPostProcessing()
        {
            if (!m_camera) return;
            m_bloom = m_camera->GetGameObject()->AddComponent<Bloom>().get();
            m_bloom->SetIntensity(m_base_bloom_intensity);
            m_bloom->SetThreshold(0.7f);
            m_bloom->SetSoftKnee(0.5f);
            m_bloom->SetDiffusion(4.0f);

            m_ssao = m_camera->GetGameObject()->AddComponent<SSAO>().get();
            m_ssao->SetRadius(0.5f);
            m_ssao->SetBias(0.025f);
            m_ssao->SetIntensity(1.5f);
            m_ssao->SetNearClip(m_camera->GetNearClip());
            m_ssao->SetFarClip(m_camera->GetFarClip());

            m_motion_blur = m_camera->GetGameObject()->AddComponent<MotionBlur>().get();
            m_motion_blur->SetStrength(0.0f);
            m_motion_blur->SetSamples(8);
            m_prev_camera_pos = m_camera->GetTransform()->GetPosition();
        }

        void InitUI()
        {
            auto ui_camera = GameObject::Create("UICamera")->AddComponent<Camera>();
            ui_camera->SetClearFlags(CameraClearFlags::Nothing);
            ui_camera->SetDepth(1);
            ui_camera->SetCullingMask(1 << 1);

            auto canvas = GameObject::Create("Canvas")->AddComponent<CanvasRenderer>(FilterMode::Linear);
            canvas->GetGameObject()->SetLayer(1);
            canvas->SetCamera(ui_camera);

            int w = Engine::Instance()->GetWidth();

            auto fps_label = RefMake<Label>();
            fps_label->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            fps_label->SetPivot(Vector2(0, 0));
            fps_label->SetOffset(Vector2i(10, 5));
            fps_label->SetColor(Color(1, 1, 0, 1));
            fps_label->SetFontSize(20);
            fps_label->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Top);
            canvas->AddView(fps_label);
            m_fps_label = fps_label.get();

            int bar_w = w / 2 - 80;
            int bar_h = 20;

            // P1 HP background
            m_p1_hp_bg = RefMake<View>();
            m_p1_hp_bg->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            m_p1_hp_bg->SetPivot(Vector2(0, 0));
            m_p1_hp_bg->SetOffset(Vector2i(40, 40));
            m_p1_hp_bg->SetSize(Vector2i(bar_w, bar_h));
            m_p1_hp_bg->SetColor(Color(0.2f, 0.2f, 0.2f, 0.8f));
            canvas->AddView(m_p1_hp_bg);

            m_p1_hp_delay = RefMake<View>();
            m_p1_hp_delay->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            m_p1_hp_delay->SetPivot(Vector2(0, 0));
            m_p1_hp_delay->SetOffset(Vector2i(40, 40));
            m_p1_hp_delay->SetSize(Vector2i(bar_w, bar_h));
            m_p1_hp_delay->SetColor(Color(1.0f, 1.0f, 1.0f, 0.5f));
            canvas->AddView(m_p1_hp_delay);

            m_p1_hp_bar = RefMake<View>();
            m_p1_hp_bar->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            m_p1_hp_bar->SetPivot(Vector2(0, 0));
            m_p1_hp_bar->SetOffset(Vector2i(40, 40));
            m_p1_hp_bar->SetSize(Vector2i(bar_w, bar_h));
            m_p1_hp_bar->SetColor(Color(0.2f, 0.5f, 1.0f, 0.9f));
            canvas->AddView(m_p1_hp_bar);

            // P2 HP background
            int p2_x = w / 2 + 40;
            m_p2_hp_bg = RefMake<View>();
            m_p2_hp_bg->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            m_p2_hp_bg->SetPivot(Vector2(0, 0));
            m_p2_hp_bg->SetOffset(Vector2i(p2_x, 40));
            m_p2_hp_bg->SetSize(Vector2i(bar_w, bar_h));
            m_p2_hp_bg->SetColor(Color(0.2f, 0.2f, 0.2f, 0.8f));
            canvas->AddView(m_p2_hp_bg);

            m_p2_hp_delay = RefMake<View>();
            m_p2_hp_delay->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            m_p2_hp_delay->SetPivot(Vector2(0, 0));
            m_p2_hp_delay->SetOffset(Vector2i(p2_x, 40));
            m_p2_hp_delay->SetSize(Vector2i(bar_w, bar_h));
            m_p2_hp_delay->SetColor(Color(1.0f, 1.0f, 1.0f, 0.5f));
            canvas->AddView(m_p2_hp_delay);

            m_p2_hp_bar = RefMake<View>();
            m_p2_hp_bar->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            m_p2_hp_bar->SetPivot(Vector2(0, 0));
            m_p2_hp_bar->SetOffset(Vector2i(p2_x, 40));
            m_p2_hp_bar->SetSize(Vector2i(bar_w, bar_h));
            m_p2_hp_bar->SetColor(Color(1.0f, 0.3f, 0.3f, 0.9f));
            canvas->AddView(m_p2_hp_bar);

            // Timer
            auto timer_label = RefMake<Label>();
            timer_label->SetAlignment(ViewAlignment::HCenter | ViewAlignment::Top);
            timer_label->SetPivot(Vector2(0.5f, 0));
            timer_label->SetOffset(Vector2i(0, 30));
            timer_label->SetColor(Color(1, 1, 1, 1));
            timer_label->SetFontSize(36);
            timer_label->SetTextAlignment(ViewAlignment::HCenter | ViewAlignment::Top);
            timer_label->SetText("99");
            canvas->AddView(timer_label);
            m_timer_label = timer_label.get();

            // Round dots P1
            int dot_size = 12;
            m_p1_round_dot1 = RefMake<View>();
            m_p1_round_dot1->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            m_p1_round_dot1->SetPivot(Vector2(0, 0));
            m_p1_round_dot1->SetOffset(Vector2i(40, 65));
            m_p1_round_dot1->SetSize(Vector2i(dot_size, dot_size));
            m_p1_round_dot1->SetColor(Color(0.3f, 0.3f, 0.3f, 0.6f));
            canvas->AddView(m_p1_round_dot1);

            m_p1_round_dot2 = RefMake<View>();
            m_p1_round_dot2->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            m_p1_round_dot2->SetPivot(Vector2(0, 0));
            m_p1_round_dot2->SetOffset(Vector2i(58, 65));
            m_p1_round_dot2->SetSize(Vector2i(dot_size, dot_size));
            m_p1_round_dot2->SetColor(Color(0.3f, 0.3f, 0.3f, 0.6f));
            canvas->AddView(m_p1_round_dot2);

            // Round dots P2
            m_p2_round_dot1 = RefMake<View>();
            m_p2_round_dot1->SetAlignment(ViewAlignment::Right | ViewAlignment::Top);
            m_p2_round_dot1->SetPivot(Vector2(1, 0));
            m_p2_round_dot1->SetOffset(Vector2i(-40, 65));
            m_p2_round_dot1->SetSize(Vector2i(dot_size, dot_size));
            m_p2_round_dot1->SetColor(Color(0.3f, 0.3f, 0.3f, 0.6f));
            canvas->AddView(m_p2_round_dot1);

            m_p2_round_dot2 = RefMake<View>();
            m_p2_round_dot2->SetAlignment(ViewAlignment::Right | ViewAlignment::Top);
            m_p2_round_dot2->SetPivot(Vector2(1, 0));
            m_p2_round_dot2->SetOffset(Vector2i(-58, 65));
            m_p2_round_dot2->SetSize(Vector2i(dot_size, dot_size));
            m_p2_round_dot2->SetColor(Color(0.3f, 0.3f, 0.3f, 0.6f));
            canvas->AddView(m_p2_round_dot2);

            // Player name labels
            auto p1_name = RefMake<Label>();
            p1_name->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
            p1_name->SetPivot(Vector2(0, 0));
            p1_name->SetOffset(Vector2i(40, 22));
            p1_name->SetColor(Color(0.5f, 0.7f, 1.0f, 1));
            p1_name->SetFontSize(16);
            p1_name->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Top);
            p1_name->SetText("P1");
            canvas->AddView(p1_name);
            m_p1_name_label = p1_name.get();

            auto p2_name = RefMake<Label>();
            p2_name->SetAlignment(ViewAlignment::Right | ViewAlignment::Top);
            p2_name->SetPivot(Vector2(1, 0));
            p2_name->SetOffset(Vector2i(-40, 22));
            p2_name->SetColor(Color(1.0f, 0.5f, 0.5f, 1));
            p2_name->SetFontSize(16);
            p2_name->SetTextAlignment(ViewAlignment::Right | ViewAlignment::Top);
            p2_name->SetText("P2");
            canvas->AddView(p2_name);
            m_p2_name_label = p2_name.get();

            // Announcement label
            auto announce = RefMake<Label>();
            announce->SetAlignment(ViewAlignment::HCenter | ViewAlignment::VCenter);
            announce->SetPivot(Vector2(0.5f, 0.5f));
            announce->SetOffset(Vector2i(0, -30));
            announce->SetColor(Color(1, 1, 1, 1));
            announce->SetFontSize(48);
            announce->SetTextAlignment(ViewAlignment::HCenter | ViewAlignment::VCenter);
            announce->SetText("");
            canvas->AddView(announce);
            m_announce_label = announce.get();

            // Combo label
            auto combo = RefMake<Label>();
            combo->SetAlignment(ViewAlignment::HCenter | ViewAlignment::VCenter);
            combo->SetPivot(Vector2(0.5f, 0.5f));
            combo->SetOffset(Vector2i(0, 60));
            combo->SetColor(Color(1, 1, 0, 1));
            combo->SetFontSize(30);
            combo->SetTextAlignment(ViewAlignment::HCenter | ViewAlignment::VCenter);
            combo->SetText("");
            canvas->AddView(combo);
            m_combo_label = combo.get();
        }

        // ─────────────── Announcement system ───────────────

        void ShowAnnouncement(const String& text, float duration)
        {
            m_announce_text = text;
            m_announce_timer = duration;
            m_announce_alpha = 1.0f;
            if (m_announce_label)
            {
                m_announce_label->SetText(text);
                m_announce_label->SetColor(Color(1, 1, 1, 1));
            }
        }

        void UpdateAnnouncement(float dt)
        {
            if (m_announce_timer > 0)
            {
                m_announce_timer -= dt;
                if (m_announce_timer < 0.3f)
                {
                    m_announce_alpha = m_announce_timer / 0.3f;
                    if (m_announce_alpha < 0) m_announce_alpha = 0;
                }
                if (m_announce_label)
                {
                    m_announce_label->SetColor(Color(1, 1, 1, m_announce_alpha));
                }
                if (m_announce_timer <= 0)
                {
                    if (m_announce_label) m_announce_label->SetText("");
                }
            }
        }

        // ─────────────── Input processing ───────────────

        void ProcessFighterInput(Fighter& f, bool up, bool down, bool left, bool right,
                                 bool light_p, bool heavy_p, bool light_k, bool heavy_k, bool block)
        {
            if (m_phase != GamePhase::Fighting) return;
            if (f.freeze_frames > 0) return;
            if (f.state == FighterState::HitStun || f.state == FighterState::BlockStun ||
                f.state == FighterState::Knockdown || f.state == FighterState::GetUp ||
                f.state == FighterState::KO || f.state == FighterState::Victory)
                return;

            f.block_held = block;

            bool forward = f.facing_right ? right : left;
            bool backward = f.facing_right ? left : right;

            if (f.IsAttacking() || f.state == FighterState::Block || f.state == FighterState::Jump)
                return;

            if (light_p) { StartAttack(f, FighterState::LightPunch); return; }
            if (heavy_p) { StartAttack(f, FighterState::HeavyPunch); return; }
            if (light_k) { StartAttack(f, FighterState::LightKick); return; }
            if (heavy_k) { StartAttack(f, FighterState::HeavyKick); return; }

            if (block)
            {
                f.state = FighterState::Block;
                f.state_frame = 0;
                f.SetTargetPose(MakePose_Block(), 12.0f);
                return;
            }

            if (up && f.IsGrounded())
            {
                f.state = FighterState::Jump;
                f.state_frame = 0;
                f.vel_y = JUMP_VELOCITY;
                f.SetTargetPose(MakePose_Jump(), 8.0f);
                return;
            }

            if (down)
            {
                if (f.state != FighterState::Crouch)
                {
                    f.state = FighterState::Crouch;
                    f.state_frame = 0;
                    f.SetTargetPose(MakePose_Crouch(), 8.0f);
                }
                return;
            }

            if (forward)
            {
                if (f.state != FighterState::WalkForward)
                {
                    f.state = FighterState::WalkForward;
                    f.state_frame = 0;
                    f.SetTargetPose(MakePose_WalkForward(), 6.0f);
                }
                float move_speed = 3.0f;
                float dir = f.facing_right ? 1.0f : -1.0f;
                f.pos_x += dir * move_speed * Time::GetDeltaTime() * m_time_scale;
                return;
            }

            if (backward)
            {
                if (f.state != FighterState::WalkBackward)
                {
                    f.state = FighterState::WalkBackward;
                    f.state_frame = 0;
                    f.SetTargetPose(MakePose_WalkBackward(), 6.0f);
                }
                float move_speed = 2.5f;
                float dir = f.facing_right ? -1.0f : 1.0f;
                f.pos_x += dir * move_speed * Time::GetDeltaTime() * m_time_scale;
                return;
            }

            if (f.state != FighterState::Idle)
            {
                f.state = FighterState::Idle;
                f.state_frame = 0;
                f.SetTargetPose(MakePose_Idle(), 6.0f);
            }
        }

        void StartAttack(Fighter& f, FighterState attack)
        {
            f.state = attack;
            f.state_frame = 0;
            f.hit_applied = false;

            switch (attack)
            {
                case FighterState::LightPunch:
                    f.SetTargetPose(MakePose_LightPunchWindup(), 15.0f); break;
                case FighterState::HeavyPunch:
                    f.SetTargetPose(MakePose_HeavyPunchWindup(), 10.0f); break;
                case FighterState::LightKick:
                    f.SetTargetPose(MakePose_LightKickWindup(), 12.0f); break;
                case FighterState::HeavyKick:
                    f.SetTargetPose(MakePose_HeavyKickWindup(), 8.0f); break;
                default: break;
            }
        }

        // ─────────────── State machine update ───────────────

        void UpdateFighterState(Fighter& f, Fighter& opponent)
        {
            if (f.freeze_frames > 0)
            {
                f.freeze_frames--;
                return;
            }

            float dt = Time::GetDeltaTime() * m_time_scale;
            f.state_frame++;

            // Jump physics
            if (f.state == FighterState::Jump)
            {
                f.vel_y += GRAVITY * dt;
                f.pos_y += f.vel_y * dt;
                if (f.pos_y <= 0)
                {
                    f.pos_y = 0;
                    f.vel_y = 0;
                    f.vel_x = 0;
                    f.state = FighterState::Idle;
                    f.state_frame = 0;
                    f.SetTargetPose(MakePose_Idle(), 8.0f);
                    EmitParticles(Vector3(f.pos_x, 0.05f, 0), 4,
                        Color(0.5f, 0.5f, 0.4f, 0.5f), 1.5f, 0.06f);
                }
            }

            // Attack state transitions
            if (f.IsAttacking())
            {
                MoveData md = GetMoveData(f.state);
                int total = md.startup + md.active + md.recovery;

                if (f.state_frame == md.startup)
                {
                    switch (f.state)
                    {
                        case FighterState::LightPunch:
                            f.SetTargetPose(MakePose_LightPunchStrike(), 20.0f); break;
                        case FighterState::HeavyPunch:
                            f.SetTargetPose(MakePose_HeavyPunchStrike(), 15.0f); break;
                        case FighterState::LightKick:
                            f.SetTargetPose(MakePose_LightKickStrike(), 18.0f); break;
                        case FighterState::HeavyKick:
                            f.SetTargetPose(MakePose_HeavyKickStrike(), 12.0f); break;
                        default: break;
                    }
                }

                if (f.state_frame >= total)
                {
                    f.state = FighterState::Idle;
                    f.state_frame = 0;
                    f.SetTargetPose(MakePose_Idle(), 8.0f);
                }
            }

            // Block release
            if (f.state == FighterState::Block && !f.block_held)
            {
                f.state = FighterState::Idle;
                f.state_frame = 0;
                f.SetTargetPose(MakePose_Idle(), 8.0f);
            }

            // Hitstun airborne physics
            if (f.state == FighterState::HitStun)
            {
                if (f.pos_y > 0 || f.vel_y > 0)
                {
                    f.vel_y += GRAVITY * dt;
                    f.pos_y += f.vel_y * dt;
                    f.pos_x += f.vel_x * dt;
                    f.vel_x *= 0.95f;
                    if (f.pos_y <= 0)
                    {
                        f.pos_y = 0;
                        f.vel_y = 0;
                        f.vel_x = 0;
                    }
                }
                else
                {
                    f.vel_x *= 0.9f;
                    f.pos_x += f.vel_x * dt;
                }
            }

            // Knockdown physics (arc + bounce + dust)
            if (f.state == FighterState::Knockdown)
            {
                f.vel_y += GRAVITY * dt;
                f.pos_y += f.vel_y * dt;
                f.pos_x += f.vel_x * dt;
                f.vel_x *= 0.97f;
                if (f.pos_y <= 0)
                {
                    f.pos_y = 0;
                    if (f.vel_y < -2.0f)
                    {
                        f.vel_y = -f.vel_y * 0.3f;
                        f.vel_x *= 0.5f;
                        EmitParticles(Vector3(f.pos_x, 0.05f, 0), 6,
                            Color(0.6f, 0.5f, 0.4f, 0.6f), 2.0f, 0.08f);
                    }
                    else
                    {
                        f.vel_y = 0;
                        f.vel_x = 0;
                    }
                }
                if (f.state_frame > 60)
                {
                    f.state = FighterState::GetUp;
                    f.state_frame = 0;
                    f.SetTargetPose(MakePose_Idle(), 3.0f);
                }
            }

            if (f.state == FighterState::GetUp)
            {
                if (f.state_frame > 20)
                {
                    f.state = FighterState::Idle;
                    f.state_frame = 0;
                    f.SetTargetPose(MakePose_Idle(), 6.0f);
                }
            }

            // Auto-face opponent
            if (f.state != FighterState::Knockdown && f.state != FighterState::KO)
            {
                f.facing_right = (f.pos_x < opponent.pos_x);
            }

            // Wall bounce with velocity reversal
            if (f.pos_x < ARENA_LEFT)
            {
                f.pos_x = ARENA_LEFT;
                if ((f.state == FighterState::HitStun || f.state == FighterState::Knockdown) && f.vel_x < -0.5f)
                {
                    f.vel_x = -f.vel_x * 0.6f;
                    f.vel_y += 3.0f;
                    m_shake_intensity = 0.12f;
                    EmitParticles(Vector3(ARENA_LEFT, 1.0f + f.pos_y, 0), 12,
                        Color(0.7f, 0.7f, 0.9f, 0.9f), 4.0f, 0.06f);
                }
            }
            if (f.pos_x > ARENA_RIGHT)
            {
                f.pos_x = ARENA_RIGHT;
                if ((f.state == FighterState::HitStun || f.state == FighterState::Knockdown) && f.vel_x > 0.5f)
                {
                    f.vel_x = -f.vel_x * 0.6f;
                    f.vel_y += 3.0f;
                    m_shake_intensity = 0.12f;
                    EmitParticles(Vector3(ARENA_RIGHT, 1.0f + f.pos_y, 0), 12,
                        Color(0.7f, 0.7f, 0.9f, 0.9f), 4.0f, 0.06f);
                }
            }

            // Prevent overlapping
            float min_dist = 0.6f;
            float dist = opponent.pos_x - f.pos_x;
            if (fabsf(dist) < min_dist && f.pos_y < 0.3f && opponent.pos_y < 0.3f)
            {
                float push = (min_dist - fabsf(dist)) * 0.5f;
                if (dist > 0) { f.pos_x -= push; opponent.pos_x += push; }
                else { f.pos_x += push; opponent.pos_x -= push; }
            }

            f.UpdatePose(dt);
            f.UpdatePosition();

            // Idle breathing animation
            if (f.state == FighterState::Idle)
            {
                float breath = sinf(m_phase_timer * 2.0f) * 0.005f;
                if (f.bone_transforms[BONE_HIPS])
                {
                    Vector3 pos = f.bone_transforms[BONE_HIPS]->GetLocalPosition();
                    pos.y += breath;
                    f.bone_transforms[BONE_HIPS]->SetLocalPosition(pos);
                }
            }

            // Combo timer
            if (f.combo_count > 0)
            {
                f.combo_timer -= dt;
                if (f.combo_timer <= 0)
                {
                    f.combo_count = 0;
                }
            }
        }

        // ─────────────── Hit detection ───────────────

        void CheckHitDetection()
        {
            if (m_phase != GamePhase::Fighting) return;
            CheckHit(m_p1, m_p2);
            CheckHit(m_p2, m_p1);
        }

        static float PointToSegmentDist(const Vector3& p, const Vector3& a, const Vector3& b)
        {
            Vector3 ab = b - a;
            float t = Vector3::Dot(p - a, ab) / (Vector3::Dot(ab, ab) + 0.0001f);
            if (t < 0) t = 0;
            if (t > 1) t = 1;
            Vector3 closest = a + ab * t;
            return (p - closest).Magnitude();
        }

        void CheckHit(Fighter& attacker, Fighter& defender)
        {
            if (!attacker.IsInActiveFrames()) return;
            if (attacker.hit_applied) return;

            MoveData md = GetMoveData(attacker.state);
            BoneId atk_bone = attacker.GetAttackBone();
            BoneId atk_parent = (atk_bone == BONE_R_HAND) ? BONE_R_FOREARM : BONE_R_LEG;
            Vector3 seg_a = attacker.GetBoneWorldPos(atk_parent);
            Vector3 seg_b = attacker.GetBoneWorldPos(atk_bone);

            Vector3 def_head = Vector3(defender.pos_x, 1.6f + defender.pos_y, 0);
            Vector3 def_hips = Vector3(defender.pos_x, 0.8f + defender.pos_y, 0);
            float body_radius = 0.3f;

            float dist = PointToSegmentDist(def_head, seg_a, seg_b);
            float dist2 = PointToSegmentDist(def_hips, seg_a, seg_b);
            if (dist2 < dist) dist = dist2;

            if (dist < md.hitbox_radius + body_radius)
            {
                attacker.hit_applied = true;
                OnHit(attacker, defender, md);
            }
        }

        void OnHit(Fighter& attacker, Fighter& defender, const MoveData& md)
        {
            bool blocked = (defender.state == FighterState::Block);
            float damage = (float)md.damage;
            int stun_frames;

            if (blocked)
            {
                damage *= 0.15f;
                stun_frames = md.blockstun;
                defender.state = FighterState::BlockStun;
                defender.state_frame = -stun_frames;
                defender.SetTargetPose(MakePose_Block(), 15.0f);

                float push_dir = defender.facing_right ? -1.0f : 1.0f;
                defender.pos_x += push_dir * md.pushback * 0.5f;
            }
            else
            {
                stun_frames = md.hitstun;
                bool heavy = (md.damage >= 12);

                float push_dir = defender.facing_right ? -1.0f : 1.0f;
                if (heavy)
                {
                    defender.state = FighterState::HitStun;
                    defender.state_frame = -stun_frames;
                    defender.SetTargetPose(MakePose_HitHeavy(), 15.0f);
                    defender.vel_y = 6.0f;
                    defender.vel_x = push_dir * 4.0f;
                }
                else
                {
                    defender.state = FighterState::HitStun;
                    defender.state_frame = -stun_frames;
                    defender.SetTargetPose(MakePose_HitLight(), 15.0f);
                    defender.vel_x = push_dir * md.pushback * 3.0f;
                }

                // Combo tracking
                attacker.combo_count++;
                attacker.combo_timer = 1.5f;
            }

            defender.hp -= damage;
            if (defender.hp < 0) defender.hp = 0;

            // Hit freeze
            attacker.freeze_frames = md.hit_freeze_frames;
            defender.freeze_frames = md.hit_freeze_frames;

            // Screen shake
            float shake_str = blocked ? 0.03f : (md.damage >= 12 ? 0.15f : 0.06f);
            m_shake_intensity = shake_str;

            // Bloom flash
            m_bloom_flash = blocked ? 0.3f : (md.damage >= 12 ? 1.0f : 0.5f);

            // Spawn hit particles
            Vector3 hit_pos = Vector3(
                (attacker.pos_x + defender.pos_x) * 0.5f,
                1.0f + defender.pos_y,
                0);
            if (blocked)
            {
                EmitParticles(hit_pos, 8, Color(0.9f, 0.95f, 1.0f, 1.0f), 3.0f, 0.05f);
            }
            else
            {
                int spark_count = md.damage >= 12 ? 20 : 10;
                EmitParticles(hit_pos, spark_count, Color(1.0f, 0.8f, 0.3f, 1.0f), 5.0f, 0.08f);
                EmitParticles(hit_pos, 4, Color(1.0f, 0.2f, 0.1f, 0.8f), 2.0f, 0.12f);
            }

            // Check KO
            if (defender.hp <= 0)
            {
                float ko_push = defender.facing_right ? -1.0f : 1.0f;
                defender.state = FighterState::Knockdown;
                defender.state_frame = 0;
                defender.SetTargetPose(MakePose_Knockdown(), 5.0f);
                defender.vel_y = 8.0f;
                defender.vel_x = ko_push * 5.0f;

                m_time_scale = 0.3f;
                m_slow_mo_timer = 1.0f;

                m_phase = GamePhase::KO;
                m_phase_timer = 0;
                ShowAnnouncement("K.O.!", 2.0f);

                EmitParticles(hit_pos, 30, Color(1.0f, 0.6f, 0.1f, 1.0f), 7.0f, 0.1f);
            }
        }

        // Handle HitStun/BlockStun expiry
        void UpdateStun(Fighter& f)
        {
            if (f.state == FighterState::HitStun || f.state == FighterState::BlockStun)
            {
                if (f.state_frame >= 0)
                {
                    f.state = FighterState::Idle;
                    f.state_frame = 0;
                    f.SetTargetPose(MakePose_Idle(), 6.0f);
                }
            }
        }

        // ─────────────── Camera system ───────────────

        void UpdateCamera()
        {
            if (!m_camera) return;

            float center_x = (m_p1.pos_x + m_p2.pos_x) * 0.5f;
            float dist = fabsf(m_p1.pos_x - m_p2.pos_x);
            float cam_z = -5.0f - dist * 0.6f;
            float cam_y = 1.8f + dist * 0.05f;

            Vector3 target_pos(center_x, cam_y, cam_z);
            Vector3 look_at(center_x, 1.0f, 0);

            // Smooth follow
            Vector3 cur_pos = m_camera->GetTransform()->GetPosition();
            Vector3 new_pos = Vector3::Lerp(cur_pos, target_pos, 0.1f);

            // Add shake
            if (m_shake_intensity > 0.001f)
            {
                m_camera_shake.x = ((rand() % 200 - 100) / 100.0f) * m_shake_intensity;
                m_camera_shake.y = ((rand() % 200 - 100) / 100.0f) * m_shake_intensity;
                m_shake_intensity *= 0.85f;
            }
            else
            {
                m_camera_shake = Vector3(0, 0, 0);
            }

            new_pos = new_pos + m_camera_shake;
            m_camera->GetTransform()->SetPosition(new_pos);

            Vector3 dir = look_at - new_pos;
            if (dir.SqrMagnitude() > 0.001f)
            {
                Quaternion rot = Quaternion::LookRotation(dir, Vector3(0, 1, 0));
                m_camera->GetTransform()->SetRotation(rot);
            }

            if (m_motion_blur)
            {
                Vector3 cam_vel = new_pos - m_prev_camera_pos;
                float speed = cam_vel.Magnitude();
                bool any_attacking = m_p1.IsAttacking() || m_p2.IsAttacking();
                float blur_str = 0.0f;
                if (any_attacking)
                    blur_str = 0.015f;
                if (speed > 0.05f)
                    blur_str += speed * 0.3f;
                if (m_shake_intensity > 0.05f)
                    blur_str += m_shake_intensity * 0.5f;
                if (blur_str > 0.06f) blur_str = 0.06f;

                float vx = (cam_vel.x != 0) ? cam_vel.x / (speed + 0.001f) : 0;
                float vy = (cam_vel.y != 0) ? cam_vel.y / (speed + 0.001f) : 0;
                if (any_attacking && speed < 0.01f)
                {
                    float dir_x = m_p1.IsAttacking() ? (m_p1.facing_right ? 1.0f : -1.0f) :
                                                        (m_p2.facing_right ? 1.0f : -1.0f);
                    vx = dir_x;
                    vy = 0;
                }
                m_motion_blur->SetStrength(blur_str);
                m_motion_blur->SetVelocity(Vector4(vx, vy, 0, 0));
                m_prev_camera_pos = new_pos;
            }
        }

        // ─────────────── UI update ───────────────

        void UpdateUI()
        {
            int w = Engine::Instance()->GetWidth();
            int bar_w = w / 2 - 80;

            // Smooth HP display
            float lerp_speed = 3.0f * Time::GetDeltaTime();
            if (m_p1_hp_display > m_p1.hp)
                m_p1_hp_display -= (m_p1_hp_display - m_p1.hp) * lerp_speed + 0.1f;
            if (m_p1_hp_display < m_p1.hp) m_p1_hp_display = m_p1.hp;

            if (m_p2_hp_display > m_p2.hp)
                m_p2_hp_display -= (m_p2_hp_display - m_p2.hp) * lerp_speed + 0.1f;
            if (m_p2_hp_display < m_p2.hp) m_p2_hp_display = m_p2.hp;

            // Update HP bar sizes
            float p1_ratio = m_p1.hp / FIGHTER_HP;
            float p1_delay_ratio = m_p1_hp_display / FIGHTER_HP;
            int p1_bar_w = (int)(bar_w * p1_ratio);
            int p1_delay_w = (int)(bar_w * p1_delay_ratio);
            if (p1_bar_w < 0) p1_bar_w = 0;
            if (p1_delay_w < 0) p1_delay_w = 0;

            m_p1_hp_bar->SetSize(Vector2i(p1_bar_w, 20));
            m_p1_hp_delay->SetSize(Vector2i(p1_delay_w, 20));

            float p2_ratio = m_p2.hp / FIGHTER_HP;
            float p2_delay_ratio = m_p2_hp_display / FIGHTER_HP;
            int p2_bar_w = (int)(bar_w * p2_ratio);
            int p2_delay_w = (int)(bar_w * p2_delay_ratio);
            if (p2_bar_w < 0) p2_bar_w = 0;
            if (p2_delay_w < 0) p2_delay_w = 0;

            int p2_x = w / 2 + 40;
            int p2_right_offset = bar_w - p2_bar_w;
            int p2_delay_right_offset = bar_w - p2_delay_w;
            m_p2_hp_bar->SetSize(Vector2i(p2_bar_w, 20));
            m_p2_hp_bar->SetOffset(Vector2i(p2_x + p2_right_offset, 40));
            m_p2_hp_delay->SetSize(Vector2i(p2_delay_w, 20));
            m_p2_hp_delay->SetOffset(Vector2i(p2_x + p2_delay_right_offset, 40));

            // Timer
            if (m_phase == GamePhase::Fighting)
            {
                m_round_timer -= Time::GetDeltaTime() * m_time_scale;
                if (m_round_timer < 0) m_round_timer = 0;
            }
            if (m_timer_label)
            {
                m_timer_label->SetText(String::Format("%d", (int)m_round_timer));
            }

            // Round dots
            Color dot_on_p1(0.3f, 0.6f, 1.0f, 1.0f);
            Color dot_on_p2(1.0f, 0.4f, 0.4f, 1.0f);
            Color dot_off(0.3f, 0.3f, 0.3f, 0.6f);

            m_p1_round_dot1->SetColor(m_p1.wins >= 1 ? dot_on_p1 : dot_off);
            m_p1_round_dot2->SetColor(m_p1.wins >= 2 ? dot_on_p1 : dot_off);
            m_p2_round_dot1->SetColor(m_p2.wins >= 1 ? dot_on_p2 : dot_off);
            m_p2_round_dot2->SetColor(m_p2.wins >= 2 ? dot_on_p2 : dot_off);

            // FPS
            if (m_fps_label)
            {
                m_fps_label->SetText(String::Format("FPS:%d", Time::GetFPS()));
            }

            // Combo display
            if (m_combo_label)
            {
                int max_combo = (m_p1.combo_count > m_p2.combo_count) ? m_p1.combo_count : m_p2.combo_count;
                if (max_combo >= 2)
                {
                    m_combo_label->SetText(String::Format("%d HITS!", max_combo));
                    float pulse = sinf(m_phase_timer * 10.0f) * 0.15f + 0.85f;
                    m_combo_label->SetColor(Color(1, 1, 0, pulse));
                }
                else
                {
                    m_combo_label->SetText("");
                }
            }
        }

        // ─────────────── Particle system ───────────────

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
                if (p.life <= 0)
                {
                    p.active = false;
                    continue;
                }
                p.vel.y += GRAVITY * 0.3f * dt;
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

        // ─────────────── Effects update ───────────────

        void UpdateEffects()
        {
            float dt = Time::GetDeltaTime();

            if (m_bloom && m_bloom_flash > 0)
            {
                m_bloom->SetIntensity(m_base_bloom_intensity + m_bloom_flash * 30.0f);
                m_bloom_flash -= dt * 5.0f;
                if (m_bloom_flash < 0) m_bloom_flash = 0;
            }
            else if (m_bloom)
            {
                m_bloom->SetIntensity(m_base_bloom_intensity);
            }

            if (m_slow_mo_timer > 0)
            {
                m_slow_mo_timer -= dt;
                if (m_slow_mo_timer <= 0)
                {
                    m_time_scale = 1.0f;
                }
            }

            // SSAO toggle (Tab key)
            if (Input::GetKeyDown(KeyCode::Tab) && m_ssao)
            {
                m_ssao_enabled = !m_ssao_enabled;
                m_ssao->SetIntensity(m_ssao_enabled ? 1.5f : 0.0f);
            }

            // Muscle deformation
            UpdateMuscleDeformation(m_p1);
            UpdateMuscleDeformation(m_p2);
        }

        void UpdateMuscleDeformation(Fighter& f)
        {
            if (!f.model) return;
            if (f.IsAttacking())
            {
                MoveData md = GetMoveData(f.state);
                float t = (float)f.state_frame / (md.startup + md.active + md.recovery);
                float bulge = sinf(t * 3.14159f);

                if (f.state == FighterState::LightPunch || f.state == FighterState::HeavyPunch)
                {
                    float arm_scale = 1.0f + bulge * 0.15f;
                    if (f.bone_transforms[BONE_R_ARM])
                        f.bone_transforms[BONE_R_ARM]->SetLocalScale(Vector3(arm_scale, arm_scale, 1.0f));
                    if (f.bone_transforms[BONE_R_FOREARM])
                        f.bone_transforms[BONE_R_FOREARM]->SetLocalScale(Vector3(1.0f + bulge * 0.1f, 1.0f + bulge * 0.1f, 1.0f));
                }
                else if (f.state == FighterState::LightKick || f.state == FighterState::HeavyKick)
                {
                    float leg_scale = 1.0f + bulge * 0.12f;
                    if (f.bone_transforms[BONE_R_UPLEG])
                        f.bone_transforms[BONE_R_UPLEG]->SetLocalScale(Vector3(leg_scale, leg_scale, 1.0f));
                    if (f.bone_transforms[BONE_R_LEG])
                        f.bone_transforms[BONE_R_LEG]->SetLocalScale(Vector3(1.0f + bulge * 0.08f, 1.0f + bulge * 0.08f, 1.0f));
                }
            }
            else if (f.state == FighterState::Crouch)
            {
                float crouch_bulge = 1.1f;
                if (f.bone_transforms[BONE_L_UPLEG])
                    f.bone_transforms[BONE_L_UPLEG]->SetLocalScale(Vector3(crouch_bulge, 1.0f, crouch_bulge));
                if (f.bone_transforms[BONE_R_UPLEG])
                    f.bone_transforms[BONE_R_UPLEG]->SetLocalScale(Vector3(crouch_bulge, 1.0f, crouch_bulge));
            }
            else
            {
                for (int b = 0; b < BONE_COUNT; ++b)
                {
                    if (f.bone_transforms[b])
                        f.bone_transforms[b]->SetLocalScale(Vector3(1, 1, 1));
                }
            }
        }

        // ─────────────── Game flow ───────────────

        void UpdateGameFlow()
        {
            float dt = Time::GetDeltaTime();
            m_phase_timer += dt;

            switch (m_phase)
            {
                case GamePhase::Title:
                    if (Input::GetKeyDown(KeyCode::Space) || m_phase_timer > 2.0f)
                    {
                        StartNewMatch();
                    }
                    break;

                case GamePhase::RoundIntro:
                    if (m_phase_timer > 1.5f)
                    {
                        m_phase = GamePhase::FightAnnounce;
                        m_phase_timer = 0;
                        ShowAnnouncement("FIGHT!", 0.8f);
                    }
                    break;

                case GamePhase::FightAnnounce:
                    if (m_phase_timer > 0.8f)
                    {
                        m_phase = GamePhase::Fighting;
                        m_phase_timer = 0;
                    }
                    break;

                case GamePhase::Fighting:
                    if (m_round_timer <= 0)
                    {
                        // Time up — whoever has more HP wins
                        m_phase = GamePhase::KO;
                        m_phase_timer = 0;
                        if (m_p1.hp > m_p2.hp)
                        {
                            m_p2.state = FighterState::Knockdown;
                            m_p2.SetTargetPose(MakePose_Knockdown(), 5.0f);
                        }
                        else if (m_p2.hp > m_p1.hp)
                        {
                            m_p1.state = FighterState::Knockdown;
                            m_p1.SetTargetPose(MakePose_Knockdown(), 5.0f);
                        }
                        ShowAnnouncement("TIME UP!", 2.0f);
                    }
                    break;

                case GamePhase::KO:
                    if (m_phase_timer > 3.0f)
                    {
                        if (m_p1.hp > m_p2.hp || m_p2.hp <= 0)
                            m_p1.wins++;
                        else
                            m_p2.wins++;

                        if (m_p1.wins >= ROUNDS_TO_WIN)
                        {
                            m_phase = GamePhase::Victory;
                            m_phase_timer = 0;
                            m_p1.state = FighterState::Victory;
                            m_p1.SetTargetPose(MakePose_Victory(), 3.0f);
                            ShowAnnouncement("PLAYER 1 WINS!", 3.0f);
                        }
                        else if (m_p2.wins >= ROUNDS_TO_WIN)
                        {
                            m_phase = GamePhase::Victory;
                            m_phase_timer = 0;
                            m_p2.state = FighterState::Victory;
                            m_p2.SetTargetPose(MakePose_Victory(), 3.0f);
                            ShowAnnouncement("PLAYER 2 WINS!", 3.0f);
                        }
                        else
                        {
                            m_phase = GamePhase::RoundEnd;
                            m_phase_timer = 0;
                        }
                    }
                    break;

                case GamePhase::RoundEnd:
                    if (m_phase_timer > 1.0f)
                    {
                        StartNewRound();
                    }
                    break;

                case GamePhase::Victory:
                    if (m_phase_timer > 3.0f)
                    {
                        StartNewMatch();
                    }
                    break;
            }
        }

        void StartNewMatch()
        {
            m_p1.wins = 0;
            m_p2.wins = 0;
            m_current_round = 0;
            StartNewRound();
        }

        void StartNewRound()
        {
            m_current_round++;
            m_round_timer = ROUND_TIME;
            m_time_scale = 1.0f;
            m_slow_mo_timer = 0;
            ResetFighters();
            m_phase = GamePhase::RoundIntro;
            m_phase_timer = 0;
            ShowAnnouncement(String::Format("ROUND %d", m_current_round), 1.5f);
        }

        void ResetFighters()
        {
            m_p1.pos_x = -2.0f;
            m_p1.pos_y = 0;
            m_p1.vel_x = 0;
            m_p1.vel_y = 0;
            m_p1.hp = FIGHTER_HP;
            m_p1.state = FighterState::Idle;
            m_p1.state_frame = 0;
            m_p1.freeze_frames = 0;
            m_p1.facing_right = true;
            m_p1.combo_count = 0;
            m_p1.combo_timer = 0;
            m_p1.SetTargetPose(MakePose_Idle(), 5.0f);

            m_p2.pos_x = 2.0f;
            m_p2.pos_y = 0;
            m_p2.vel_x = 0;
            m_p2.vel_y = 0;
            m_p2.hp = FIGHTER_HP;
            m_p2.state = FighterState::Idle;
            m_p2.state_frame = 0;
            m_p2.freeze_frames = 0;
            m_p2.facing_right = false;
            m_p2.combo_count = 0;
            m_p2.combo_timer = 0;
            m_p2.SetTargetPose(MakePose_Idle(), 5.0f);

            m_p1_hp_display = FIGHTER_HP;
            m_p2_hp_display = FIGHTER_HP;

            m_p1.UpdatePosition();
            m_p2.UpdatePosition();
        }

        // ─────────────── AI ───────────────

        void UpdateAI(FighterAI& ai, Fighter& self, Fighter& opponent)
        {
            if (!ai.enabled) return;
            if (m_phase != GamePhase::Fighting) return;

            ai.out_light_p = false;
            ai.out_heavy_p = false;
            ai.out_light_k = false;
            ai.out_heavy_k = false;
            ai.out_up = false;

            if (!self.CanAct() && self.state != FighterState::Idle) return;

            float dt = Time::GetDeltaTime();
            ai.decision_timer -= dt;
            if (ai.decision_timer > 0) return;

            ai.out_down = false;
            ai.out_left = false;
            ai.out_right = false;
            ai.out_block = false;

            float dist = fabsf(opponent.pos_x - self.pos_x);
            bool opponent_attacking = opponent.IsAttacking() && !opponent.IsInRecovery();

            if (opponent_attacking && dist < 2.5f)
            {
                float r = (float)(rand() % 100) / 100.0f;
                if (r < ai.block_chance * 2.5f)
                {
                    ai.out_block = true;
                    ai.decision_interval = 0.2f + (float)(rand() % 30) / 100.0f;
                    ai.decision_timer = ai.decision_interval;
                    return;
                }
            }

            if (dist > ai.attack_range)
            {
                bool go_right = opponent.pos_x > self.pos_x;
                if (go_right) ai.out_right = true;
                else ai.out_left = true;

                float r = (float)(rand() % 100) / 100.0f;
                if (r < 0.03f)
                {
                    ai.out_up = true;
                    ai.out_right = false;
                    ai.out_left = false;
                }

                ai.decision_interval = 0.1f + (float)(rand() % 20) / 100.0f;
            }
            else
            {
                float r = (float)(rand() % 100) / 100.0f;
                float threshold = 0.0f;

                threshold += 0.30f;
                if (r < threshold) { ai.out_light_p = true; goto done; }
                threshold += 0.25f;
                if (r < threshold) { ai.out_light_k = true; goto done; }
                threshold += 0.15f;
                if (r < threshold) { ai.out_heavy_p = true; goto done; }
                threshold += 0.10f;
                if (r < threshold) { ai.out_heavy_k = true; goto done; }
                threshold += ai.block_chance;
                if (r < threshold) { ai.out_block = true; goto done; }
                threshold += 0.05f;
                if (r < threshold) { ai.out_up = true; goto done; }
                {
                    bool go_back = (dist < 1.0f);
                    if (go_back)
                    {
                        bool back_is_left = self.facing_right;
                        if (back_is_left) ai.out_left = true;
                        else ai.out_right = true;
                    }
                }
                done:

                ai.decision_interval = 0.3f + (float)(rand() % 50) / 100.0f;
                if (!ai.out_block)
                    ai.decision_interval *= (1.0f - ai.aggression * 0.5f);
            }

            ai.decision_timer = ai.decision_interval;
        }

        // ─────────────── Main update ───────────────

        void Update()
        {
            UpdateGameFlow();
            UpdateAnnouncement(Time::GetDeltaTime());

            if (Input::GetKeyDown(KeyCode::F1))
            {
                m_p1_ai.enabled = !m_p1_ai.enabled;
                Log("P1 AI %s", m_p1_ai.enabled ? "ON" : "OFF (keyboard: WASD + JKUIL)");
            }

            if (m_phase == GamePhase::Fighting || m_phase == GamePhase::KO)
            {
                UpdateAI(m_p1_ai, m_p1, m_p2);
                UpdateAI(m_p2_ai, m_p2, m_p1);

                if (m_p1_ai.enabled)
                {
                    ProcessFighterInput(m_p1,
                        m_p1_ai.out_up, m_p1_ai.out_down, m_p1_ai.out_left, m_p1_ai.out_right,
                        m_p1_ai.out_light_p, m_p1_ai.out_heavy_p,
                        m_p1_ai.out_light_k, m_p1_ai.out_heavy_k, m_p1_ai.out_block);
                }
                else
                {
                    ProcessFighterInput(m_p1,
                        Input::GetKeyDown(KeyCode::W),
                        Input::GetKey(KeyCode::S),
                        Input::GetKey(KeyCode::A),
                        Input::GetKey(KeyCode::D),
                        Input::GetKeyDown(KeyCode::J),
                        Input::GetKeyDown(KeyCode::U),
                        Input::GetKeyDown(KeyCode::K),
                        Input::GetKeyDown(KeyCode::I),
                        Input::GetKey(KeyCode::L));
                }

                if (m_p2_ai.enabled)
                {
                    ProcessFighterInput(m_p2,
                        m_p2_ai.out_up, m_p2_ai.out_down, m_p2_ai.out_left, m_p2_ai.out_right,
                        m_p2_ai.out_light_p, m_p2_ai.out_heavy_p,
                        m_p2_ai.out_light_k, m_p2_ai.out_heavy_k, m_p2_ai.out_block);
                }
                else
                {
                    ProcessFighterInput(m_p2,
                        Input::GetKeyDown(KeyCode::UpArrow),
                        Input::GetKey(KeyCode::DownArrow),
                        Input::GetKey(KeyCode::LeftArrow),
                        Input::GetKey(KeyCode::RightArrow),
                        Input::GetKeyDown(KeyCode::Keypad1),
                        Input::GetKeyDown(KeyCode::Keypad4),
                        Input::GetKeyDown(KeyCode::Keypad2),
                        Input::GetKeyDown(KeyCode::Keypad5),
                        Input::GetKey(KeyCode::Keypad3));
                }

                UpdateFighterState(m_p1, m_p2);
                UpdateFighterState(m_p2, m_p1);
                UpdateStun(m_p1);
                UpdateStun(m_p2);
                CheckHitDetection();
            }
            else
            {
                // Still update poses for visual smoothness
                float dt = Time::GetDeltaTime();
                m_p1.UpdatePose(dt);
                m_p2.UpdatePose(dt);
                m_p1.UpdatePosition();
                m_p2.UpdatePosition();
            }

            UpdateCamera();
            UpdateUI();
            UpdateEffects();
            UpdateParticles(Time::GetDeltaTime());
        }
    };
}
