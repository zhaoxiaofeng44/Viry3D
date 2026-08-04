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

#include "Component.h"
#include "math/Vector3.h"

namespace Viry3D
{
	class Transform;

	//	Sight (angle + line-of-sight raycast) and hearing (noise radius) perception
	//	with a decaying alertness meter for AI.
	class Perception : public Component
	{
	public:
		float sight_range = 12.0f;
		float sight_angle_deg = 120.0f;
		float hearing_range = 6.0f;
		float alertness_decay = 0.3f;   // per second
		uint32_t los_mask = 0xffffffff; // raycast mask for line-of-sight checks

		void SetTarget(const Ref<Transform>& target);
		bool CanSeeTarget();
		void OnNoise(const Vector3& position, float radius);
		float GetAlertness() const { return m_alertness; }
		float GetDistanceToTarget() const;

	protected:
		virtual void Update() override;

	private:
		WeakRef<Transform> m_target;
		float m_alertness = 0;
		bool m_can_see = false;
	};
}
