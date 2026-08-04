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

class btPairCachingGhostObject;
class btKinematicCharacterController;
class btCapsuleShape;

namespace Viry3D
{
	//	Kinematic capsule character: walk direction + jump + slope/step handling,
	//	driven by Bullet's btKinematicCharacterController on a ghost object.
	class CharacterController : public Component
	{
	public:
		CharacterController();
		virtual ~CharacterController();

		void Setup(float radius, float height, float step_offset = 0.35f, float slope_limit_deg = 50.0f);
		void SetCollisionMask(uint32_t mask) { m_collision_mask = mask; }

		//	velocity in units/second; applied each fixed step until changed
		void Move(const Vector3& velocity);
		void Jump(float speed);
		bool IsGrounded() const;
		void SetGravity(const Vector3& gravity);
		Vector3 GetVelocity() const { return m_velocity; }
		void Teleport(const Vector3& position);

	protected:
		virtual void Start() override;
		virtual void FixedUpdate() override;
		virtual void LateUpdate() override;

	private:
		btPairCachingGhostObject* m_ghost = nullptr;
		btKinematicCharacterController* m_controller = nullptr;
		btCapsuleShape* m_shape = nullptr;
		Vector3 m_velocity;
		float m_radius = 0.3f;
		float m_height = 1.2f;
		float m_step_offset = 0.35f;
		float m_slope_limit_deg = 50.0f;
		uint32_t m_collision_mask = 0xffffffff;
	};
}
