/*
* Viry3D
* PosePlayer — plays back a PoseSequence on a skeleton with interpolation
*/

#pragma once

#include "PoseStream.h"
#include "PoseSolver.h"
#include "Component.h"
#include "GameObject.h"
#include "Transform.h"
#include "math/Quaternion.h"
#include "Debug.h"

namespace Viry3D
{
    class PosePlayer
    {
    public:
        PosePlayer()
            : m_playing(false)
            , m_looping(true)
            , m_speed(1.0f)
            , m_time(0)
            , m_current_frame(0)
        {
        }

        void SetSequence(const PoseSequence& seq)
        {
            m_sequence = seq;
            m_time = 0;
            m_current_frame = 0;

            m_prev_result = BoneSolveResult();
            for (int i = 0; i < SBONE_COUNT; ++i)
                m_prev_result.valid[i] = false;
        }

        void SetSkeleton(const Ref<Transform>& root)
        {
            m_skeleton_root = root;

            for (int i = 0; i < SBONE_COUNT; ++i)
            {
                const char* name = PoseSolver::GetBoneName(i);
                m_bone_transforms[i] = FindBoneRecursive(root, name);
                if (m_bone_transforms[i])
                {
                    m_base_rotations[i] = m_bone_transforms[i]->GetLocalRotation();
                }
            }

            auto hips = m_bone_transforms[SBONE_HIPS];
            if (hips)
            {
                m_base_hips_position = hips->GetLocalPosition();
            }

            Log("PosePlayer: skeleton bound, found %d/%d bones", CountBound(), SBONE_COUNT);
        }

        void Play() { m_playing = true; }
        void Pause() { m_playing = false; }
        void Stop() { m_playing = false; m_time = 0; m_current_frame = 0; }
        void TogglePlay() { m_playing = !m_playing; }

        bool IsPlaying() const { return m_playing; }
        bool IsLooping() const { return m_looping; }
        void SetLooping(bool loop) { m_looping = loop; }

        float GetSpeed() const { return m_speed; }
        void SetSpeed(float speed) { m_speed = speed; }

        float GetTime() const { return m_time; }
        float GetDuration() const { return m_sequence.duration; }
        int GetCurrentFrame() const { return m_current_frame; }
        int GetTotalFrames() const { return m_sequence.frames.Size(); }

        void SetTime(float time)
        {
            if (m_sequence.frames.Size() == 0) return;
            m_time = time;
            ClampTime();
            m_current_frame = (int)(m_time * m_sequence.fps);
            if (m_current_frame >= m_sequence.frames.Size())
                m_current_frame = m_sequence.frames.Size() - 1;
        }

        void StepFrame(int delta)
        {
            if (m_sequence.frames.Size() == 0) return;
            m_current_frame += delta;
            if (m_current_frame < 0) m_current_frame = 0;
            if (m_current_frame >= m_sequence.frames.Size())
                m_current_frame = m_sequence.frames.Size() - 1;
            m_time = (float)m_current_frame / m_sequence.fps;
            m_playing = false;
            ApplyCurrentPose();
        }

        void Update(float dt)
        {
            if (m_sequence.frames.Size() == 0) return;

            if (m_playing)
            {
                m_time += dt * m_speed;
                ClampTime();
                m_current_frame = (int)(m_time * m_sequence.fps);
                if (m_current_frame >= m_sequence.frames.Size())
                    m_current_frame = m_sequence.frames.Size() - 1;
            }

            ApplyCurrentPose();
        }

    private:
        PoseSequence m_sequence;
        PoseSolver m_solver;
        Ref<Transform> m_skeleton_root;
        Ref<Transform> m_bone_transforms[SBONE_COUNT];
        Quaternion m_base_rotations[SBONE_COUNT];
        Vector3 m_base_hips_position;
        BoneSolveResult m_prev_result;

        bool m_playing;
        bool m_looping;
        float m_speed;
        float m_time;
        int m_current_frame;

        void ClampTime()
        {
            if (m_sequence.duration <= 0) return;
            if (m_time >= m_sequence.duration)
            {
                if (m_looping)
                    m_time = fmodf(m_time, m_sequence.duration);
                else
                {
                    m_time = m_sequence.duration - 0.001f;
                    m_playing = false;
                }
            }
            if (m_time < 0)
            {
                if (m_looping)
                    m_time = m_sequence.duration + fmodf(m_time, m_sequence.duration);
                else
                    m_time = 0;
            }
        }

        void ApplyCurrentPose()
        {
            int total = m_sequence.frames.Size();
            if (total == 0) return;

            int idx = m_current_frame;
            if (idx < 0) idx = 0;
            if (idx >= total) idx = total - 1;

            BoneSolveResult current = m_solver.Solve(m_sequence.frames[idx]);

            int next_idx = idx + 1;
            if (next_idx >= total)
                next_idx = m_looping ? 0 : idx;

            float frame_frac = m_time * m_sequence.fps - (float)idx;
            if (frame_frac < 0) frame_frac = 0;
            if (frame_frac > 1) frame_frac = 1;

            BoneSolveResult next_result = (next_idx != idx)
                ? m_solver.Solve(m_sequence.frames[next_idx])
                : current;

            for (int i = 0; i < SBONE_COUNT; ++i)
            {
                if (!m_bone_transforms[i]) continue;

                Quaternion rot;
                if (current.valid[i] && next_result.valid[i])
                {
                    rot = Quaternion::SLerp(current.rotations[i], next_result.rotations[i], frame_frac);
                    m_prev_result.rotations[i] = rot;
                    m_prev_result.valid[i] = true;
                }
                else if (current.valid[i])
                {
                    rot = current.rotations[i];
                    m_prev_result.rotations[i] = rot;
                    m_prev_result.valid[i] = true;
                }
                else if (m_prev_result.valid[i])
                {
                    rot = m_prev_result.rotations[i];
                }
                else
                {
                    rot = Quaternion::Identity();
                }

                m_bone_transforms[i]->SetLocalRotation(m_base_rotations[i] * rot);
            }

            if (m_bone_transforms[SBONE_HIPS])
            {
                Vector3 hips_pos = Vector3::Lerp(current.hips_position, next_result.hips_position, frame_frac);
                m_bone_transforms[SBONE_HIPS]->SetLocalPosition(m_base_hips_position + hips_pos);
            }
        }

        int CountBound() const
        {
            int count = 0;
            for (int i = 0; i < SBONE_COUNT; ++i)
                if (m_bone_transforms[i]) count++;
            return count;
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
    };
}
