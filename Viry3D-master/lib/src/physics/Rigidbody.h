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

class btRigidBody;
class btCollisionShape;
class btMotionState;

namespace Viry3D
{
	//	Rigid body driven by Bullet. Gathers all Collider components on the
	//	GameObject into one (compound) shape at Start.
	class Rigidbody : public Component
	{
	public:
		enum class Mode
		{
			Dynamic,
			Kinematic,
			Static,
		};

		Rigidbody();
		virtual ~Rigidbody();

		void SetMass(float mass) { m_mass = mass; }
		float GetMass() const { return m_mass; }
		void SetFriction(float friction) { m_friction = friction; }
		void SetRestitution(float restitution) { m_restitution = restitution; }
		void SetMode(Mode mode) { m_mode = mode; }
		Mode GetMode() const { return m_mode; }
		//	collision filter mask applied to this body (bit per layer)
		void SetCollisionMask(uint32_t mask) { m_collision_mask = mask; }

		void AddImpulse(const Vector3& impulse);
		void AddForce(const Vector3& force);
		void SetVelocity(const Vector3& velocity);
		Vector3 GetVelocity() const;
		void SetAngularVelocity(const Vector3& velocity);

		btRigidBody* GetBtBody() const { return m_body; }

	protected:
		virtual void Start() override;
		virtual void FixedUpdate() override;
		virtual void LateUpdate() override;

	private:
		btRigidBody* m_body = nullptr;
		btCollisionShape* m_shape = nullptr;
		btMotionState* m_motion_state = nullptr;
		float m_mass = 1.0f;
		float m_friction = 0.6f;
		float m_restitution = 0.0f;
		uint32_t m_collision_mask = 0xffffffff;
		Mode m_mode = Mode::Dynamic;
	};
}
