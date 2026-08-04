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

#include "PhysicsWorld.h"
#include "Collider.h"
#include "GameObject.h"
#include "btBulletDynamicsCommon.h"
#include "BulletCollision/CollisionDispatch/btDefaultCollisionConfiguration.h"
#include "BulletCollision/CollisionDispatch/btCollisionDispatcher.h"
#include "BulletCollision/BroadphaseCollision/btDbvtBroadphase.h"
#include "BulletDynamics/ConstraintSolver/btSequentialImpulseConstraintSolver.h"
#include "BulletCollision/CollisionDispatch/btGhostObject.h"

namespace Viry3D
{
	PhysicsWorld* PhysicsWorld::m_instance = nullptr;

	static btVector3 ToBt(const Vector3& v)
	{
		return btVector3(v.x, v.y, v.z);
	}

	static Vector3 FromBt(const btVector3& v)
	{
		return Vector3(v.x(), v.y(), v.z());
	}

	PhysicsWorld* PhysicsWorld::Create(const Vector3& gravity)
	{
		if (!m_instance)
		{
			m_instance = new PhysicsWorld(gravity);
		}

		return m_instance;
	}

	void PhysicsWorld::Destroy()
	{
		if (m_instance)
		{
			delete m_instance;
			m_instance = nullptr;
		}
	}

	PhysicsWorld::PhysicsWorld(const Vector3& gravity)
	{
		m_configuration = new btDefaultCollisionConfiguration();
		m_dispatcher = new btCollisionDispatcher(m_configuration);
		m_broadphase = new btDbvtBroadphase();
		m_solver = new btSequentialImpulseConstraintSolver();
		m_world = new btDiscreteDynamicsWorld(m_dispatcher, m_broadphase, m_solver, m_configuration);
		m_world->setGravity(ToBt(gravity));

		//	without a ghost pair callback the broadphase never feeds overlapping
		//	pairs into btGhostObject, so character-controller sweep tests find nothing
		m_ghost_pair_callback = new btGhostPairCallback();
		m_broadphase->getOverlappingPairCache()->setInternalGhostPairCallback(m_ghost_pair_callback);

		m_world->getDispatchInfo().m_allowedCcdPenetration = 0.001f;
	}

	PhysicsWorld::~PhysicsWorld()
	{
		m_triggers.Clear();

		//	remove and delete all bodies/shapes still in the world
		for (int i = m_world->getNumCollisionObjects() - 1; i >= 0; --i)
		{
			btCollisionObject* obj = m_world->getCollisionObjectArray()[i];
			btRigidBody* body = btRigidBody::upcast(obj);
			if (body && body->getMotionState())
			{
				m_world->removeRigidBody(body);
				delete body->getMotionState();
			}
			else
			{
				m_world->removeCollisionObject(obj);
			}
			delete obj;
		}

		delete m_world;
		delete m_solver;
		delete m_broadphase;
		delete m_ghost_pair_callback;
		delete m_dispatcher;
		delete m_configuration;
	}

	void PhysicsWorld::Step(float dt)
	{
		m_world->stepSimulation(dt, 1, dt);
		UpdateTriggers();
	}

	static bool FillHit(const btCollisionWorld::ClosestConvexResultCallback& cb, RaycastHit& hit)
	{
		if (!cb.hasHit())
		{
			return false;
		}

		hit.point = FromBt(cb.m_hitPointWorld);
		hit.normal = FromBt(cb.m_hitNormalWorld);
		hit.distance = cb.m_closestHitFraction;

		if (cb.m_hitCollisionObject)
		{
			auto* collider = (Collider*) cb.m_hitCollisionObject->getUserPointer();
			if (collider)
			{
				hit.game_object = collider->GetGameObject();
			}
		}

		return true;
	}

	bool PhysicsWorld::Raycast(const Vector3& from, const Vector3& to, uint32_t layer_mask, RaycastHit& hit)
	{
		btCollisionWorld::ClosestRayResultCallback cb(ToBt(from), ToBt(to));
		cb.m_collisionFilterGroup = btBroadphaseProxy::AllFilter;
		cb.m_collisionFilterMask = layer_mask;
		m_world->rayTest(ToBt(from), ToBt(to), cb);

		if (!cb.hasHit())
		{
			return false;
		}

		hit.point = FromBt(cb.m_hitPointWorld);
		hit.normal = FromBt(cb.m_hitNormalWorld);
		hit.distance = cb.m_closestHitFraction * (to - from).Magnitude();

		auto* collider = (Collider*) cb.m_collisionObject->getUserPointer();
		if (collider)
		{
			hit.game_object = collider->GetGameObject();
		}

		return true;
	}

	bool PhysicsWorld::SphereCast(const Vector3& from, const Vector3& to, float radius, uint32_t layer_mask, RaycastHit& hit)
	{
		btSphereShape shape(radius);
		btTransform start(btQuaternion(0, 0, 0, 1), ToBt(from));
		btCollisionWorld::ClosestConvexResultCallback cb(ToBt(from), ToBt(to));
		cb.m_collisionFilterGroup = btBroadphaseProxy::AllFilter;
		cb.m_collisionFilterMask = layer_mask;
		m_world->convexSweepTest(&shape, start, btTransform(btQuaternion(0, 0, 0, 1), ToBt(to)), cb);

		return FillHit(cb, hit);
	}

	bool PhysicsWorld::CapsuleCast(const Vector3& from, const Vector3& to, float radius, float height, uint32_t layer_mask, RaycastHit& hit)
	{
		btCapsuleShape shape(radius, height);
		btTransform start(btQuaternion(0, 0, 0, 1), ToBt(from));
		btCollisionWorld::ClosestConvexResultCallback cb(ToBt(from), ToBt(to));
		cb.m_collisionFilterGroup = btBroadphaseProxy::AllFilter;
		cb.m_collisionFilterMask = layer_mask;
		m_world->convexSweepTest(&shape, start, btTransform(btQuaternion(0, 0, 0, 1), ToBt(to)), cb);

		return FillHit(cb, hit);
	}

	void PhysicsWorld::AddTrigger(Collider* trigger)
	{
		if (!m_triggers.Contains(trigger))
		{
			m_triggers.Add(trigger);
		}
	}

	void PhysicsWorld::RemoveTrigger(Collider* trigger)
	{
		m_triggers.Remove(trigger);
	}

	class TriggerResultCallback : public btCollisionWorld::ContactResultCallback
	{
	public:
		Vector<Collider*> overlaps;

		btScalar addSingleResult(btManifoldPoint&, const btCollisionObjectWrapper* obj0, int, int, const btCollisionObjectWrapper* obj1, int, int) override
		{
			auto* c0 = (Collider*) obj0->m_collisionObject->getUserPointer();
			auto* c1 = (Collider*) obj1->m_collisionObject->getUserPointer();
			auto* self = (Collider*) m_self;

			if (c0 && c0 != self && !overlaps.Contains(c0))
			{
				overlaps.Add(c0);
			}
			if (c1 && c1 != self && !overlaps.Contains(c1))
			{
				overlaps.Add(c1);
			}

			return 0;
		}

		Collider* m_self = nullptr;
	};

	void PhysicsWorld::UpdateTriggers()
	{
		for (int i = 0; i < m_triggers.Size(); ++i)
		{
			Collider* trigger = m_triggers[i];
			btCollisionObject* obj = trigger->GetCollisionObject();
			if (!obj)
			{
				continue;
			}

			TriggerResultCallback cb;
			cb.m_self = trigger;
			m_world->contactTest(obj, cb);

			//	enter callbacks
			for (int j = 0; j < cb.overlaps.Size(); ++j)
			{
				if (!trigger->m_overlapping.Contains(cb.overlaps[j]))
				{
					trigger->m_overlapping.Add(cb.overlaps[j]);
					if (trigger->on_trigger_enter)
					{
						trigger->on_trigger_enter(cb.overlaps[j]);
					}
				}
			}

			//	exit callbacks
			for (int j = trigger->m_overlapping.Size() - 1; j >= 0; --j)
			{
				if (!cb.overlaps.Contains(trigger->m_overlapping[j]))
				{
					Collider* other = trigger->m_overlapping[j];
					trigger->m_overlapping.Remove(j);
					if (trigger->on_trigger_exit)
					{
						trigger->on_trigger_exit(other);
					}
				}
			}
		}
	}
}
