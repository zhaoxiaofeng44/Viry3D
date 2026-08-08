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

#include "container/Vector.h"
#include "container/Map.h"
#include "math/Vector3.h"
#include "string/String.h"

namespace Viry3D
{
    // One keyframe of a shape-driving bone: 9 channels in table order,
    // position xyz, rotation xyz (euler degrees), scale xyz.
    struct BoneShapeKey
    {
        Vector3 position;
        Vector3 rotation;
        Vector3 scale;
    };

    enum class BoneShapeAxis
    {
        PositionX = 0,
        PositionY,
        PositionZ,
        RotationX,
        RotationY,
        RotationZ,
        ScaleX,
        ScaleY,
        ScaleZ,
        Count,
    };

    // Which channels of one source bone a category is allowed to drive.
    struct BoneShapeCategoryEntry
    {
        String source_bone_name;
        int source_bone_index = -1;
        bool axis_mask[(int) BoneShapeAxis::Count] = { false };

        bool HasPositionMask() const { return axis_mask[0] || axis_mask[1] || axis_mask[2]; }
        bool HasRotationMask() const { return axis_mask[3] || axis_mask[4] || axis_mask[5]; }
        bool HasScaleMask() const { return axis_mask[6] || axis_mask[7] || axis_mask[8]; }
    };

    // The four data tables for one section (head or body).
    class BoneShapeTable
    {
    public:
        // Reads the four tables from full filesystem paths. Path resolution is
        // left to the caller so table parsing stays independent of the engine.
        // Returns false and logs if any table is missing or malformed.
        bool Load(
            const String& source_bone_names_path,
            const String& target_bone_names_path,
            const String& category_map_path,
            const String& keyframe_path,
            const String& category_names_path);

        int GetSourceBoneCount() const { return m_source_bone_names.Size(); }
        int GetTargetBoneCount() const { return m_target_bone_names.Size(); }
        int GetKeyCount() const { return m_key_count; }

        const Vector<String>& GetSourceBoneNames() const { return m_source_bone_names; }
        const Vector<String>& GetTargetBoneNames() const { return m_target_bone_names; }
        const Vector<String>& GetCategoryNames() const { return m_category_names; }

        int GetCategoryCount() const { return m_category_entries.Size(); }
        const Vector<BoneShapeCategoryEntry>& GetCategoryEntries(int category_id) const;
        bool HasCategory(int category_id) const { return m_category_entries.Contains(category_id); }

        // Interpolated key for a source bone at t in [0, 1]. Returns false when
        // the bone has no keyframe row, which is normal for many table entries.
        bool SampleBone(const String& source_bone_name, float t, BoneShapeKey* out_key) const;

    private:
        bool LoadBoneNames(const String& path, Vector<String>& names);
        bool LoadCategoryMap(const String& path);
        bool LoadKeyframes(const String& path);
        bool LoadCategoryNames(const String& path);

    private:
        Vector<String> m_source_bone_names;
        Vector<String> m_target_bone_names;
        Vector<String> m_category_names;
        Map<int, Vector<BoneShapeCategoryEntry>> m_category_entries;
        Map<String, Vector<BoneShapeKey>> m_keyframes;
        int m_key_count = 0;
    };
}
