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

#include "math/Vector3.h"
#include "container/Vector.h"
#include "Object.h"
#include <functional>

class btDiscreteDynamicsWorld;
class btCollisionObject;
class btDefaultCollisionConfiguration;
class btCollisionDispatcher;
class btDbvtBroadphase;
class btSequentialImpulseConstraintSolver;
class btGhostPairCallback;

namespace Viry3D
{
	class GameObject;
	class Collider;

	struct RaycastHit
	{
		Vector3 point;
		Vector3 normal;
		float distance = 0;
		Ref<GameObject> game_object;
	};

	//	Bullet dynamics world singleton; stepped by the engine fixed-update loop.
	//	Collision groups are 1 << GameObject::GetLayer().
	class PhysicsWorld
	{
	public:
		static PhysicsWorld* Create(const Vector3& gravity = Vector3(0, -25, 0));
		static PhysicsWorld* Instance() { return m_instance; }
		static void Destroy();
		~PhysicsWorld();

		void Step(float dt);

		bool Raycast(const Vector3& from, const Vector3& to, uint32_t layer_mask, RaycastHit& hit);
		bool SphereCast(const Vector3& from, const Vector3& to, float radius, uint32_t layer_mask, RaycastHit& hit);
		bool CapsuleCast(const Vector3& from, const Vector3& to, float radius, float height, uint32_t layer_mask, RaycastHit& hit);

		btDiscreteDynamicsWorld* GetBtWorld() { return m_world; }

		//	trigger overlap tracking (enter/exit callbacks on the collider)
		void AddTrigger(Collider* trigger);
		void RemoveTrigger(Collider* trigger);

	private:
		PhysicsWorld(const Vector3& gravity);
		void UpdateTriggers();

		static PhysicsWorld* m_instance;

		btDefaultCollisionConfiguration* m_configuration = nullptr;
		btCollisionDispatcher* m_dispatcher = nullptr;
		btDbvtBroadphase* m_broadphase = nullptr;
		btSequentialImpulseConstraintSolver* m_solver = nullptr;
		btDiscreteDynamicsWorld* m_world = nullptr;
		btGhostPairCallback* m_ghost_pair_callback = nullptr;

		Vector<Collider*> m_triggers;
	};
}
