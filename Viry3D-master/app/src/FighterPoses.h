/*
* Viry3D Fighter Pose Library
* Procedural keyframe poses shared by the fighting demos and AppStellarDemo.
* Extracted from AppMultiFightDemo.h.
*/

#pragma once

#include "math/Quaternion.h"
#include "math/Vector3.h"

namespace Viry3D
{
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

    // ── climbing / stairs poses (stellar demo traversal) ──

    // hanging on a wall: both arms up gripping, knees bent, feet against the wall
    static MFFighterPose MFPose_ClimbHang()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.1f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(10, 0, 0);
        p.bones[MF_BONE_SPINE1] = Quaternion::Euler(5, 0, 0);
        p.bones[MF_BONE_HEAD] = Quaternion::Euler(-10, 0, 0);   // look up at grips
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 0, 150);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 25, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(0, 0, -150);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -25, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(-40, 0, 10);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-60, 0, 0);
        p.bones[MF_BONE_L_FOOT] = Quaternion::Euler(-20, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(-40, 0, -10);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-60, 0, 0);
        p.bones[MF_BONE_R_FOOT] = Quaternion::Euler(-20, 0, 0);
        return p;
    }

    // climb cycle key: left arm reaches high, right arm low, right knee raised.
    // Mirror it at runtime for the other half of the cycle.
    static MFFighterPose MFPose_ClimbReach()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.08f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(12, 0, 4);
        p.bones[MF_BONE_SPINE1] = Quaternion::Euler(6, 0, 0);
        p.bones[MF_BONE_HEAD] = Quaternion::Euler(-12, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(0, 0, 165);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 10, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(0, 0, -115);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -45, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(-25, 0, 8);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-50, 0, 0);
        p.bones[MF_BONE_L_FOOT] = Quaternion::Euler(-15, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(-55, 0, -8);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-70, 0, 0);
        p.bones[MF_BONE_R_FOOT] = Quaternion::Euler(-20, 0, 0);
        return p;
    }

    // mantle key 1: hands press down on the ledge, body still below
    static MFFighterPose MFPose_MantlePress()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.05f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(12, 0, 0);
        p.bones[MF_BONE_HEAD] = Quaternion::Euler(-15, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(-50, 0, 70);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 15, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(-50, 0, -70);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -15, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(-35, 0, 8);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-55, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(-35, 0, -8);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-55, 0, 0);
        return p;
    }

    // mantle key 2: chest over the ledge, legs trailing behind
    static MFFighterPose MFPose_MantleUp()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, 0.1f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(25, 0, 0);
        p.bones[MF_BONE_SPINE1] = Quaternion::Euler(15, 0, 0);
        p.bones[MF_BONE_HEAD] = Quaternion::Euler(-20, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(20, 0, 40);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 10, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(20, 0, -40);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -10, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(35, 0, 5);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-10, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(35, 0, -5);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-10, 0, 0);
        return p;
    }

    // stairs cycle key: high knee lift; mirror it at runtime for the other step
    static MFFighterPose MFPose_StairsStep()
    {
        MFFighterPose p;
        p.hips_offset = Vector3(0, -0.06f, 0);
        p.bones[MF_BONE_SPINE] = Quaternion::Euler(10, 0, 0);
        p.bones[MF_BONE_L_UPLEG] = Quaternion::Euler(-60, 0, 8);
        p.bones[MF_BONE_L_LEG] = Quaternion::Euler(-50, 0, 0);
        p.bones[MF_BONE_L_FOOT] = Quaternion::Euler(-15, 0, 0);
        p.bones[MF_BONE_R_UPLEG] = Quaternion::Euler(10, 0, -8);
        p.bones[MF_BONE_R_LEG] = Quaternion::Euler(-15, 0, 0);
        p.bones[MF_BONE_L_ARM] = Quaternion::Euler(-25, 0, 50);
        p.bones[MF_BONE_L_FOREARM] = Quaternion::Euler(0, 55, 0);
        p.bones[MF_BONE_R_ARM] = Quaternion::Euler(25, 0, -50);
        p.bones[MF_BONE_R_FOREARM] = Quaternion::Euler(0, -55, 0);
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
}
