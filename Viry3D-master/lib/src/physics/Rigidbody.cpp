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

#include "Rigidbody.h"
#include "Collider.h"
#include "PhysicsWorld.h"
#include "GameObject.h"
#include "Transform.h"
#include "btBulletDynamicsCommon.h"
#include "BulletCollision/CollisionShapes/btCompoundShape.h"
#include "LinearMath/btDefaultMotionState.h"

namespace Viry3D
{
	Rigidbody::Rigidbody()
	{
	}

	Rigidbody::~Rigidbody()
	{
		auto* world = PhysicsWorld::Instance();
		if (world && m_body)
		{
			world->GetBtWorld()->removeRigidBody(m_body);
		}

		if (m_motion_state)
		{
			delete m_motion_state;
			m_motion_state = nullptr;
		}
		if (m_body)
		{
			delete m_body;
			m_body = nullptr;
		}
		if (m_shape)
		{
			delete m_shape;
			m_shape = nullptr;
		}
	}

	void Rigidbody::Start()
	{
		auto* world = PhysicsWorld::Instance();
		if (!world || m_body)
		{
			return;
		}

		auto obj = this->GetGameObject();
		Vector<Ref<Collider>> colliders = obj->GetComponents<Collider>();
		if (colliders.Size() == 0)
		{
			return;
		}

		//	build a single (compound) shape from all colliders
		bool all_triggers = true;
		if (colliders.Size() == 1 && colliders[0]->GetLocalOffset() == Vector3(0, 0, 0))
		{
			m_shape = colliders[0]->CreateShape();
			all_triggers = colliders[0]->IsTrigger();
		}
		else
		{
			auto* compound = new btCompoundShape();
			for (int i = 0; i < colliders.Size(); ++i)
			{
				btCollisionShape* shape = colliders[i]->CreateShape();
				if (shape)
				{
					const auto& offset = colliders[i]->GetLocalOffset();
					compound->addChildShape(btTransform(btQuaternion(0, 0, 0, 1), btVector3(offset.x, offset.y, offset.z)), shape);
				}
				all_triggers = all_triggers && colliders[i]->IsTrigger();
			}
			m_shape = compound;
		}

		if (!m_shape)
		{
			return;
		}

		const auto& pos = obj->GetTransform()->GetPosition();
		const auto& rot = obj->GetTransform()->GetRotation();
		btTransform start_transform(btQuaternion(rot.x, rot.y, rot.z, rot.w), btVector3(pos.x, pos.y, pos.z));
		m_motion_state = new btDefaultMotionState(start_transform);

		float mass = (m_mode == Mode::Dynamic && !all_triggers) ? m_mass : 0.0f;
		btVector3 inertia(0, 0, 0);
		if (mass > 0)
		{
			m_shape->calculateLocalInertia(mass, inertia);
		}

		btRigidBody::btRigidBodyConstructionInfo info(mass, m_motion_state, m_shape, inertia);
		info.m_friction = m_friction;
		info.m_restitution = m_restitution;
		m_body = new btRigidBody(info);

		if (m_mode == Mode::Kinematic)
		{
			m_body->setCollisionFlags(m_body->getCollisionFlags() | btCollisionObject::CF_KINEMATIC_OBJECT);
			m_body->setActivationState(DISABLE_DEACTIVATION);
		}
		if (all_triggers)
		{
			m_body->setCollisionFlags(m_body->getCollisionFlags() | btCollisionObject::CF_NO_CONTACT_RESPONSE);
		}

		//	raycast/sweep results resolve back to the first collider -> GameObject
		m_body->setUserPointer(colliders[0].get());
		for (int i = 0; i < colliders.Size(); ++i)
		{
			colliders[i]->m_object = m_body;
			if (colliders[i]->IsTrigger())
			{
				world->AddTrigger(colliders[i].get());
			}
		}

		int group = 1 << obj->GetLayer();
		world->GetBtWorld()->addRigidBody(m_body, (short) group, (short) m_collision_mask);
	}

	void Rigidbody::FixedUpdate()
	{
		if (m_body && m_mode == Mode::Kinematic)
		{
			auto obj = this->GetGameObject();
			const auto& pos = obj->GetTransform()->GetPosition();
			const auto& rot = obj->GetTransform()->GetRotation();
			btTransform t(btQuaternion(rot.x, rot.y, rot.z, rot.w), btVector3(pos.x, pos.y, pos.z));
			m_motion_state->setWorldTransform(t);
			m_body->setWorldTransform(t);
		}
	}

	void Rigidbody::LateUpdate()
	{
		if (m_body && m_mode == Mode::Dynamic)
		{
			btTransform t;
			m_motion_state->getWorldTransform(t);

			auto obj = this->GetGameObject();
			const btVector3& origin = t.getOrigin();
			btQuaternion rot = t.getRotation();
			obj->GetTransform()->SetPosition(Vector3(origin.x(), origin.y(), origin.z()));
			obj->GetTransform()->SetRotation(Quaternion(rot.x(), rot.y(), rot.z(), rot.w()));
		}
	}

	void Rigidbody::AddImpulse(const Vector3& impulse)
	{
		if (m_body)
		{
			m_body->activate(true);
			m_body->applyCentralImpulse(btVector3(impulse.x, impulse.y, impulse.z));
		}
	}

	void Rigidbody::AddForce(const Vector3& force)
	{
		if (m_body)
		{
			m_body->activate(true);
			m_body->applyCentralForce(btVector3(force.x, force.y, force.z));
		}
	}

	void Rigidbody::SetVelocity(const Vector3& velocity)
	{
		if (m_body)
		{
			m_body->activate(true);
			m_body->setLinearVelocity(btVector3(velocity.x, velocity.y, velocity.z));
		}
	}

	Vector3 Rigidbody::GetVelocity() const
	{
		if (m_body)
		{
			const btVector3& v = m_body->getLinearVelocity();
			return Vector3(v.x(), v.y(), v.z());
		}

		return Vector3(0, 0, 0);
	}

	void Rigidbody::SetAngularVelocity(const Vector3& velocity)
	{
		if (m_body)
		{
			m_body->activate(true);
			m_body->setAngularVelocity(btVector3(velocity.x, velocity.y, velocity.z));
		}
	}
}
