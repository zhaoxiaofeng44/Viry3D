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

#include "CharacterController.h"
#include "Collider.h"
#include "PhysicsWorld.h"
#include "GameObject.h"
#include "Transform.h"
#include "time/Time.h"
#include "btBulletDynamicsCommon.h"
#include "BulletCollision/CollisionDispatch/btGhostObject.h"
#include "BulletCollision/CollisionShapes/btCapsuleShape.h"
#include "BulletDynamics/Character/btKinematicCharacterController.h"

namespace Viry3D
{
	CharacterController::CharacterController()
	{
	}

	CharacterController::~CharacterController()
	{
		auto* world = PhysicsWorld::Instance();
		if (world)
		{
			if (m_controller)
			{
				world->GetBtWorld()->removeAction(m_controller);
			}
			if (m_ghost)
			{
				world->GetBtWorld()->removeCollisionObject(m_ghost);
			}
		}

		if (m_controller)
		{
			delete m_controller;
			m_controller = nullptr;
		}
		if (m_ghost)
		{
			delete m_ghost;
			m_ghost = nullptr;
		}
		if (m_shape)
		{
			delete m_shape;
			m_shape = nullptr;
		}
	}

	void CharacterController::Setup(float radius, float height, float step_offset, float slope_limit_deg)
	{
		m_radius = radius;
		m_height = height;
		m_step_offset = step_offset;
		m_slope_limit_deg = slope_limit_deg;
	}

	void CharacterController::Start()
	{
		auto* world = PhysicsWorld::Instance();
		if (!world || m_ghost)
		{
			return;
		}

		auto obj = this->GetGameObject();

		m_shape = new btCapsuleShape(m_radius, m_height);

		//	the capsule origin is its center, but the game object's origin is the
		//	character's feet, so shift the ghost up by half the total capsule height
		m_ghost = new btPairCachingGhostObject();
		const auto& pos = obj->GetTransform()->GetPosition();
		float center_offset = m_height * 0.5f + m_radius;
		m_ghost->setWorldTransform(btTransform(btQuaternion(0, 0, 0, 1), btVector3(pos.x, pos.y + center_offset, pos.z)));
		m_ghost->setCollisionShape(m_shape);
		m_ghost->setCollisionFlags(btCollisionObject::CF_CHARACTER_OBJECT);

		//	character-vs-collider overlap queries resolve back to this GameObject
		Vector<Ref<Collider>> colliders = obj->GetComponents<Collider>();
		if (colliders.Size() > 0)
		{
			m_ghost->setUserPointer(colliders[0].get());
			colliders[0]->m_object = m_ghost;
		}

		int group = 1 << obj->GetLayer();
		world->GetBtWorld()->addCollisionObject(m_ghost, (short) group, (short) m_collision_mask);

		m_controller = new btKinematicCharacterController(m_ghost, m_shape, m_step_offset, btVector3(0, 1, 0));
		m_controller->setMaxSlope(btRadians(m_slope_limit_deg));
		m_controller->setGravity(world->GetBtWorld()->getGravity());
		m_controller->setJumpSpeed(6.0f);
		world->GetBtWorld()->addAction(m_controller);
	}

	void CharacterController::FixedUpdate()
	{
		if (m_controller)
		{
			m_controller->setWalkDirection(btVector3(m_velocity.x, m_velocity.y, m_velocity.z) * Time::GetDeltaTime());
		}
	}

	void CharacterController::LateUpdate()
	{
		if (m_ghost)
		{
			const btTransform& t = m_ghost->getWorldTransform();
			const btVector3& origin = t.getOrigin();
			float center_offset = m_height * 0.5f + m_radius;
			this->GetGameObject()->GetTransform()->SetPosition(Vector3(origin.x(), origin.y() - center_offset, origin.z()));
		}
	}

	void CharacterController::Move(const Vector3& velocity)
	{
		m_velocity = velocity;
	}

	void CharacterController::Jump(float speed)
	{
		if (m_controller && IsGrounded())
		{
			m_controller->setJumpSpeed(speed);
			m_controller->jump();
		}
	}

	bool CharacterController::IsGrounded() const
	{
		return m_controller && m_controller->onGround();
	}

	void CharacterController::SetGravity(const Vector3& gravity)
	{
		if (m_controller)
		{
			m_controller->setGravity(btVector3(gravity.x, gravity.y, gravity.z));
		}
	}

	void CharacterController::Teleport(const Vector3& position)
	{
		if (m_controller)
		{
			float center_offset = m_height * 0.5f + m_radius;
			m_controller->warp(btVector3(position.x, position.y + center_offset, position.z));
		}
	}
}
