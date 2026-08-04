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
#include "container/Vector.h"
#include <functional>

class btCollisionShape;
class btCollisionObject;
class btStridingMeshInterface;

namespace Viry3D
{
	class Mesh;
	class PhysicsWorld;

	//	Collision shape component. Combine with a Rigidbody for dynamics,
	//	or set Trigger(true) for overlap detection (enter/exit callbacks).
	class Collider : public Component
	{
	public:
		virtual ~Collider();

		virtual btCollisionShape* CreateShape() = 0;

		bool IsTrigger() const { return m_trigger; }
		void SetTrigger(bool trigger) { m_trigger = trigger; }
		const Vector3& GetLocalOffset() const { return m_offset; }
		void SetLocalOffset(const Vector3& offset) { m_offset = offset; }

		btCollisionObject* GetCollisionObject() const { return m_object; }

		std::function<void(Collider*)> on_trigger_enter;
		std::function<void(Collider*)> on_trigger_exit;

	protected:
		friend class PhysicsWorld;
		friend class Rigidbody;
		friend class CharacterController;

		btCollisionObject* m_object = nullptr;      // back-ref to the owning body/object
		Vector<Collider*> m_overlapping;            // current trigger overlaps
		Vector3 m_offset;
		bool m_trigger = false;
	};

	class BoxCollider : public Collider
	{
	public:
		BoxCollider(const Vector3& size = Vector3(1, 1, 1)): m_size(size) { }
		const Vector3& GetSize() const { return m_size; }
		void SetSize(const Vector3& size) { m_size = size; }
		virtual btCollisionShape* CreateShape() override;

	private:
		Vector3 m_size;
	};

	class SphereCollider : public Collider
	{
	public:
		SphereCollider(float radius = 0.5f): m_radius(radius) { }
		float GetRadius() const { return m_radius; }
		void SetRadius(float radius) { m_radius = radius; }
		virtual btCollisionShape* CreateShape() override;

	private:
		float m_radius;
	};

	class CapsuleCollider : public Collider
	{
	public:
		CapsuleCollider(float radius = 0.3f, float height = 1.2f): m_radius(radius), m_height(height) { }
		float GetRadius() const { return m_radius; }
		float GetHeight() const { return m_height; }
		virtual btCollisionShape* CreateShape() override;

	private:
		float m_radius;
		float m_height;
	};

	//	static triangle mesh collider (ground, arenas)
	class MeshCollider : public Collider
	{
	public:
		MeshCollider(const Ref<Mesh>& mesh = Ref<Mesh>()): m_mesh(mesh) { }
		virtual ~MeshCollider();
		void SetMesh(const Ref<Mesh>& mesh) { m_mesh = mesh; }
		virtual btCollisionShape* CreateShape() override;

	private:
		Ref<Mesh> m_mesh;
		btStridingMeshInterface* m_mesh_interface = nullptr;
	};
}
