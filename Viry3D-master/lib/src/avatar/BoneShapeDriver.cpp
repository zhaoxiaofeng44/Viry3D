/*
* Viry3D
* Copyright 2014-2019 by Stack - stackos@qq.com
*
* Licensed under the Apache License, Version 2.0 (the "License");
* you may not use this file except in compliance with the License.
* You may obtain a copy of the License at
*
*     http://www.apache.org/licenses/LICENSE-2.0
*
* Unless required by applicable law or agreed to in writing, software
* distributed under the License is distributed on an "AS IS" BASIS,
* WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
* See the License for the specific language governing permissions and
* limitations under the License.
*/

#include "BoneShapeDriver.h"
#include "Debug.h"
#include "Engine.h"
#include "GameObject.h"
#include "math/Mathf.h"

namespace Viry3D
{
    // A category value of 0.5 must reproduce the untouched rest pose, so every
    // sampled key is expressed relative to the key at the middle of the range.
    static const float NEUTRAL_CATEGORY_VALUE = 0.5f;

    static BoneShapeKey IdentityDelta()
    {
        BoneShapeKey key;
        key.position = Vector3::Zero();
        key.rotation = Vector3::Zero();
        key.scale = Vector3::One();
        return key;
    }

    static float SafeRatio(float value, float neutral)
    {
        // Table scale channels are occasionally 0 for unused axes; treating those
        // as a ratio of 1 keeps the bone at its rest scale.
        if (neutral > -0.0001f && neutral < 0.0001f)
        {
            return 1.0f;
        }
        return value / neutral;
    }

    BoneShapeDriver::BoneShapeDriver()
    {
    }

    BoneShapeDriver::~BoneShapeDriver()
    {
    }

    bool BoneShapeDriver::Load(
        BoneShapeSection section,
        const Ref<Transform>& bones_root,
        const String& source_bone_names_path,
        const String& target_bone_names_path,
        const String& category_map_path,
        const String& keyframe_path,
        const String& category_names_path)
    {
        m_section = section;
        m_loaded = false;

        if (!bones_root)
        {
            Log("bone shape driver needs a bones root");
            return false;
        }

        const String& data_path = Engine::Instance()->GetDataPath();
        if (!m_table.Load(data_path + "/" + source_bone_names_path,
                          data_path + "/" + target_bone_names_path,
                          data_path + "/" + category_map_path,
                          data_path + "/" + keyframe_path,
                          data_path + "/" + category_names_path))
        {
            return false;
        }

        m_source_deltas.Resize(m_table.GetSourceBoneCount(), IdentityDelta());
        m_target_deltas.Resize(m_table.GetTargetBoneCount(), IdentityDelta());

        // Category ids are dense and zero-based in every shipped table, so the
        // value array can be indexed directly by id.
        int max_category_id = -1;
        for (int i = 0; i < m_table.GetCategoryCount(); ++i)
        {
            if (m_table.HasCategory(i))
            {
                max_category_id = i;
            }
        }
        m_category_values.Resize(max_category_id + 1, NEUTRAL_CATEGORY_VALUE);

        this->BindTargetBones(bones_root);

        m_loaded = true;
        m_dirty = true;
        return true;
    }

    // Transform::Find only matches direct children by slash-path, but the
    // shape tables list bones by flat name anywhere under the root, so a
    // recursive walk is needed.
    static Ref<Transform> FindBoneRecursive(const Ref<Transform>& t, const String& name)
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
            auto found = FindBoneRecursive(t->GetChild(i), name);
            if (found)
            {
                return found;
            }
        }
        return Ref<Transform>();
    }

    void BoneShapeDriver::BindTargetBones(const Ref<Transform>& bones_root)
    {
        const Vector<String>& names = m_table.GetTargetBoneNames();

        m_target_bones.Resize(names.Size());
        m_rest_positions.Resize(names.Size(), Vector3::Zero());
        m_rest_rotations.Resize(names.Size(), Quaternion::Identity());
        m_rest_scales.Resize(names.Size(), Vector3::One());
        m_missing_bone_names.Clear();
        m_bound_bone_count = 0;

        for (int i = 0; i < names.Size(); ++i)
        {
            Ref<Transform> bone = names[i] == bones_root->GetName()
                ? bones_root
                : FindBoneRecursive(bones_root, names[i]);

            if (!bone)
            {
                m_missing_bone_names.Add(names[i]);
                continue;
            }

            m_target_bones[i] = bone;
            m_rest_positions[i] = bone->GetLocalPosition();
            m_rest_rotations[i] = bone->GetLocalRotation();
            m_rest_scales[i] = bone->GetLocalScale();
            ++m_bound_bone_count;
        }

        if (m_missing_bone_names.Size() > 0)
        {
            Log("bone shape driver bound %d/%d bones, %d missing (first: %s)",
                m_bound_bone_count, names.Size(), m_missing_bone_names.Size(),
                m_missing_bone_names[0].CString());
        }
    }

    float BoneShapeDriver::GetCategoryValue(int category_id) const
    {
        if (category_id < 0 || category_id >= m_category_values.Size())
        {
            return NEUTRAL_CATEGORY_VALUE;
        }
        return m_category_values[category_id];
    }

    void BoneShapeDriver::SetCategoryValue(int category_id, float value)
    {
        if (category_id < 0 || category_id >= m_category_values.Size())
        {
            return;
        }

        m_category_values[category_id] = Mathf::Clamp01(value);
        m_dirty = true;
    }

    void BoneShapeDriver::SetAllCategoryValues(float value)
    {
        float clamped = Mathf::Clamp01(value);
        for (int i = 0; i < m_category_values.Size(); ++i)
        {
            m_category_values[i] = clamped;
        }
        m_dirty = true;
    }

    Vector<float> BoneShapeDriver::SavePreset() const
    {
        return m_category_values;
    }

    bool BoneShapeDriver::LoadPreset(const Vector<float>& values)
    {
        if (values.Size() != m_category_values.Size())
        {
            Log("bone shape preset has %d values, expected %d",
                values.Size(), m_category_values.Size());
            return false;
        }

        for (int i = 0; i < values.Size(); ++i)
        {
            m_category_values[i] = Mathf::Clamp01(values[i]);
        }
        m_dirty = true;
        return true;
    }

    void BoneShapeDriver::EvaluateSourceDeltas()
    {
        for (int i = 0; i < m_source_deltas.Size(); ++i)
        {
            m_source_deltas[i] = IdentityDelta();
        }

        BoneShapeKey sampled;
        BoneShapeKey neutral;

        for (int category_id = 0; category_id < m_category_values.Size(); ++category_id)
        {
            const Vector<BoneShapeCategoryEntry>& entries = m_table.GetCategoryEntries(category_id);
            if (entries.Size() == 0)
            {
                continue;
            }

            float value = m_category_values[category_id];

            for (int e = 0; e < entries.Size(); ++e)
            {
                const BoneShapeCategoryEntry& entry = entries[e];
                if (entry.source_bone_index < 0 || entry.source_bone_index >= m_source_deltas.Size())
                {
                    continue;
                }

                if (!m_table.SampleBone(entry.source_bone_name, value, &sampled) ||
                    !m_table.SampleBone(entry.source_bone_name, NEUTRAL_CATEGORY_VALUE, &neutral))
                {
                    continue;
                }

                BoneShapeKey& delta = m_source_deltas[entry.source_bone_index];

                // Only channels the category owns are written, which is what
                // lets several categories share one bone without fighting.
                if (entry.axis_mask[0]) delta.position.x = sampled.position.x - neutral.position.x;
                if (entry.axis_mask[1]) delta.position.y = sampled.position.y - neutral.position.y;
                if (entry.axis_mask[2]) delta.position.z = sampled.position.z - neutral.position.z;

                if (entry.axis_mask[3]) delta.rotation.x = sampled.rotation.x - neutral.rotation.x;
                if (entry.axis_mask[4]) delta.rotation.y = sampled.rotation.y - neutral.rotation.y;
                if (entry.axis_mask[5]) delta.rotation.z = sampled.rotation.z - neutral.rotation.z;

                if (entry.axis_mask[6]) delta.scale.x = SafeRatio(sampled.scale.x, neutral.scale.x);
                if (entry.axis_mask[7]) delta.scale.y = SafeRatio(sampled.scale.y, neutral.scale.y);
                if (entry.axis_mask[8]) delta.scale.z = SafeRatio(sampled.scale.z, neutral.scale.z);
            }
        }
    }

    void BoneShapeDriver::Apply()
    {
        if (!m_loaded)
        {
            return;
        }

        this->EvaluateSourceDeltas();

        for (int i = 0; i < m_target_deltas.Size(); ++i)
        {
            m_target_deltas[i] = IdentityDelta();
        }
        BoneShapeRules::Compose(m_section, m_source_deltas, m_target_deltas);

        for (int i = 0; i < m_target_bones.Size(); ++i)
        {
            Ref<Transform> bone = m_target_bones[i].lock();
            if (!bone)
            {
                continue;
            }

            const BoneShapeKey& delta = m_target_deltas[i];

            // Scale composes component-wise; Vector3::operator* is the cross
            // product in this engine, so do not use it here.
            const Vector3& rest_scale = m_rest_scales[i];
            bone->SetLocalPosition(m_rest_positions[i] + delta.position / m_position_divisor);
            bone->SetLocalRotation(m_rest_rotations[i] * Quaternion::Euler(delta.rotation));
            bone->SetLocalScale(Vector3(rest_scale.x * delta.scale.x,
                                        rest_scale.y * delta.scale.y,
                                        rest_scale.z * delta.scale.z));
        }

        m_dirty = false;
    }

    void BoneShapeDriver::Start()
    {
        if (m_loaded && m_dirty)
        {
            this->Apply();
        }
    }

    void BoneShapeDriver::LateUpdate()
    {
        // Applied after animation so shape edits win over the sampled pose.
        if (m_loaded && m_dirty)
        {
            this->Apply();
        }
    }
}
