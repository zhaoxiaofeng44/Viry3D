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

#include "Perception.h"
#include "Transform.h"
#include "time/Time.h"
#include "math/Mathf.h"
#include "physics/PhysicsWorld.h"

namespace Viry3D
{
	void Perception::SetTarget(const Ref<Transform>& target)
	{
		m_target = target;
	}

	float Perception::GetDistanceToTarget() const
	{
		auto target = m_target.lock();
		if (!target)
		{
			return 1e9f;
		}

		return (target->GetPosition() - this->GetTransform()->GetPosition()).Magnitude();
	}

	bool Perception::CanSeeTarget()
	{
		auto target = m_target.lock();
		if (!target)
		{
			m_can_see = false;
			return false;
		}

		auto self = this->GetTransform();
		Vector3 eye = self->GetPosition() + Vector3(0, 1.4f, 0);
		Vector3 target_pos = target->GetPosition() + Vector3(0, 1.0f, 0);
		Vector3 to_target = target_pos - eye;
		float dist = to_target.Magnitude();

		if (dist > sight_range)
		{
			m_can_see = false;
			return false;
		}

		//	angle check
		Vector3 forward = self->GetForward();
		float cos_angle = Vector3::Dot(forward, to_target / dist);
		float cos_limit = cosf(sight_angle_deg * 0.5f * Mathf::Deg2Rad);
		if (cos_angle < cos_limit)
		{
			m_can_see = false;
			return false;
		}

		//	line of sight through the physics world
		if (PhysicsWorld::Instance())
		{
			RaycastHit hit;
			if (PhysicsWorld::Instance()->Raycast(eye, target_pos, los_mask, hit))
			{
				if (hit.distance < dist - 0.5f && hit.game_object != target->GetGameObject())
				{
					m_can_see = false;
					return false;
				}
			}
		}

		m_can_see = true;
		m_alertness = Mathf::Clamp01(m_alertness + Time::GetDeltaTime() * 2.0f);
		return true;
	}

	void Perception::OnNoise(const Vector3& position, float radius)
	{
		float dist = (position - this->GetTransform()->GetPosition()).Magnitude();
		float effective = Mathf::Max(radius, hearing_range);
		if (dist <= effective)
		{
			m_alertness = Mathf::Clamp01(m_alertness + (1.0f - dist / effective));
		}
	}

	void Perception::Update()
	{
		m_alertness = Mathf::Max(m_alertness - alertness_decay * Time::GetDeltaTime(), 0.0f);
	}
}
