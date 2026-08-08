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

#pragma once

#include "BoneShapeRules.h"
#include "BoneShapeTable.h"
#include "Component.h"
#include "Transform.h"

namespace Viry3D
{
    // Drives one section of a character's shape from category values.
    //
    // Pipeline, matching the original system:
    //   category value -> keyframe interpolation -> masked source-bone deltas
    //   -> composition rules -> target bone deltas -> rest pose + delta
    //
    // Deltas are measured against each bone's neutral key so that a value of
    // 0.5 reproduces the untouched rest pose exactly.
    class BoneShapeDriver : public Component
    {
    public:
        BoneShapeDriver();
        virtual ~BoneShapeDriver();

        // Loads the four tables and binds target bones under bones_root.
        // Bone names that the skeleton lacks are skipped and reported once.
        bool Load(BoneShapeSection section,
                  const Ref<Transform>& bones_root,
                  const String& source_bone_names_path,
                  const String& target_bone_names_path,
                  const String& category_map_path,
                  const String& keyframe_path,
                  const String& category_names_path);

        const BoneShapeTable& GetTable() const { return m_table; }

        int GetCategoryCount() const { return m_table.GetCategoryCount(); }
        float GetCategoryValue(int category_id) const;

        // value is clamped to [0, 1]; 0.5 is neutral.
        void SetCategoryValue(int category_id, float value);
        void SetAllCategoryValues(float value);

        // Preset is just the category values in ascending category id order.
        Vector<float> SavePreset() const;
        bool LoadPreset(const Vector<float>& values);

        // Recomputes and writes every bound bone. Call after changing values;
        // Apply is also invoked automatically at the end of each update.
        void Apply();

        int GetBoundBoneCount() const { return m_bound_bone_count; }
        int GetMissingBoneCount() const { return m_missing_bone_names.Size(); }
        const Vector<String>& GetMissingBoneNames() const { return m_missing_bone_names; }

        // Table position values are authored in meters while the rigs keep a
        // scale-100 root, i.e. bone-local units are centimeters: deltas are
        // divided by this before being written back (same role as the Unity
        // reference driver's positionDivisor).
        void SetPositionDivisor(float divisor) { m_position_divisor = divisor; }
        float GetPositionDivisor() const { return m_position_divisor; }

    protected:
        virtual void Start();
        virtual void LateUpdate();

    private:
        void BindTargetBones(const Ref<Transform>& bones_root);
        void EvaluateSourceDeltas();

    private:
        BoneShapeSection m_section = BoneShapeSection::Head;
        BoneShapeTable m_table;

        // Category values in table order; index is the category id.
        Vector<float> m_category_values;

        // Per-bone deltas: position/rotation additive, scale multiplicative.
        Vector<BoneShapeKey> m_source_deltas;
        Vector<BoneShapeKey> m_target_deltas;

        // Rest pose captured at bind time, indexed like the target bone table.
        Vector<WeakRef<Transform>> m_target_bones;
        Vector<Vector3> m_rest_positions;
        Vector<Quaternion> m_rest_rotations;
        Vector<Vector3> m_rest_scales;

        Vector<String> m_missing_bone_names;
        int m_bound_bone_count = 0;
        float m_position_divisor = 100.0f;
        bool m_loaded = false;
        bool m_dirty = false;
    };
}
