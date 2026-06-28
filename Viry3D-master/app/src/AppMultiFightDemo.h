/*
* Viry3D Multi-Fighter Demo
* 4-player free-for-all with procedural bone animation, multi-target AI,
* enhanced lighting (6 lights), PBR materials, SSAO, MotionBlur, Bloom.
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
    static const int FIGHTER_COUNT = 4;
    static const float MF_ARENA_LEFT = -6.0f;
    static const float MF_ARENA_RIGHT = 6.0f;
    static const float MF_FIGHTER_HP = 120.0f;
    static const float MF_GRAVITY = -25.0f;
    static const float MF_JUMP_VELOCITY = 10.0f;

    // ─────────────── Bone pose system ───────────────

    enum MFBoneId
    {
        MF_BONE_HIPS = 0,
        MF_BONE_SPINE,
        MF_BONE_SPINE1,
        MF_BONE_SPINE2,
        MF_BONE_NECK,
        MF_BONE_HEAD,
        MF_BONE_L_SHOULDER,
        MF_BONE_L_ARM,
        MF_BONE_L_FOREARM,
        MF_BONE_L_HAND,
        MF_BONE_R_SHOULDER,
        MF_BONE_R_ARM,
        MF_BONE_R_FOREARM,
        MF_BONE_R_HAND,
        MF_BONE_L_UPLEG,
        MF_BONE_L_LEG,
        MF_BONE_L_FOOT,
        MF_BONE_R_UPLEG,
        MF_BONE_R_LEG,
        MF_BONE_R_FOOT,
        MF_BONE_COUNT
    };

    static const char* MF_BONE_NAMES[MF_BONE_COUNT] = {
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

    struct MFFighterPose
    {
        Quaternion bones[MF_BONE_COUNT];
        Vector3 hips_offset;

        MFFighterPose()
        {
            for (int i = 0; i < MF_BONE_COUNT; ++i)
                bones[i] = Quaternion::Identity();
        }
    };

    static MFFighterPose MFPose_Idle()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.05f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(5, 0, 0);
        p.bones[MF_BONE_SPINE1] = Quaternion::Euler(3, 0, 0);
        p.bones[MF_BONE_SPINE2] = Quaternion::Euler(-5, 0, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(5, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-10, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(5, 0, -5);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-10, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 0, 50);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 60, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(0, 0, -50);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -60, 0);
        return p;
    }

    static MFFighterPose MFPose_WalkForward()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.08f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(8, 0, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(-25, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-5, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(25, 0, -5);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-25, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(20, 0, 45);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 50, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(-20, 0, -45);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -50, 0);
        return p;
    }

    static MFFighterPose MFPose_WalkBackward()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.06f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(-3, 0, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(20, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-20, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(-15, 0, -5);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-5, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(-10, 0, 55);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 70, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(10, 0, -55);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -70, 0);
        return p;
    }

    static MFFighterPose MFPose_Crouch()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.35f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(15, 0, 0);
        p.bones[MF_BONE_SPINE1] = Quaternion::Euler(10, 0, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(40, 0, 15);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-80, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(40, 0, -15);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-80, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 0, 60);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 80, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(0, 0, -60);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -80, 0);
        return p;
    }

    static MFFighterPose MFPose_LightPunchWindup()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.05f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(5, -15, 0);
        p.bones[MF_BONE_SPINE2] = Quaternion::Euler(0, -10, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(0, 30, -70);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -90, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 0, 50);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 60, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(5, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-10, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(5, 0, -5);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-10, 0, 0);
        return p;
    }

    static MFFighterPose MFPose_LightPunchStrike()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.05f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(5, 20, 0);
        p.bones[MF_BONE_SPINE2] = Quaternion::Euler(0, 15, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(0, 0, -85);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -5, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 0, 50);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 60, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(5, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-10, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(10, 0, -5);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-8, 0, 0);
        return p;
    }

    static MFFighterPose MFPose_HeavyPunchWindup()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.08f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(10, -30, 0);
        p.bones[MF_BONE_SPINE2] = Quaternion::Euler(0, -20, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(30, 40, -80);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -110, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 0, 55);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 70, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(10, 0, 8);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-15, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(5, 0, -8);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-10, 0, 0);
        return p;
    }

    static MFFighterPose MFPose_HeavyPunchStrike()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.05f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(5, 35, 0);
        p.bones[MF_BONE_SPINE2] = Quaternion::Euler(0, 25, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(-10, 0, -90);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 0, 45);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 55, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(5, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-10, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(15, 0, -5);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-5, 0, 0);
        return p;
    }

    static MFFighterPose MFPose_LightKickWindup()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.03f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(-5, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(-50, 0, -10);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-60, 0, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(10, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-15, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 0, 55);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 65, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(0, 0, -55);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -65, 0);
        return p;
    }

    static MFFighterPose MFPose_LightKickStrike()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.03f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(-8, 10, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(-80, 0, -5);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-5, 0, 0);
        p.bones[MF_BONE_R_FOOT] = Quaternion::Euler(-10, 0, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(15, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-20, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 0, 55);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 65, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(0, 0, -55);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -65, 0);
        return p;
    }

    static MFFighterPose MFPose_HeavyKickWindup()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, 0.0f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(-10, -10, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(-30, 30, -10);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-90, 0, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(15, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-20, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(-20, 0, 60);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 70, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(20, 0, -60);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -70, 0);
        return p;
    }

    static MFFighterPose MFPose_HeavyKickStrike()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, 0.05f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(-10, 20, 5);
        p.bones[MF_BONE_HIPS] = Quaternion::Euler(0, 15, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(-90, 20, 0);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-5, 0, 0);
        p.bones[MF_BONE_R_FOOT] = Quaternion::Euler(-15, 0, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(20, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-25, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(-30, 0, 65);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 75, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(30, 0, -65);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -75, 0);
        return p;
    }

    static MFFighterPose MFPose_Block()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.1f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(10, -5, 0);
        p.bones[MF_BONE_SPINE1] = Quaternion::Euler(5, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 30, 70);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 100, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(0, -30, -70);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -100, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(15, 0, 8);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-25, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(15, 0, -8);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-25, 0, 0);
        return p;
    }

    static MFFighterPose MFPose_HitLight()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.08f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(-15, 0, 0);
        p.bones[MF_BONE_SPINE1] = Quaternion::Euler(-10, 0, 0);
        p.bones[MF_BONE_NECK] = Quaternion::Euler(-10, 0, 0);
        p.bones[MF_BONE_HEAD] = Quaternion::Euler(-15, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(10, 0, 40);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 40, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(10, 0, -40);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -40, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(8, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-15, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(8, 0, -5);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-15, 0, 0);
        return p;
    }

    static MFFighterPose MFPose_HitHeavy()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.15f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(-25, 0, 5);
        p.bones[MF_BONE_SPINE1] = Quaternion::Euler(-15, 0, 0);
        p.bones[MF_BONE_SPINE2] = Quaternion::Euler(-10, 0, 0);
        p.bones[MF_BONE_NECK] = Quaternion::Euler(-15, 0, 0);
        p.bones[MF_BONE_HEAD] = Quaternion::Euler(-20, 5, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(20, 0, 30);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 30, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(20, 0, -30);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -30, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(15, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-25, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(15, 0, -5);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-25, 0, 0);
        return p;
    }

    static MFFighterPose MFPose_Knockdown()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.6f, 0);
        p.bones[MF_BONE_HIPS] = Quaternion::Euler(-70, 0, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(-10, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 0, 20);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 20, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(0, 0, -20);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -20, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(60, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-10, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(70, 0, -5);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-20, 0, 0);
        return p;
    }

    static MFFighterPose MFPose_Victory()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, 0.0f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(-5, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 0, 120);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 30, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(0, 0, -120);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -30, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(0, 0, 5);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(0, 0, -5);
        return p;
    }

    static MFFighterPose MFPose_Jump()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, 0.0f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(-5, 0, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(-20, 0, 10);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-30, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(15, 0, -10);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-15, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 0, 60);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 50, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(0, 0, -60);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -50, 0);
        return p;
    }

    static MFFighterPose MFLerpPose(const MFFighterPose& a, const MFFighterPose& b, float t)
    {
        MFFighterPose result;
        t = t < 0 ? 0 : (t > 1 ? 1 : t);
        result.hips_offset = Vector3::Lerp(a.hips_offset, b.hips_offset, t);
        for (int i = 0; i < MF_BONE_COUNT; ++i)
            result.bones[i] = Quaternion::SLerp(a.bones[i], b.bones[i], t);
        return result;
    }

    // ─────────────── Fighter state machine ───────────────

    enum class MFFighterState
    {
        Idle, WalkForward, WalkBackward, Crouch, Jump,
        LightPunch, HeavyPunch, LightKick, HeavyKick,
        Block,
        HitStun, BlockStun, Knockdown, GetUp,
        KO, Victory
    };

    struct MFMoveData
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

    static MFMoveData MFGetMoveData(MFFighterState state)
    {
        MFMoveData m = {};
        switch (state)
        {
            case MFFighterState::LightPunch:
                m = { 4, 3, 8, 5, 12, 8, 0.3f, 0.15f, 3 }; break;
            case MFFighterState::HeavyPunch:
                m = { 10, 4, 16, 12, 20, 14, 0.5f, 0.18f, 5 }; break;
            case MFFighterState::LightKick:
                m = { 5, 3, 10, 6, 14, 10, 0.35f, 0.18f, 3 }; break;
            case MFFighterState::HeavyKick:
                m = { 12, 5, 20, 15, 24, 16, 0.6f, 0.2f, 6 }; break;
            default: break;
        }
        return m;
    }

    // ─────────────── Fighter struct ───────────────

    struct MFFighter
    {
        Ref<GameObject> model;
        Ref<Transform> bone_transforms[MF_BONE_COUNT];
        Quaternion base_bone_rotations[MF_BONE_COUNT];
        Vector3 base_hips_position;

        int fighter_id = 0;
        Color theme_color;
        int current_target = -1;

        float pos_x = 0;
        float pos_y = 0;
        float vel_x = 0;
        float vel_y = 0;
        bool facing_right = true;
        float hp = MF_FIGHTER_HP;

        MFFighterState state = MFFighterState::Idle;
        int state_frame = 0;
        int freeze_frames = 0;
        bool hit_applied = false;

        MFFighterPose current_pose;
        MFFighterPose target_pose;
        float pose_blend = 1.0f;
        float pose_blend_speed = 10.0f;

        int combo_count = 0;
        float combo_timer = 0;
        bool block_held = false;

        bool FindBones()
        {
            if (!model) return false;
            auto root = model->GetTransform();
            for (int i = 0; i < MF_BONE_COUNT; ++i)
            {
                bone_transforms[i] = FindBoneRecursive(root, MF_BONE_NAMES[i]);
                if (!bone_transforms[i])
                {
                    Log("Warning: bone not found: %s", MF_BONE_NAMES[i]);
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

        void ApplyPose(const MFFighterPose& pose)
        {
            for (int i = 0; i < MF_BONE_COUNT; ++i)
            {
                if (bone_transforms[i])
                    bone_transforms[i]->SetLocalRotation(base_bone_rotations[i] * pose.bones[i]);
            }
            if (bone_transforms[MF_BONE_HIPS])
                bone_transforms[MF_BONE_HIPS]->SetLocalPosition(base_hips_position + pose.hips_offset);
        }

        void SetTargetPose(const MFFighterPose& pose, float speed = 10.0f)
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
                current_pose = MFLerpPose(current_pose, target_pose, pose_blend);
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

        Vector3 GetBoneWorldPos(MFBoneId id)
        {
            if (bone_transforms[id])
                return bone_transforms[id]->GetPosition();
            return Vector3(pos_x, 1.0f, 0);
        }

        bool IsAttacking() const
        {
            return state == MFFighterState::LightPunch || state == MFFighterState::HeavyPunch ||
                   state == MFFighterState::LightKick || state == MFFighterState::HeavyKick;
        }

        bool IsInActiveFrames() const
        {
            if (!IsAttacking()) return false;
            MFMoveData md = MFGetMoveData(state);
            return state_frame >= md.startup && state_frame < md.startup + md.active;
        }

        bool IsInRecovery() const
        {
            if (!IsAttacking()) return false;
            MFMoveData md = MFGetMoveData(state);
            return state_frame >= md.startup + md.active;
        }

        MFBoneId GetAttackBone() const
        {
            if (state == MFFighterState::LightPunch || state == MFFighterState::HeavyPunch)
                return MF_BONE_R_HAND;
            return MF_BONE_R_FOOT;
        }

        bool CanAct() const
        {
            return state == MFFighterState::Idle ||
                   state == MFFighterState::WalkForward ||
                   state == MFFighterState::WalkBackward ||
                   state == MFFighterState::Crouch;
        }

        bool IsGrounded() const { return pos_y <= 0.001f; }
        bool IsAlive() const { return state != MFFighterState::KO; }
    };

    // ─────────────── Game flow ───────────────

    enum class MFGamePhase
    {
        Intro,
        FightAnnounce,
        Fighting,
        KO,
        Victory
    };

    // ─────────────── Main demo class ───────────────

    class AppMultiFightDemo : public AppImplement
    {
    public:
        Camera* m_camera = nullptr;
        MFFighter m_fighters[FIGHTER_COUNT];

        Label* m_fps_label = nullptr;
        Label* m_announce_label = nullptr;
        Label* m_combo_label = nullptr;
        Label* m_fighter_name_labels[FIGHTER_COUNT] = {};

        struct HPBarViews
        {
            Ref<View> bg;
            Ref<View> bar;
            Ref<View> delay;
        };
        HPBarViews m_hp_bars[FIGHTER_COUNT];
        float m_hp_display[FIGHTER_COUNT];

        Bloom* m_bloom = nullptr;
        float m_base_bloom_intensity = 10.0f;
        float m_bloom_flash = 0;

        MFGamePhase m_phase = MFGamePhase::Intro;
        float m_phase_timer = 0;

        Vector3 m_camera_shake;
        float m_shake_intensity = 0;
        float m_time_scale = 1.0f;
        float m_slow_mo_timer = 0;

        float m_announce_alpha = 0;
        float m_announce_timer = 0;

        SSAO* m_ssao = nullptr;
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

        struct MFFighterAI
        {
            bool enabled = true;
            float decision_timer = 0;
            float decision_interval = 0.5f;
            float attack_range = 1.8f;
            float aggression = 0.6f;
            float block_chance = 0.15f;
            int target_index = -1;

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
        MFFighterAI m_ai[FIGHTER_COUNT];

        static const char* FIGHTER_NAMES[FIGHTER_COUNT];

        AppMultiFightDemo()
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

            m_ai[0].aggression = 0.55f; m_ai[0].block_chance = 0.18f;
            m_ai[1].aggression = 0.60f; m_ai[1].block_chance = 0.15f;
            m_ai[2].aggression = 0.50f; m_ai[2].block_chance = 0.20f;
            m_ai[3].aggression = 0.65f; m_ai[3].block_chance = 0.12f;

            StartNewMatch();
            Log("Multi-Fighter Demo initialized (4 fighters, AI mode)");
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

        // ─────────────── Init methods ───────────────

        void InitCamera()
        {
            auto camera = GameObject::Create("MainCamera")->AddComponent<Camera>();
            Camera::SetMainCamera(camera);
            camera->GetTransform()->SetPosition(Vector3(0, 2.5f, -8.0f));
            camera->GetTransform()->SetRotation(Quaternion::Euler(10, 0, 0));
            camera->SetNearClip(0.1f);
            camera->SetFarClip(100);
            camera->SetDepth(0);
            camera->SetCullingMask(1 << 0);
            camera->SetClearColor(Color(0.03f, 0.03f, 0.06f, 1));
            m_camera = camera.get();
        }

        void InitSkybox()
        {
            auto skybox = GameObject::Create("Skybox")->AddComponent<Skybox>();
            skybox->SetColor(Color(0.5f, 0.5f, 0.6f, 0.0f));
            skybox->SetTexture(Resources::LoadTexture("texture/env/dawn.tex"), 0.3f);
        }

        void InitLights()
        {
            auto dir_light = GameObject::Create("DirLight")->AddComponent<Light>();
            dir_light->GetTransform()->SetRotation(Quaternion::Euler(40, 150, 0));
            dir_light->SetType(LightType::Directional);
            dir_light->SetColor(Color(1.0f, 0.95f, 0.85f, 1));
            dir_light->EnableShadow(true);
            dir_light->SetShadowTextureSize(2048);
            dir_light->SetOrthographicSize(15);
            dir_light->SetNearClip(-10);
            dir_light->SetFarClip(10);
            dir_light->SetCullingMask(1 << 0);

            auto left_front = GameObject::Create("LeftFrontLight")->AddComponent<Light>();
            left_front->GetTransform()->SetPosition(Vector3(-6, 4, -4));
            left_front->SetType(LightType::Point);
            left_front->SetColor(Color(0.3f, 0.4f, 0.9f, 1));
            left_front->SetRange(15);
            left_front->SetCullingMask(1 << 0);

            auto right_front = GameObject::Create("RightFrontLight")->AddComponent<Light>();
            right_front->GetTransform()->SetPosition(Vector3(6, 4, -4));
            right_front->SetType(LightType::Point);
            right_front->SetColor(Color(0.9f, 0.5f, 0.3f, 1));
            right_front->SetRange(15);
            right_front->SetCullingMask(1 << 0);

            auto left_back = GameObject::Create("LeftBackLight")->AddComponent<Light>();
            left_back->GetTransform()->SetPosition(Vector3(-5, 3, 4));
            left_back->SetType(LightType::Point);
            left_back->SetColor(Color(0.5f, 0.2f, 0.7f, 1));
            left_back->SetRange(12);
            left_back->SetCullingMask(1 << 0);

            auto right_back = GameObject::Create("RightBackLight")->AddComponent<Light>();
            right_back->GetTransform()->SetPosition(Vector3(5, 3, 4));
            right_back->SetType(LightType::Point);
            right_back->SetColor(Color(0.2f, 0.6f, 0.4f, 1));
            right_back->SetRange(12);
            right_back->SetCullingMask(1 << 0);

            auto top_light = GameObject::Create("TopLight")->AddComponent<Light>();
            top_light->GetTransform()->SetPosition(Vector3(0, 8, 0));
            top_light->SetType(LightType::Point);
            top_light->SetColor(Color(1.0f, 0.95f, 0.9f, 1));
            top_light->SetRange(20);
            top_light->SetCullingMask(1 << 0);
        }

        void InitArena()
        {
            auto ground_mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
            auto checker_tex = Resources::LoadTexture("texture/checkflag.png.tex");
            if (checker_tex)
                ground_mat->SetTexture(MaterialProperty::TEXTURE, checker_tex);
            else
                ground_mat->SetTexture(MaterialProperty::TEXTURE, Texture::GetSharedWhiteTexture());
            ground_mat->SetVector(MaterialProperty::TEXTURE_SCALE_OFFSET, Vector4(6, 6, 0, 0));
            ground_mat->SetVector("u_pbr_params", Vector4(0.0f, 0.7f, 1.0f, 0.0f));
            ground_mat->SetVector("u_env_params", Vector4(0.3f, 1.0f, 0, 0));
            if (m_brdf_lut) ground_mat->SetTexture("u_brdf_lut", m_brdf_lut);
            if (m_env_cubemap) ground_mat->SetTexture("u_env_map", m_env_cubemap);
            ground_mat->SetColor(MaterialProperty::COLOR, Color(0.4f, 0.42f, 0.5f, 1));

            auto plane = GameObject::Create("Ground")->AddComponent<MeshRenderer>();
            plane->GetTransform()->SetScale(Vector3(3, 1, 1.5f));
            plane->SetMesh(Resources::LoadMesh("Library/unity default resources.Plane.mesh"));
            plane->SetMaterial(ground_mat);
            plane->EnableRecieveShadow(true);

            auto wall_mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
            wall_mat->SetTexture(MaterialProperty::TEXTURE, Texture::GetSharedWhiteTexture());
            wall_mat->SetColor(MaterialProperty::COLOR, Color(0.12f, 0.12f, 0.18f, 1));
            wall_mat->SetVector("u_pbr_params", Vector4(0.1f, 0.5f, 1.0f, 0.0f));
            wall_mat->SetVector("u_env_params", Vector4(0.2f, 1.0f, 0, 0));
            if (m_brdf_lut) wall_mat->SetTexture("u_brdf_lut", m_brdf_lut);
            if (m_env_cubemap) wall_mat->SetTexture("u_env_map", m_env_cubemap);

            auto back_wall = GameObject::Create("BackWall")->AddComponent<MeshRenderer>();
            back_wall->GetTransform()->SetPosition(Vector3(0, 2.0f, 6));
            back_wall->GetTransform()->SetScale(Vector3(16, 4, 0.2f));
            back_wall->SetMesh(Resources::LoadMesh("Library/unity default resources.Cube.mesh"));
            back_wall->SetMaterial(wall_mat);

            auto pillar_mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
            pillar_mat->SetTexture(MaterialProperty::TEXTURE, Texture::GetSharedWhiteTexture());
            pillar_mat->SetColor(MaterialProperty::COLOR, Color(0.3f, 0.3f, 0.35f, 1));
            pillar_mat->SetVector("u_pbr_params", Vector4(0.7f, 0.3f, 1.0f, 0.0f));
            pillar_mat->SetVector("u_env_params", Vector4(0.4f, 1.0f, 0, 0));
            if (m_brdf_lut) pillar_mat->SetTexture("u_brdf_lut", m_brdf_lut);
            if (m_env_cubemap) pillar_mat->SetTexture("u_env_map", m_env_cubemap);

            float pillar_positions[][3] = {
                {-7.0f, 1.75f, -3.0f},
                { 7.0f, 1.75f, -3.0f},
                {-7.0f, 1.75f,  3.0f},
                { 7.0f, 1.75f,  3.0f}
            };
            for (int i = 0; i < 4; ++i)
            {
                auto pillar = GameObject::Create(String::Format("Pillar%d", i))->AddComponent<MeshRenderer>();
                pillar->GetTransform()->SetPosition(Vector3(pillar_positions[i][0], pillar_positions[i][1], pillar_positions[i][2]));
                pillar->GetTransform()->SetScale(Vector3(0.5f, 3.5f, 0.5f));
                pillar->SetMesh(Resources::LoadMesh("Library/unity default resources.Cube.mesh"));
                pillar->SetMaterial(pillar_mat);
                pillar->EnableRecieveShadow(true);
            }

            auto deco_mat = RefMake<Material>(Shader::Find("PBR_Fighting"));
            deco_mat->SetTexture(MaterialProperty::TEXTURE, Texture::GetSharedWhiteTexture());
            deco_mat->SetColor(MaterialProperty::COLOR, Color(0.4f, 0.45f, 0.55f, 1));
            deco_mat->SetVector("u_pbr_params", Vector4(0.5f, 0.4f, 1.0f, 0.0f));
            deco_mat->SetVector("u_env_params", Vector4(0.3f, 1.0f, 0, 0));
            if (m_brdf_lut) deco_mat->SetTexture("u_brdf_lut", m_brdf_lut);
            if (m_env_cubemap) deco_mat->SetTexture("u_env_map", m_env_cubemap);

            for (int i = 0; i < 4; ++i)
            {
                float angle = i * 90.0f + 45.0f;
                float rad = angle * 3.14159265f / 180.0f;
                float px = cosf(rad) * 1.5f;
                float pz = sinf(rad) * 1.5f;
                auto deco = GameObject::Create(String::Format("Deco%d", i))->AddComponent<MeshRenderer>();
                deco->GetTransform()->SetPosition(Vector3(px, 0.01f, pz));
                deco->GetTransform()->SetScale(Vector3(0.3f, 0.02f, 0.3f));
                deco->GetTransform()->SetRotation(Quaternion::Euler(0, angle, 0));
                deco->SetMesh(Resources::LoadMesh("Library/unity default resources.Cube.mesh"));
                deco->SetMaterial(deco_mat);
            }
        }

        void InitFighters()
        {
            struct FighterConfig
            {
                float start_x;
                bool facing_right;
                Color tint;
            };
            FighterConfig configs[FIGHTER_COUNT] = {
                { -3.5f, true,  Color(0.7f, 0.8f, 1.3f, 1.0f) },
                {  3.5f, false, Color(1.3f, 0.7f, 0.7f, 1.0f) },
                { -1.5f, true,  Color(0.7f, 1.2f, 0.8f, 1.0f) },
                {  1.5f, false, Color(1.2f, 1.0f, 0.6f, 1.0f) },
            };

            for (int i = 0; i < FIGHTER_COUNT; ++i)
            {
                m_fighters[i].fighter_id = i;
                m_fighters[i].theme_color = configs[i].tint;
                m_fighters[i].model = Resources::LoadGameObject("Resources/res/model/unitychan/unitychan.go");
                if (m_fighters[i].model)
                {
                    auto anim = m_fighters[i].model->GetComponent<Animation>();
                    if (anim) anim->Stop();
                    m_fighters[i].FindBones();
                    m_fighters[i].pos_x = configs[i].start_x;
                    m_fighters[i].facing_right = configs[i].facing_right;

                    TintModel(m_fighters[i].model, configs[i].tint);
                    UpgradeMaterialsPBR(m_fighters[i].model);
                    auto sm = m_fighters[i].model->GetComponent<SpringManager>();
                    if (sm) sm->Init();
                }

                auto idle = MFPose_Idle();
                m_fighters[i].current_pose = idle;
                m_fighters[i].target_pose = idle;
                m_fighters[i].UpdatePosition();
                m_fighters[i].ApplyPose(idle);
                m_hp_display[i] = MF_FIGHTER_HP;
            }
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

                if (m_brdf_lut) pbr_mat->SetTexture("u_brdf_lut", m_brdf_lut);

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

            Color bar_colors[FIGHTER_COUNT] = {
                Color(0.3f, 0.5f, 1.0f, 0.9f),
                Color(1.0f, 0.3f, 0.3f, 0.9f),
                Color(0.3f, 0.9f, 0.4f, 0.9f),
                Color(1.0f, 0.85f, 0.2f, 0.9f),
            };
            Color name_colors[FIGHTER_COUNT] = {
                Color(0.5f, 0.7f, 1.0f, 1),
                Color(1.0f, 0.5f, 0.5f, 1),
                Color(0.5f, 1.0f, 0.6f, 1),
                Color(1.0f, 0.9f, 0.4f, 1),
            };

            int gap = 10;
            int total_gap = gap * (FIGHTER_COUNT + 1);
            int bar_w = (w - total_gap) / FIGHTER_COUNT;
            int bar_h = 16;
            int bar_y = 40;

            for (int i = 0; i < FIGHTER_COUNT; ++i)
            {
                int bar_x = gap + i * (bar_w + gap);

                auto name_label = RefMake<Label>();
                name_label->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
                name_label->SetPivot(Vector2(0, 0));
                name_label->SetOffset(Vector2i(bar_x, bar_y - 18));
                name_label->SetColor(name_colors[i]);
                name_label->SetFontSize(14);
                name_label->SetTextAlignment(ViewAlignment::Left | ViewAlignment::Top);
                name_label->SetText(String::Format("P%d", i + 1));
                canvas->AddView(name_label);
                m_fighter_name_labels[i] = name_label.get();

                m_hp_bars[i].bg = RefMake<View>();
                m_hp_bars[i].bg->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
                m_hp_bars[i].bg->SetPivot(Vector2(0, 0));
                m_hp_bars[i].bg->SetOffset(Vector2i(bar_x, bar_y));
                m_hp_bars[i].bg->SetSize(Vector2i(bar_w, bar_h));
                m_hp_bars[i].bg->SetColor(Color(0.2f, 0.2f, 0.2f, 0.8f));
                canvas->AddView(m_hp_bars[i].bg);

                m_hp_bars[i].delay = RefMake<View>();
                m_hp_bars[i].delay->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
                m_hp_bars[i].delay->SetPivot(Vector2(0, 0));
                m_hp_bars[i].delay->SetOffset(Vector2i(bar_x, bar_y));
                m_hp_bars[i].delay->SetSize(Vector2i(bar_w, bar_h));
                m_hp_bars[i].delay->SetColor(Color(1.0f, 1.0f, 1.0f, 0.5f));
                canvas->AddView(m_hp_bars[i].delay);

                m_hp_bars[i].bar = RefMake<View>();
                m_hp_bars[i].bar->SetAlignment(ViewAlignment::Left | ViewAlignment::Top);
                m_hp_bars[i].bar->SetPivot(Vector2(0, 0));
                m_hp_bars[i].bar->SetOffset(Vector2i(bar_x, bar_y));
                m_hp_bars[i].bar->SetSize(Vector2i(bar_w, bar_h));
                m_hp_bars[i].bar->SetColor(bar_colors[i]);
                canvas->AddView(m_hp_bars[i].bar);
            }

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
                    m_announce_label->SetColor(Color(1, 1, 1, m_announce_alpha));
                if (m_announce_timer <= 0)
                {
                    if (m_announce_label) m_announce_label->SetText("");
                }
            }
        }

        // ─────────────── Input / attack processing ───────────────

        void ProcessFighterInput(MFFighter& f, bool up, bool down, bool left, bool right,
                                 bool light_p, bool heavy_p, bool light_k, bool heavy_k, bool block)
        {
            if (m_phase != MFGamePhase::Fighting) return;
            if (f.freeze_frames > 0) return;
            if (!f.IsAlive()) return;
            if (f.state == MFFighterState::HitStun || f.state == MFFighterState::BlockStun ||
                f.state == MFFighterState::Knockdown || f.state == MFFighterState::GetUp ||
                f.state == MFFighterState::Victory)
                return;

            f.block_held = block;
            bool forward = f.facing_right ? right : left;
            bool backward = f.facing_right ? left : right;

            if (f.IsAttacking() || f.state == MFFighterState::Block || f.state == MFFighterState::Jump)
                return;

            if (light_p) { StartAttack(f, MFFighterState::LightPunch); return; }
            if (heavy_p) { StartAttack(f, MFFighterState::HeavyPunch); return; }
            if (light_k) { StartAttack(f, MFFighterState::LightKick); return; }
            if (heavy_k) { StartAttack(f, MFFighterState::HeavyKick); return; }

            if (block)
            {
                f.state = MFFighterState::Block;
                f.state_frame = 0;
                f.SetTargetPose(MFPose_Block(), 12.0f);
                return;
            }

            if (up && f.IsGrounded())
            {
                f.state = MFFighterState::Jump;
                f.state_frame = 0;
                f.vel_y = MF_JUMP_VELOCITY;
                f.SetTargetPose(MFPose_Jump(), 8.0f);
                return;
            }

            if (down)
            {
                if (f.state != MFFighterState::Crouch)
                {
                    f.state = MFFighterState::Crouch;
                    f.state_frame = 0;
                    f.SetTargetPose(MFPose_Crouch(), 8.0f);
                }
                return;
            }

            if (forward)
            {
                if (f.state != MFFighterState::WalkForward)
                {
                    f.state = MFFighterState::WalkForward;
                    f.state_frame = 0;
                    f.SetTargetPose(MFPose_WalkForward(), 6.0f);
                }
                float move_speed = 3.0f;
                float dir = f.facing_right ? 1.0f : -1.0f;
                f.pos_x += dir * move_speed * Time::GetDeltaTime() * m_time_scale;
                return;
            }

            if (backward)
            {
                if (f.state != MFFighterState::WalkBackward)
                {
                    f.state = MFFighterState::WalkBackward;
                    f.state_frame = 0;
                    f.SetTargetPose(MFPose_WalkBackward(), 6.0f);
                }
                float move_speed = 2.5f;
                float dir = f.facing_right ? -1.0f : 1.0f;
                f.pos_x += dir * move_speed * Time::GetDeltaTime() * m_time_scale;
                return;
            }

            if (f.state != MFFighterState::Idle)
            {
                f.state = MFFighterState::Idle;
                f.state_frame = 0;
                f.SetTargetPose(MFPose_Idle(), 6.0f);
            }
        }

        void StartAttack(MFFighter& f, MFFighterState attack)
        {
            f.state = attack;
            f.state_frame = 0;
            f.hit_applied = false;

            switch (attack)
            {
                case MFFighterState::LightPunch:
                    f.SetTargetPose(MFPose_LightPunchWindup(), 15.0f); break;
                case MFFighterState::HeavyPunch:
                    f.SetTargetPose(MFPose_HeavyPunchWindup(), 10.0f); break;
                case MFFighterState::LightKick:
                    f.SetTargetPose(MFPose_LightKickWindup(), 12.0f); break;
                case MFFighterState::HeavyKick:
                    f.SetTargetPose(MFPose_HeavyKickWindup(), 8.0f); break;
                default: break;
            }
        }

        // ─────────────── State machine update ───────────────

        void UpdateFighterState(MFFighter& f, int fighter_idx)
        {
            if (f.freeze_frames > 0)
            {
                f.freeze_frames--;
                return;
            }
            if (!f.IsAlive()) return;

            float dt = Time::GetDeltaTime() * m_time_scale;
            f.state_frame++;

            if (f.state == MFFighterState::Jump)
            {
                f.vel_y += MF_GRAVITY * dt;
                f.pos_y += f.vel_y * dt;
                if (f.pos_y <= 0)
                {
                    f.pos_y = 0;
                    f.vel_y = 0;
                    f.vel_x = 0;
                    f.state = MFFighterState::Idle;
                    f.state_frame = 0;
                    f.SetTargetPose(MFPose_Idle(), 8.0f);
                    EmitParticles(Vector3(f.pos_x, 0.05f, 0), 4,
                        Color(0.5f, 0.5f, 0.4f, 0.5f), 1.5f, 0.06f);
                }
            }

            if (f.IsAttacking())
            {
                MFMoveData md = MFGetMoveData(f.state);
                int total = md.startup + md.active + md.recovery;

                if (f.state_frame == md.startup)
                {
                    switch (f.state)
                    {
                        case MFFighterState::LightPunch:
                            f.SetTargetPose(MFPose_LightPunchStrike(), 20.0f); break;
                        case MFFighterState::HeavyPunch:
                            f.SetTargetPose(MFPose_HeavyPunchStrike(), 15.0f); break;
                        case MFFighterState::LightKick:
                            f.SetTargetPose(MFPose_LightKickStrike(), 18.0f); break;
                        case MFFighterState::HeavyKick:
                            f.SetTargetPose(MFPose_HeavyKickStrike(), 12.0f); break;
                        default: break;
                    }
                }

                if (f.state_frame >= total)
                {
                    f.state = MFFighterState::Idle;
                    f.state_frame = 0;
                    f.SetTargetPose(MFPose_Idle(), 8.0f);
                }
            }

            if (f.state == MFFighterState::Block && !f.block_held)
            {
                f.state = MFFighterState::Idle;
                f.state_frame = 0;
                f.SetTargetPose(MFPose_Idle(), 8.0f);
            }

            if (f.state == MFFighterState::HitStun)
            {
                if (f.pos_y > 0 || f.vel_y > 0)
                {
                    f.vel_y += MF_GRAVITY * dt;
                    f.pos_y += f.vel_y * dt;
                    f.pos_x += f.vel_x * dt;
                    f.vel_x *= 0.95f;
                    if (f.pos_y <= 0)
                    {
                        f.pos_y = 0; f.vel_y = 0; f.vel_x = 0;
                    }
                }
                else
                {
                    f.vel_x *= 0.9f;
                    f.pos_x += f.vel_x * dt;
                }
            }

            if (f.state == MFFighterState::Knockdown)
            {
                f.vel_y += MF_GRAVITY * dt;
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
                if (f.hp <= 0 && f.state_frame > 40)
                {
                    f.state = MFFighterState::KO;
                    f.state_frame = 0;
                    CheckVictoryCondition();
                }
                else if (f.hp > 0 && f.state_frame > 60)
                {
                    f.state = MFFighterState::GetUp;
                    f.state_frame = 0;
                    f.SetTargetPose(MFPose_Idle(), 3.0f);
                }
            }

            if (f.state == MFFighterState::GetUp)
            {
                if (f.state_frame > 20)
                {
                    f.state = MFFighterState::Idle;
                    f.state_frame = 0;
                    f.SetTargetPose(MFPose_Idle(), 6.0f);
                }
            }

            // Face current target
            if (f.state != MFFighterState::Knockdown && f.state != MFFighterState::KO &&
                f.current_target >= 0 && f.current_target < FIGHTER_COUNT)
            {
                f.facing_right = (f.pos_x < m_fighters[f.current_target].pos_x);
            }

            // Wall clamp
            if (f.pos_x < MF_ARENA_LEFT)
            {
                f.pos_x = MF_ARENA_LEFT;
                if ((f.state == MFFighterState::HitStun || f.state == MFFighterState::Knockdown) && f.vel_x < -0.5f)
                {
                    f.vel_x = -f.vel_x * 0.6f;
                    f.vel_y += 3.0f;
                    m_shake_intensity = 0.12f;
                    EmitParticles(Vector3(MF_ARENA_LEFT, 1.0f + f.pos_y, 0), 12,
                        Color(0.7f, 0.7f, 0.9f, 0.9f), 4.0f, 0.06f);
                }
            }
            if (f.pos_x > MF_ARENA_RIGHT)
            {
                f.pos_x = MF_ARENA_RIGHT;
                if ((f.state == MFFighterState::HitStun || f.state == MFFighterState::Knockdown) && f.vel_x > 0.5f)
                {
                    f.vel_x = -f.vel_x * 0.6f;
                    f.vel_y += 3.0f;
                    m_shake_intensity = 0.12f;
                    EmitParticles(Vector3(MF_ARENA_RIGHT, 1.0f + f.pos_y, 0), 12,
                        Color(0.7f, 0.7f, 0.9f, 0.9f), 4.0f, 0.06f);
                }
            }

            // Prevent overlapping with all other fighters
            for (int j = 0; j < FIGHTER_COUNT; ++j)
            {
                if (j == fighter_idx) continue;
                if (!m_fighters[j].IsAlive()) continue;
                float min_dist = 0.6f;
                float dist = m_fighters[j].pos_x - f.pos_x;
                if (fabsf(dist) < min_dist && f.pos_y < 0.3f && m_fighters[j].pos_y < 0.3f)
                {
                    float push = (min_dist - fabsf(dist)) * 0.5f;
                    if (dist > 0) { f.pos_x -= push; m_fighters[j].pos_x += push; }
                    else { f.pos_x += push; m_fighters[j].pos_x -= push; }
                }
            }

            f.UpdatePose(dt);
            f.UpdatePosition();

            if (f.state == MFFighterState::Idle)
            {
                float breath = sinf(m_phase_timer * 2.0f + fighter_idx * 1.5f) * 0.005f;
                if (f.bone_transforms[MF_BONE_HIPS])
                {
                    Vector3 pos = f.bone_transforms[MF_BONE_HIPS]->GetLocalPosition();
                    pos.y += breath;
                    f.bone_transforms[MF_BONE_HIPS]->SetLocalPosition(pos);
                }
            }

            if (f.combo_count > 0)
            {
                f.combo_timer -= dt;
                if (f.combo_timer <= 0) f.combo_count = 0;
            }
        }

        // ─────────────── Hit detection ───────────────

        void CheckHitDetection()
        {
            if (m_phase != MFGamePhase::Fighting) return;
            for (int i = 0; i < FIGHTER_COUNT; ++i)
            {
                if (!m_fighters[i].IsAlive()) continue;
                for (int j = 0; j < FIGHTER_COUNT; ++j)
                {
                    if (i == j) continue;
                    if (!m_fighters[j].IsAlive()) continue;
                    CheckHit(m_fighters[i], m_fighters[j]);
                }
            }
        }

        static float MFPointToSegmentDist(const Vector3& p, const Vector3& a, const Vector3& b)
        {
            Vector3 ab = b - a;
            float t = Vector3::Dot(p - a, ab) / (Vector3::Dot(ab, ab) + 0.0001f);
            if (t < 0) t = 0;
            if (t > 1) t = 1;
            Vector3 closest = a + ab * t;
            return (p - closest).Magnitude();
        }

        void CheckHit(MFFighter& attacker, MFFighter& defender)
        {
            if (!attacker.IsInActiveFrames()) return;
            if (attacker.hit_applied) return;

            MFMoveData md = MFGetMoveData(attacker.state);
            MFBoneId atk_bone = attacker.GetAttackBone();
            MFBoneId atk_parent = (atk_bone == MF_BONE_R_HAND) ? MF_BONE_R_FOREARM : MF_BONE_R_LEG;
            Vector3 seg_a = attacker.GetBoneWorldPos(atk_parent);
            Vector3 seg_b = attacker.GetBoneWorldPos(atk_bone);

            Vector3 def_head = Vector3(defender.pos_x, 1.6f + defender.pos_y, 0);
            Vector3 def_hips = Vector3(defender.pos_x, 0.8f + defender.pos_y, 0);
            float body_radius = 0.3f;

            float dist = MFPointToSegmentDist(def_head, seg_a, seg_b);
            float dist2 = MFPointToSegmentDist(def_hips, seg_a, seg_b);
            if (dist2 < dist) dist = dist2;

            if (dist < md.hitbox_radius + body_radius)
            {
                attacker.hit_applied = true;
                OnHit(attacker, defender, md);
            }
        }

        void OnHit(MFFighter& attacker, MFFighter& defender, const MFMoveData& md)
        {
            bool blocked = (defender.state == MFFighterState::Block);
            float damage = (float)md.damage;
            int stun_frames;

            if (blocked)
            {
                damage *= 0.15f;
                stun_frames = md.blockstun;
                defender.state = MFFighterState::BlockStun;
                defender.state_frame = -stun_frames;
                defender.SetTargetPose(MFPose_Block(), 15.0f);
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
                    defender.state = MFFighterState::HitStun;
                    defender.state_frame = -stun_frames;
                    defender.SetTargetPose(MFPose_HitHeavy(), 15.0f);
                    defender.vel_y = 6.0f;
                    defender.vel_x = push_dir * 4.0f;
                }
                else
                {
                    defender.state = MFFighterState::HitStun;
                    defender.state_frame = -stun_frames;
                    defender.SetTargetPose(MFPose_HitLight(), 15.0f);
                    defender.vel_x = push_dir * md.pushback * 3.0f;
                }

                attacker.combo_count++;
                attacker.combo_timer = 1.5f;
            }

            defender.hp -= damage;
            if (defender.hp < 0) defender.hp = 0;

            attacker.freeze_frames = md.hit_freeze_frames;
            defender.freeze_frames = md.hit_freeze_frames;

            float shake_str = blocked ? 0.03f : (md.damage >= 12 ? 0.15f : 0.06f);
            m_shake_intensity = shake_str;

            m_bloom_flash = blocked ? 0.3f : (md.damage >= 12 ? 1.0f : 0.5f);

            Vector3 hit_pos = Vector3(
                (attacker.pos_x + defender.pos_x) * 0.5f,
                1.0f + defender.pos_y, 0);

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

            if (defender.hp <= 0)
            {
                float ko_push = defender.facing_right ? -1.0f : 1.0f;
                defender.state = MFFighterState::Knockdown;
                defender.state_frame = 0;
                defender.SetTargetPose(MFPose_Knockdown(), 5.0f);
                defender.vel_y = 8.0f;
                defender.vel_x = ko_push * 5.0f;

                m_time_scale = 0.3f;
                m_slow_mo_timer = 1.0f;

                ShowAnnouncement("K.O.!", 1.5f);
                EmitParticles(hit_pos, 30, Color(1.0f, 0.6f, 0.1f, 1.0f), 7.0f, 0.1f);
            }
        }

        void UpdateStun(MFFighter& f)
        {
            if (f.state == MFFighterState::HitStun || f.state == MFFighterState::BlockStun)
            {
                if (f.state_frame >= 0)
                {
                    f.state = MFFighterState::Idle;
                    f.state_frame = 0;
                    f.SetTargetPose(MFPose_Idle(), 6.0f);
                }
            }
        }

        // ─────────────── Camera system ───────────────

        void UpdateCamera()
        {
            if (!m_camera) return;

            float sum_x = 0;
            float min_x = 999, max_x = -999;
            int alive = 0;
            for (int i = 0; i < FIGHTER_COUNT; ++i)
            {
                if (m_fighters[i].IsAlive())
                {
                    sum_x += m_fighters[i].pos_x;
                    if (m_fighters[i].pos_x < min_x) min_x = m_fighters[i].pos_x;
                    if (m_fighters[i].pos_x > max_x) max_x = m_fighters[i].pos_x;
                    alive++;
                }
            }

            if (alive == 0) return;
            float center_x = sum_x / alive;
            float spread = max_x - min_x;
            if (spread < 4.0f) spread = 4.0f;
            float cam_z = -5.0f - spread * 0.5f;
            float cam_y = 2.0f + spread * 0.04f;

            Vector3 target_pos(center_x, cam_y, cam_z);
            Vector3 look_at(center_x, 1.0f, 0);

            Vector3 cur_pos = m_camera->GetTransform()->GetPosition();
            Vector3 new_pos = Vector3::Lerp(cur_pos, target_pos, 0.08f);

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
                bool any_attacking = false;
                for (int i = 0; i < FIGHTER_COUNT; ++i)
                    if (m_fighters[i].IsAttacking()) { any_attacking = true; break; }

                float blur_str = 0.0f;
                if (any_attacking) blur_str = 0.015f;
                if (speed > 0.05f) blur_str += speed * 0.3f;
                if (m_shake_intensity > 0.05f) blur_str += m_shake_intensity * 0.5f;
                if (blur_str > 0.06f) blur_str = 0.06f;

                float vx = (cam_vel.x != 0) ? cam_vel.x / (speed + 0.001f) : 0;
                float vy = (cam_vel.y != 0) ? cam_vel.y / (speed + 0.001f) : 0;
                if (any_attacking && speed < 0.01f)
                {
                    for (int i = 0; i < FIGHTER_COUNT; ++i)
                    {
                        if (m_fighters[i].IsAttacking())
                        {
                            vx = m_fighters[i].facing_right ? 1.0f : -1.0f;
                            vy = 0;
                            break;
                        }
                    }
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
            int gap = 10;
            int bar_w = (w - gap * (FIGHTER_COUNT + 1)) / FIGHTER_COUNT;

            float lerp_speed = 3.0f * Time::GetDeltaTime();
            for (int i = 0; i < FIGHTER_COUNT; ++i)
            {
                if (m_hp_display[i] > m_fighters[i].hp)
                    m_hp_display[i] -= (m_hp_display[i] - m_fighters[i].hp) * lerp_speed + 0.1f;
                if (m_hp_display[i] < m_fighters[i].hp)
                    m_hp_display[i] = m_fighters[i].hp;

                float ratio = m_fighters[i].hp / MF_FIGHTER_HP;
                float delay_ratio = m_hp_display[i] / MF_FIGHTER_HP;
                int cur_w = (int)(bar_w * ratio);
                int delay_w = (int)(bar_w * delay_ratio);
                if (cur_w < 0) cur_w = 0;
                if (delay_w < 0) delay_w = 0;

                m_hp_bars[i].bar->SetSize(Vector2i(cur_w, 16));
                m_hp_bars[i].delay->SetSize(Vector2i(delay_w, 16));

                if (!m_fighters[i].IsAlive() && m_fighter_name_labels[i])
                    m_fighter_name_labels[i]->SetColor(Color(0.4f, 0.4f, 0.4f, 0.5f));
            }

            if (m_fps_label)
                m_fps_label->SetText(String::Format("FPS:%d", Time::GetFPS()));

            if (m_combo_label)
            {
                int max_combo = 0;
                for (int i = 0; i < FIGHTER_COUNT; ++i)
                    if (m_fighters[i].combo_count > max_combo) max_combo = m_fighters[i].combo_count;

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
                if (p.life <= 0) { p.active = false; continue; }
                p.vel.y += MF_GRAVITY * 0.3f * dt;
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
                if (m_slow_mo_timer <= 0) m_time_scale = 1.0f;
            }

            for (int i = 0; i < FIGHTER_COUNT; ++i)
                UpdateMuscleDeformation(m_fighters[i]);
        }

        void UpdateMuscleDeformation(MFFighter& f)
        {
            if (!f.model) return;
            if (f.IsAttacking())
            {
                MFMoveData md = MFGetMoveData(f.state);
                float t = (float)f.state_frame / (md.startup + md.active + md.recovery);
                float bulge = sinf(t * 3.14159f);

                if (f.state == MFFighterState::LightPunch || f.state == MFFighterState::HeavyPunch)
                {
                    float arm_scale = 1.0f + bulge * 0.15f;
                    if (f.bone_transforms[MF_BONE_R_ARM])
                        f.bone_transforms[MF_BONE_R_ARM]->SetLocalScale(Vector3(arm_scale, arm_scale, 1.0f));
                    if (f.bone_transforms[MF_BONE_R_FOREARM])
                        f.bone_transforms[MF_BONE_R_FOREARM]->SetLocalScale(Vector3(1.0f + bulge * 0.1f, 1.0f + bulge * 0.1f, 1.0f));
                }
                else if (f.state == MFFighterState::LightKick || f.state == MFFighterState::HeavyKick)
                {
                    float leg_scale = 1.0f + bulge * 0.12f;
                    if (f.bone_transforms[MF_BONE_R_UPLEG])
                        f.bone_transforms[MF_BONE_R_UPLEG]->SetLocalScale(Vector3(leg_scale, leg_scale, 1.0f));
                    if (f.bone_transforms[MF_BONE_R_LEG])
                        f.bone_transforms[MF_BONE_R_LEG]->SetLocalScale(Vector3(1.0f + bulge * 0.08f, 1.0f + bulge * 0.08f, 1.0f));
                }
            }
            else if (f.state == MFFighterState::Crouch)
            {
                float crouch_bulge = 1.1f;
                if (f.bone_transforms[MF_BONE_L_UPLEG])
                    f.bone_transforms[MF_BONE_L_UPLEG]->SetLocalScale(Vector3(crouch_bulge, 1.0f, crouch_bulge));
                if (f.bone_transforms[MF_BONE_R_UPLEG])
                    f.bone_transforms[MF_BONE_R_UPLEG]->SetLocalScale(Vector3(crouch_bulge, 1.0f, crouch_bulge));
            }
            else
            {
                for (int b = 0; b < MF_BONE_COUNT; ++b)
                {
                    if (f.bone_transforms[b])
                        f.bone_transforms[b]->SetLocalScale(Vector3(1, 1, 1));
                }
            }
        }

        // ─────────────── AI system ───────────────

        int FindAITarget(int self_idx)
        {
            MFFighter& self = m_fighters[self_idx];
            float r = (float)(rand() % 100) / 100.0f;

            int nearest = -1;
            float nearest_dist = 9999.0f;
            int weakest = -1;
            float weakest_hp = 9999.0f;
            Vector<int> alive_others;

            for (int i = 0; i < FIGHTER_COUNT; ++i)
            {
                if (i == self_idx) continue;
                if (!m_fighters[i].IsAlive()) continue;
                alive_others.Add(i);
                float d = fabsf(m_fighters[i].pos_x - self.pos_x);
                if (d < nearest_dist) { nearest_dist = d; nearest = i; }
                if (m_fighters[i].hp < weakest_hp) { weakest_hp = m_fighters[i].hp; weakest = i; }
            }

            if (alive_others.Size() == 0) return -1;

            if (r < 0.70f && nearest >= 0) return nearest;
            if (r < 0.90f && weakest >= 0) return weakest;
            return alive_others[rand() % alive_others.Size()];
        }

        void UpdateAI(int fighter_idx)
        {
            MFFighterAI& ai = m_ai[fighter_idx];
            MFFighter& self = m_fighters[fighter_idx];
            if (!ai.enabled) return;
            if (m_phase != MFGamePhase::Fighting) return;
            if (!self.IsAlive()) return;

            ai.out_light_p = false;
            ai.out_heavy_p = false;
            ai.out_light_k = false;
            ai.out_heavy_k = false;
            ai.out_up = false;

            if (!self.CanAct() && self.state != MFFighterState::Idle) return;

            float dt = Time::GetDeltaTime();
            ai.decision_timer -= dt;
            if (ai.decision_timer > 0) return;

            ai.out_down = false;
            ai.out_left = false;
            ai.out_right = false;
            ai.out_block = false;

            ai.target_index = FindAITarget(fighter_idx);
            if (ai.target_index < 0) return;
            self.current_target = ai.target_index;
            MFFighter& target = m_fighters[ai.target_index];

            float dist = fabsf(target.pos_x - self.pos_x);
            bool opponent_attacking = target.IsAttacking() && !target.IsInRecovery();

            if (opponent_attacking && dist < 2.5f)
            {
                float rv = (float)(rand() % 100) / 100.0f;
                if (rv < ai.block_chance * 2.5f)
                {
                    ai.out_block = true;
                    ai.decision_interval = 0.2f + (float)(rand() % 30) / 100.0f;
                    ai.decision_timer = ai.decision_interval;
                    return;
                }
            }

            if (dist > ai.attack_range)
            {
                bool go_right = target.pos_x > self.pos_x;
                if (go_right) ai.out_right = true;
                else ai.out_left = true;

                float rv = (float)(rand() % 100) / 100.0f;
                if (rv < 0.03f)
                {
                    ai.out_up = true;
                    ai.out_right = false;
                    ai.out_left = false;
                }
                ai.decision_interval = 0.1f + (float)(rand() % 20) / 100.0f;
            }
            else
            {
                float rv = (float)(rand() % 100) / 100.0f;
                float threshold = 0.0f;

                threshold += 0.30f;
                if (rv < threshold) { ai.out_light_p = true; goto done; }
                threshold += 0.25f;
                if (rv < threshold) { ai.out_light_k = true; goto done; }
                threshold += 0.15f;
                if (rv < threshold) { ai.out_heavy_p = true; goto done; }
                threshold += 0.10f;
                if (rv < threshold) { ai.out_heavy_k = true; goto done; }
                threshold += ai.block_chance;
                if (rv < threshold) { ai.out_block = true; goto done; }
                threshold += 0.05f;
                if (rv < threshold) { ai.out_up = true; goto done; }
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

        // ─────────────── Victory check ───────────────

        void CheckVictoryCondition()
        {
            int alive_count = 0;
            int last_alive = -1;
            for (int i = 0; i < FIGHTER_COUNT; ++i)
            {
                if (m_fighters[i].IsAlive()) { alive_count++; last_alive = i; }
            }
            if (alive_count == 1 && last_alive >= 0)
            {
                m_phase = MFGamePhase::Victory;
                m_phase_timer = 0;
                m_fighters[last_alive].state = MFFighterState::Victory;
                m_fighters[last_alive].SetTargetPose(MFPose_Victory(), 3.0f);
                ShowAnnouncement(String::Format("P%d WINS!", last_alive + 1), 3.0f);
            }
            else if (alive_count == 0)
            {
                m_phase = MFGamePhase::Victory;
                m_phase_timer = 0;
                ShowAnnouncement("DRAW!", 3.0f);
            }
        }

        // ─────────────── Game flow ───────────────

        void UpdateGameFlow()
        {
            float dt = Time::GetDeltaTime();
            m_phase_timer += dt;

            switch (m_phase)
            {
                case MFGamePhase::Intro:
                    if (m_phase_timer > 1.5f)
                    {
                        m_phase = MFGamePhase::FightAnnounce;
                        m_phase_timer = 0;
                        ShowAnnouncement("FIGHT!", 0.8f);
                    }
                    break;

                case MFGamePhase::FightAnnounce:
                    if (m_phase_timer > 0.8f)
                    {
                        m_phase = MFGamePhase::Fighting;
                        m_phase_timer = 0;
                    }
                    break;

                case MFGamePhase::Fighting:
                    break;

                case MFGamePhase::KO:
                    break;

                case MFGamePhase::Victory:
                    if (m_phase_timer > 4.0f)
                        StartNewMatch();
                    break;
            }
        }

        void StartNewMatch()
        {
            m_time_scale = 1.0f;
            m_slow_mo_timer = 0;
            ResetFighters();
            m_phase = MFGamePhase::Intro;
            m_phase_timer = 0;
            ShowAnnouncement("READY", 1.5f);
        }

        void ResetFighters()
        {
            float start_x[FIGHTER_COUNT] = { -3.5f, 3.5f, -1.5f, 1.5f };
            bool start_facing[FIGHTER_COUNT] = { true, false, true, false };

            for (int i = 0; i < FIGHTER_COUNT; ++i)
            {
                m_fighters[i].pos_x = start_x[i];
                m_fighters[i].pos_y = 0;
                m_fighters[i].vel_x = 0;
                m_fighters[i].vel_y = 0;
                m_fighters[i].hp = MF_FIGHTER_HP;
                m_fighters[i].state = MFFighterState::Idle;
                m_fighters[i].state_frame = 0;
                m_fighters[i].freeze_frames = 0;
                m_fighters[i].facing_right = start_facing[i];
                m_fighters[i].combo_count = 0;
                m_fighters[i].combo_timer = 0;
                m_fighters[i].current_target = -1;
                m_fighters[i].SetTargetPose(MFPose_Idle(), 5.0f);
                m_fighters[i].UpdatePosition();
                m_hp_display[i] = MF_FIGHTER_HP;

                if (m_fighter_name_labels[i])
                {
                    Color name_colors[FIGHTER_COUNT] = {
                        Color(0.5f, 0.7f, 1.0f, 1),
                        Color(1.0f, 0.5f, 0.5f, 1),
                        Color(0.5f, 1.0f, 0.6f, 1),
                        Color(1.0f, 0.9f, 0.4f, 1),
                    };
                    m_fighter_name_labels[i]->SetColor(name_colors[i]);
                }
            }
        }

        // ─────────────── Main update ───────────────

        void Update()
        {
            UpdateGameFlow();
            UpdateAnnouncement(Time::GetDeltaTime());

            if (m_phase == MFGamePhase::Fighting || m_phase == MFGamePhase::KO)
            {
                for (int i = 0; i < FIGHTER_COUNT; ++i)
                {
                    UpdateAI(i);
                    MFFighterAI& ai = m_ai[i];
                    ProcessFighterInput(m_fighters[i],
                        ai.out_up, ai.out_down, ai.out_left, ai.out_right,
                        ai.out_light_p, ai.out_heavy_p,
                        ai.out_light_k, ai.out_heavy_k, ai.out_block);
                }

                for (int i = 0; i < FIGHTER_COUNT; ++i)
                {
                    UpdateFighterState(m_fighters[i], i);
                    UpdateStun(m_fighters[i]);
                }
                CheckHitDetection();
            }
            else
            {
                float dt = Time::GetDeltaTime();
                for (int i = 0; i < FIGHTER_COUNT; ++i)
                {
                    m_fighters[i].UpdatePose(dt);
                    m_fighters[i].UpdatePosition();
                }
            }

            UpdateCamera();
            UpdateUI();
            UpdateEffects();
            UpdateParticles(Time::GetDeltaTime());
        }
    };

    const char* AppMultiFightDemo::FIGHTER_NAMES[FIGHTER_COUNT] = { "P1", "P2", "P3", "P4" };
}
