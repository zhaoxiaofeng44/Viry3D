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

#include "string/String.h"
#include "container/Vector.h"
#include "math/Quaternion.h"
#include "math/Vector3.h"

namespace Viry3D
{
	//	Seam between the engine Animator and a pose library (procedural keyframe
	//	poses today, animation clips in the future). Owned by the game layer.
	class PoseProvider
	{
	public:
		virtual ~PoseProvider() { }

		virtual int GetBoneCount() const = 0;
		virtual const String& GetBoneName(int bone) const = 0;   // for layer mask matching
		//	write the pose for pose_id at normalized_time into bones/hips_offset
		virtual void SamplePose(int pose_id, float normalized_time, Quaternion* bones, Vector3& hips_offset) = 0;
		//	apply a pose to the skeleton; bone_mask null = all bones
		virtual void ApplyPose(const Quaternion* bones, const Vector3& hips_offset, const Vector<int>* bone_mask) = 0;

		static void BlendPoses(
			const Quaternion* a, const Vector3& hips_a,
			const Quaternion* b, const Vector3& hips_b,
			float t, int bone_count,
			Quaternion* out, Vector3& hips_out)
		{
			for (int i = 0; i < bone_count; ++i)
			{
				out[i] = Quaternion::SLerp(a[i], b[i], t);
			}
			hips_out = Vector3::Lerp(hips_a, hips_b, t);
		}
	};
}
