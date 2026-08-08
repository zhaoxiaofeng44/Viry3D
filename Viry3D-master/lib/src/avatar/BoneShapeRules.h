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

#include "BoneShapeTable.h"

namespace Viry3D
{
    // Head and body use different composition formulas, so the section a table
    // belongs to decides which rule set runs.
    enum class BoneShapeSection
    {
        Head,
        Body,
    };

    // Combines source-bone deltas into target-bone deltas. The bodies are
    // generated from the original AvatarBoneInfo.cpp by
    // tool/fbx_export/gen_bone_shape_rules.py.
    class BoneShapeRules
    {
    public:
        static void ComposeHead(const Vector<BoneShapeKey>& src, Vector<BoneShapeKey>& dst);
        static void ComposeBody(const Vector<BoneShapeKey>& src, Vector<BoneShapeKey>& dst);

        static void Compose(BoneShapeSection section,
                            const Vector<BoneShapeKey>& src,
                            Vector<BoneShapeKey>& dst)
        {
            if (section == BoneShapeSection::Head)
            {
                ComposeHead(src, dst);
            }
            else
            {
                ComposeBody(src, dst);
            }
        }
    };
}
