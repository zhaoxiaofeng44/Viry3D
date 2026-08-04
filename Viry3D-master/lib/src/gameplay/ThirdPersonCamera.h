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
#include "Input.h"
#include "math/Vector3.h"
#include "math/Quaternion.h"
#include "math/Mathf.h"
#include "time/Time.h"
#include "physics/PhysicsWorld.h"

namespace Viry3D
{
	//	Third-person orbit camera with full user control:
	//	- right mouse drag or arrow keys orbit yaw/pitch
	//	- mouse wheel zooms the spring arm
	//	- spring-arm collision pulls the camera in front of walls
	//	- lock_target swings the yaw to keep the locked enemy in frame
	//	- free_fly detaches from the target for scene inspection
	//	  (WASD + Q/E move, mouse drag looks, LeftShift boosts)
	//	Positive pitch places the camera ABOVE the aim point, looking down.
	class ThirdPersonCamera : public Component
	{
	public:
		WeakRef<Transform> target;
		WeakRef<Transform> lock_target;

		//	orbit params
		float distance = 4.5f;
		float aim_height = 1.6f;         // aim point above the target origin
		float yaw = 0;                   // degrees
		float pitch = 12.0f;             // degrees, + = camera above the aim point
		float min_pitch = -30.0f;
		float max_pitch = 70.0f;
		float min_distance = 2.0f;
		float max_distance = 10.0f;
		float orbit_speed = 100.0f;      // deg/sec for arrow keys
		float mouse_sensitivity = 0.25f; // deg per pixel
		float zoom_speed = 0.5f;         // meters per scroll notch
		float follow_speed = 12.0f;      // position damping
		float lock_swing_speed = 10.0f;  // lock-on yaw swing damping
		float collision_radius = 0.2f;
		uint32_t collision_mask = 0xffffffff;

		//	free-fly params
		bool free_fly = false;
		float fly_speed = 6.0f;
		float fly_boost = 3.0f;

		void SetFreeFly(bool enable)
		{
			if (enable && !free_fly)
			{
				//	keep the current view direction when detaching
				Vector3 euler = this->GetTransform()->GetRotation().ToEulerAngles();
				m_fly_pitch = euler.x;
				m_fly_yaw = euler.y;
			}

			free_fly = enable;
		}

		virtual void LateUpdate() override
		{
			float dt = Time::GetDeltaTime();

			if (free_fly)
			{
				this->UpdateFreeFly(dt);
				return;
			}

			auto t = target.lock();
			if (!t)
			{
				return;
			}

			this->UpdateOrbitInput(dt);

			Vector3 aim_pos = t->GetPosition() + Vector3(0, aim_height, 0);

			//	lock-on: swing the yaw behind the player, facing the locked target
			auto lock = lock_target.lock();
			if (lock)
			{
				Vector3 to_enemy = lock->GetPosition() - t->GetPosition();
				to_enemy.y = 0;
				if (to_enemy.SqrMagnitude() > 0.001f)
				{
					float target_yaw = atan2f(-to_enemy.x, -to_enemy.z) * Mathf::Rad2Deg;
					yaw = LerpAngle(yaw, target_yaw, 1.0f - expf(-lock_swing_speed * dt));
				}
			}

			float yaw_rad = yaw * Mathf::Deg2Rad;
			float pitch_rad = Mathf::Clamp(pitch, min_pitch, max_pitch) * Mathf::Deg2Rad;

			//	positive pitch lifts the camera above the aim point
			Vector3 offset(
				sinf(yaw_rad) * cosf(pitch_rad),
				sinf(pitch_rad),
				cosf(yaw_rad) * cosf(pitch_rad));
			offset = offset * -distance;

			Vector3 desired = aim_pos + offset;

			//	pull the camera in when geometry is between it and the aim point
			if (PhysicsWorld::Instance())
			{
				RaycastHit hit;
				if (PhysicsWorld::Instance()->SphereCast(aim_pos, desired, collision_radius, collision_mask, hit))
				{
					float max_len = Mathf::Max(hit.distance * (desired - aim_pos).Magnitude() - 0.1f, 0.3f);
					desired = aim_pos + offset.Normalized() * max_len;
				}
			}

			auto transform = this->GetTransform();
			float param = expf(-follow_speed * dt);
			transform->SetPosition(Vector3::Lerp(desired, transform->GetPosition(), param));

			Vector3 look_pos = aim_pos;
			if (lock)
			{
				//	frame both the player and the locked target
				look_pos = Vector3::Lerp(aim_pos, lock->GetPosition() + Vector3(0, aim_height * 0.7f, 0), 0.35f);
			}

			Vector3 forward = look_pos - transform->GetPosition();
			if (forward.SqrMagnitude() > 0.0001f)
			{
				transform->SetRotation(Quaternion::LookRotation(forward.Normalized(), Vector3(0, 1, 0)));
			}
		}

	private:
		void UpdateOrbitInput(float dt)
		{
			//	arrow keys orbit (right/down match the mouse-drag direction)
			if (Input::GetKey(KeyCode::LeftArrow))
			{
				yaw += orbit_speed * dt;
			}
			if (Input::GetKey(KeyCode::RightArrow))
			{
				yaw -= orbit_speed * dt;
			}
			if (Input::GetKey(KeyCode::UpArrow))
			{
				pitch += orbit_speed * dt;
			}
			if (Input::GetKey(KeyCode::DownArrow))
			{
				pitch -= orbit_speed * dt;
			}

			//	right mouse drag orbits: drag right swings the camera right,
			//	drag down lowers the camera
			const Vector3& mouse = Input::GetMousePosition();
			bool drag = Input::GetMouseButton(1);
			if (drag && m_dragging)
			{
				yaw -= (mouse.x - m_prev_mouse_x) * mouse_sensitivity;
				pitch -= (mouse.y - m_prev_mouse_y) * mouse_sensitivity;
			}
			m_dragging = drag;
			m_prev_mouse_x = mouse.x;
			m_prev_mouse_y = mouse.y;

			pitch = Mathf::Clamp(pitch, min_pitch, max_pitch);

			//	mouse wheel zooms the spring arm
			float scroll = Input::GetMouseScrollWheel();
			if (scroll != 0)
			{
				distance = Mathf::Clamp(distance - scroll * zoom_speed, min_distance, max_distance);
			}
		}

		void UpdateFreeFly(float dt)
		{
			//	mouse drag looks around (first-person convention)
			const Vector3& mouse = Input::GetMousePosition();
			bool drag = Input::GetMouseButton(0) || Input::GetMouseButton(1);
			if (drag && m_dragging)
			{
				m_fly_yaw += (mouse.x - m_prev_mouse_x) * mouse_sensitivity;
				m_fly_pitch += (mouse.y - m_prev_mouse_y) * mouse_sensitivity;
				m_fly_pitch = Mathf::Clamp(m_fly_pitch, -89.0f, 89.0f);
			}
			m_dragging = drag;
			m_prev_mouse_x = mouse.x;
			m_prev_mouse_y = mouse.y;

			auto transform = this->GetTransform();
			transform->SetRotation(Quaternion::Euler(m_fly_pitch, m_fly_yaw, 0));

			float speed = fly_speed * (Input::GetKey(KeyCode::LeftShift) ? fly_boost : 1.0f);

			Vector3 move(0, 0, 0);
			if (Input::GetKey(KeyCode::W))
			{
				move = move + transform->GetForward();
			}
			if (Input::GetKey(KeyCode::S))
			{
				move = move - transform->GetForward();
			}
			if (Input::GetKey(KeyCode::D))
			{
				move = move + transform->GetRight();
			}
			if (Input::GetKey(KeyCode::A))
			{
				move = move - transform->GetRight();
			}
			if (Input::GetKey(KeyCode::E))
			{
				move = move + Vector3(0, 1, 0);
			}
			if (Input::GetKey(KeyCode::Q))
			{
				move = move - Vector3(0, 1, 0);
			}

			if (move.SqrMagnitude() > 0.0001f)
			{
				transform->SetPosition(transform->GetPosition() + move.Normalized() * speed * dt);
			}
		}

		static float LerpAngle(float from, float to, float t)
		{
			float delta = fmodf(to - from + 540.0f, 360.0f) - 180.0f;
			return from + delta * Mathf::Clamp01(t);
		}

		float m_prev_mouse_x = 0;
		float m_prev_mouse_y = 0;
		bool m_dragging = false;
		float m_fly_yaw = 0;
		float m_fly_pitch = 0;
	};
}
