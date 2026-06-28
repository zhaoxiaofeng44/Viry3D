/*
* Viry3D
* PoseSolver — converts OpenPose BODY_25 keypoint positions to bone rotations
*/

#pragma once

#include "PoseStream.h"
#include "math/Quaternion.h"
#include "math/Vector3.h"
#include "math/Mathf.h"

namespace Viry3D
{
    struct BoneSolveResult
    {
        Quaternion rotations[20];
        Vector3 hips_position;
        bool valid[20];

        BoneSolveResult()
        {
            hips_position = Vector3(0, 0, 0);
            for (int i = 0; i < 20; ++i)
            {
                rotations[i] = Quaternion::Identity();
                valid[i] = false;
            }
        }
    };

    enum SolveBoneId
    {
        SBONE_HIPS = 0,
        SBONE_SPINE,
        SBONE_SPINE1,
        SBONE_SPINE2,
        SBONE_NECK,
        SBONE_HEAD,
        SBONE_L_UPPER_ARM,
        SBONE_L_LOWER_ARM,
        SBONE_R_UPPER_ARM,
        SBONE_R_LOWER_ARM,
        SBONE_L_UPPER_LEG,
        SBONE_L_LOWER_LEG,
        SBONE_L_FOOT,
        SBONE_R_UPPER_LEG,
        SBONE_R_LOWER_LEG,
        SBONE_R_FOOT,
        SBONE_L_SHOULDER,
        SBONE_R_SHOULDER,
        SBONE_L_HAND,
        SBONE_R_HAND,
        SBONE_COUNT
    };

    static inline Vector3 CrossProduct(const Vector3& a, const Vector3& b)
    {
        return Vector3(
            a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x);
    }

    class PoseSolver
    {
    public:
        float confidence_threshold;
        float model_height;

        PoseSolver()
            : confidence_threshold(0.3f)
            , model_height(1.6f)
        {
            InitReferenceDirs();
        }

        BoneSolveResult Solve(const PoseFrame& frame) const
        {
            BoneSolveResult result;

            if (frame.keypoints[POSE_MID_HIP].confidence < confidence_threshold)
                return result;

            Vector3 kp[POSE_KEYPOINT_COUNT];
            float conf[POSE_KEYPOINT_COUNT];
            NormalizeKeypoints(frame, kp, conf);

            result.hips_position = kp[POSE_MID_HIP];

            Vector3 hip_center = kp[POSE_MID_HIP];
            Vector3 neck = kp[POSE_NECK];
            Vector3 l_shoulder = kp[POSE_L_SHOULDER];
            Vector3 r_shoulder = kp[POSE_R_SHOULDER];
            Vector3 l_hip = kp[POSE_L_HIP];
            Vector3 r_hip = kp[POSE_R_HIP];

            Vector3 spine_dir = SafeNormalize(neck - hip_center);
            Vector3 shoulder_right = SafeNormalize(r_shoulder - l_shoulder);
            Vector3 hip_right = SafeNormalize(r_hip - l_hip);

            Vector3 body_forward = Vector3::Normalize(CrossProduct(Vector3(0, 1, 0), hip_right));
            if (body_forward.z > 0) body_forward = body_forward * -1.0f;

            SolveHips(result, spine_dir, hip_right, body_forward, conf);
            SolveSpine(result, spine_dir, shoulder_right, conf);
            SolveHead(result, kp, conf);
            SolveArm(result, kp, conf, true);
            SolveArm(result, kp, conf, false);
            SolveLeg(result, kp, conf, true);
            SolveLeg(result, kp, conf, false);

            return result;
        }

        static const char* GetBoneName(int solve_bone_id)
        {
            static const char* names[SBONE_COUNT] = {
                "Character1_Hips",
                "Character1_Spine",
                "Character1_Spine1",
                "Character1_Spine2",
                "Character1_Neck",
                "Character1_Head",
                "Character1_LeftArm",
                "Character1_LeftForeArm",
                "Character1_RightArm",
                "Character1_RightForeArm",
                "Character1_LeftUpLeg",
                "Character1_LeftLeg",
                "Character1_LeftFoot",
                "Character1_RightUpLeg",
                "Character1_RightLeg",
                "Character1_RightFoot",
                "Character1_LeftShoulder",
                "Character1_RightShoulder",
                "Character1_LeftHand",
                "Character1_RightHand",
            };
            if (solve_bone_id >= 0 && solve_bone_id < SBONE_COUNT)
                return names[solve_bone_id];
            return "";
        }

    private:
        Vector3 m_ref_dirs[SBONE_COUNT];

        void InitReferenceDirs()
        {
            m_ref_dirs[SBONE_HIPS] = Vector3(0, 1, 0);
            m_ref_dirs[SBONE_SPINE] = Vector3(0, 1, 0);
            m_ref_dirs[SBONE_SPINE1] = Vector3(0, 1, 0);
            m_ref_dirs[SBONE_SPINE2] = Vector3(0, 1, 0);
            m_ref_dirs[SBONE_NECK] = Vector3(0, 1, 0);
            m_ref_dirs[SBONE_HEAD] = Vector3(0, 1, 0);
            m_ref_dirs[SBONE_L_UPPER_ARM] = Vector3(1, 0, 0);
            m_ref_dirs[SBONE_L_LOWER_ARM] = Vector3(1, 0, 0);
            m_ref_dirs[SBONE_R_UPPER_ARM] = Vector3(-1, 0, 0);
            m_ref_dirs[SBONE_R_LOWER_ARM] = Vector3(-1, 0, 0);
            m_ref_dirs[SBONE_L_UPPER_LEG] = Vector3(0, -1, 0);
            m_ref_dirs[SBONE_L_LOWER_LEG] = Vector3(0, -1, 0);
            m_ref_dirs[SBONE_L_FOOT] = Vector3(0, 0, -1);
            m_ref_dirs[SBONE_R_UPPER_LEG] = Vector3(0, -1, 0);
            m_ref_dirs[SBONE_R_LOWER_LEG] = Vector3(0, -1, 0);
            m_ref_dirs[SBONE_R_FOOT] = Vector3(0, 0, -1);
            m_ref_dirs[SBONE_L_SHOULDER] = Vector3(1, 0, 0);
            m_ref_dirs[SBONE_R_SHOULDER] = Vector3(-1, 0, 0);
            m_ref_dirs[SBONE_L_HAND] = Vector3(1, 0, 0);
            m_ref_dirs[SBONE_R_HAND] = Vector3(-1, 0, 0);
        }

        void NormalizeKeypoints(const PoseFrame& frame, Vector3* out_pos, float* out_conf) const
        {
            for (int i = 0; i < POSE_KEYPOINT_COUNT; ++i)
            {
                out_pos[i] = frame.keypoints[i].position;
                out_conf[i] = frame.keypoints[i].confidence;
            }

            Vector3 hip = out_pos[POSE_MID_HIP];

            float body_h = 0;
            if (out_conf[POSE_NECK] > confidence_threshold)
                body_h = (out_pos[POSE_NECK] - hip).Magnitude();
            if (body_h < 0.01f) body_h = 1.0f;

            float scale = (model_height * 0.55f) / body_h;

            for (int i = 0; i < POSE_KEYPOINT_COUNT; ++i)
            {
                Vector3 p = out_pos[i] - hip;
                p.y = -p.y;
                p = p * scale;
                out_pos[i] = p;
            }
            out_pos[POSE_MID_HIP] = Vector3(0, 0, 0);
        }

        static Vector3 SafeNormalize(const Vector3& v)
        {
            float mag = v.Magnitude();
            if (mag < 0.0001f) return Vector3(0, 1, 0);
            return v * (1.0f / mag);
        }

        Quaternion DirToRotation(int bone_id, const Vector3& actual_dir) const
        {
            Vector3 ref = m_ref_dirs[bone_id];
            return Quaternion::FromToRotation(ref, actual_dir);
        }

        void SolveHips(BoneSolveResult& result, const Vector3& spine_dir,
                       const Vector3& hip_right, const Vector3& body_forward,
                       const float* conf) const
        {
            if (conf[POSE_L_HIP] > confidence_threshold &&
                conf[POSE_R_HIP] > confidence_threshold)
            {
                Vector3 up = SafeNormalize(spine_dir);
                Vector3 fwd = SafeNormalize(body_forward);
                Vector3 right = Vector3::Normalize(CrossProduct(up, fwd));
                fwd = Vector3::Normalize(CrossProduct(right, up));

                Quaternion hip_rot = Quaternion::LookRotation(fwd, up);
                Quaternion ref_rot = Quaternion::LookRotation(Vector3(0, 0, -1), Vector3(0, 1, 0));
                result.rotations[SBONE_HIPS] = Quaternion::Inverse(ref_rot) * hip_rot;
                result.valid[SBONE_HIPS] = true;
            }
        }

        void SolveSpine(BoneSolveResult& result, const Vector3& spine_dir,
                        const Vector3& shoulder_right, const float* conf) const
        {
            if (conf[POSE_NECK] < confidence_threshold ||
                conf[POSE_MID_HIP] < confidence_threshold)
                return;

            Quaternion spine_rot = DirToRotation(SBONE_SPINE, spine_dir);

            result.rotations[SBONE_SPINE] = Quaternion::SLerp(Quaternion::Identity(), spine_rot, 0.33f);
            result.valid[SBONE_SPINE] = true;

            result.rotations[SBONE_SPINE1] = Quaternion::SLerp(Quaternion::Identity(), spine_rot, 0.33f);
            result.valid[SBONE_SPINE1] = true;

            result.rotations[SBONE_SPINE2] = Quaternion::SLerp(Quaternion::Identity(), spine_rot, 0.34f);
            result.valid[SBONE_SPINE2] = true;

            result.rotations[SBONE_NECK] = Quaternion::Identity();
            result.valid[SBONE_NECK] = true;
        }

        void SolveHead(BoneSolveResult& result, const Vector3* kp, const float* conf) const
        {
            if (conf[POSE_NOSE] < confidence_threshold ||
                conf[POSE_NECK] < confidence_threshold)
                return;

            Vector3 head_dir = SafeNormalize(kp[POSE_NOSE] - kp[POSE_NECK]);
            result.rotations[SBONE_HEAD] = DirToRotation(SBONE_HEAD, head_dir);
            result.valid[SBONE_HEAD] = true;
        }

        void SolveArm(BoneSolveResult& result, const Vector3* kp, const float* conf, bool left) const
        {
            int shoulder_kp = left ? POSE_L_SHOULDER : POSE_R_SHOULDER;
            int elbow_kp = left ? POSE_L_ELBOW : POSE_R_ELBOW;
            int wrist_kp = left ? POSE_L_WRIST : POSE_R_WRIST;
            int upper_bone = left ? SBONE_L_UPPER_ARM : SBONE_R_UPPER_ARM;
            int lower_bone = left ? SBONE_L_LOWER_ARM : SBONE_R_LOWER_ARM;

            if (conf[shoulder_kp] > confidence_threshold &&
                conf[elbow_kp] > confidence_threshold)
            {
                Vector3 upper_dir = SafeNormalize(kp[elbow_kp] - kp[shoulder_kp]);
                result.rotations[upper_bone] = DirToRotation(upper_bone, upper_dir);
                result.valid[upper_bone] = true;
            }

            if (conf[elbow_kp] > confidence_threshold &&
                conf[wrist_kp] > confidence_threshold)
            {
                Vector3 lower_dir = SafeNormalize(kp[wrist_kp] - kp[elbow_kp]);
                result.rotations[lower_bone] = DirToRotation(lower_bone, lower_dir);
                result.valid[lower_bone] = true;
            }
        }

        void SolveLeg(BoneSolveResult& result, const Vector3* kp, const float* conf, bool left) const
        {
            int hip_kp = left ? POSE_L_HIP : POSE_R_HIP;
            int knee_kp = left ? POSE_L_KNEE : POSE_R_KNEE;
            int ankle_kp = left ? POSE_L_ANKLE : POSE_R_ANKLE;
            int upper_bone = left ? SBONE_L_UPPER_LEG : SBONE_R_UPPER_LEG;
            int lower_bone = left ? SBONE_L_LOWER_LEG : SBONE_R_LOWER_LEG;

            if (conf[hip_kp] > confidence_threshold &&
                conf[knee_kp] > confidence_threshold)
            {
                Vector3 upper_dir = SafeNormalize(kp[knee_kp] - kp[hip_kp]);
                result.rotations[upper_bone] = DirToRotation(upper_bone, upper_dir);
                result.valid[upper_bone] = true;
            }

            if (conf[knee_kp] > confidence_threshold &&
                conf[ankle_kp] > confidence_threshold)
            {
                Vector3 lower_dir = SafeNormalize(kp[ankle_kp] - kp[knee_kp]);
                result.rotations[lower_bone] = DirToRotation(lower_bone, lower_dir);
                result.valid[lower_bone] = true;
            }
        }
    };
}
