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
#include "math/Quaternion.h"
#include "math/Mathf.h"
#include "time/Time.h"
#include "physics/PhysicsWorld.h"

namespace Viry3D
{
	//	Spring-arm orbit follow camera with wall collision.
	//	When lock_target is set, the arm swings behind the player facing the target.
	class CameraFollow : public Component
	{
	public:
		WeakRef<Transform> target;
		WeakRef<Transform> lock_target;
		float distance = 4.5f;
		float height = 1.5f;
		float follow_speed = 12.0f;
		float yaw = 0;                 // degrees, free-look orbit angle
		float pitch = 15.0f;           // degrees
		float min_pitch = -10.0f;
		float max_pitch = 50.0f;
		float collision_radius = 0.2f;
		uint32_t collision_mask = 0xffffffff;

		virtual void LateUpdate() override
		{
			auto t = target.lock();
			if (!t)
			{
				return;
			}

			float dt = Time::GetDeltaTime();
			Vector3 target_pos = t->GetPosition() + Vector3(0, height, 0);

			float yaw_rad = yaw * Mathf::Deg2Rad;
			float pitch_rad = Mathf::Clamp(pitch, min_pitch, max_pitch) * Mathf::Deg2Rad;

			//	lock-on: orbit behind the player, opposite the locked target
			auto lock = lock_target.lock();
			if (lock)
			{
				Vector3 to_enemy = lock->GetPosition() - t->GetPosition();
				to_enemy.y = 0;
				if (to_enemy.SqrMagnitude() > 0.001f)
				{
					yaw_rad = atan2f(-to_enemy.x, -to_enemy.z);
				}
			}

			Vector3 offset(
				sinf(yaw_rad) * cosf(pitch_rad),
				sinf(pitch_rad),
				cosf(yaw_rad) * cosf(pitch_rad));
			offset = offset * -distance;

			Vector3 desired = target_pos + offset;

			//	pull the camera in when geometry is between it and the target
			if (PhysicsWorld::Instance())
			{
				RaycastHit hit;
				if (PhysicsWorld::Instance()->SphereCast(target_pos, desired, collision_radius, collision_mask, hit))
				{
					float max_len = Mathf::Max(hit.distance * (desired - target_pos).Magnitude() - 0.1f, 0.3f);
					desired = target_pos + offset.Normalized() * max_len;
				}
			}

			auto transform = this->GetTransform();
			float param = expf(-follow_speed * dt);
			Vector3 pos = Vector3::Lerp(desired, transform->GetPosition(), param);
			transform->SetPosition(pos);

			Vector3 look_pos = target_pos;
			if (lock)
			{
				//	frame both the player and the locked target
				look_pos = Vector3::Lerp(target_pos, lock->GetPosition() + Vector3(0, height * 0.7f, 0), 0.35f);
			}

			Vector3 forward = look_pos - pos;
			if (forward.SqrMagnitude() > 0.0001f)
			{
				transform->SetRotation(Quaternion::LookRotation(forward.Normalized(), Vector3(0, 1, 0)));
			}
		}
	};
}
