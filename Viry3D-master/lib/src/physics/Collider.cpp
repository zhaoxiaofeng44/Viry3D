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

#include "Collider.h"
#include "graphics/Mesh.h"
#include "btBulletCollisionCommon.h"
#include "BulletCollision/CollisionShapes/btCapsuleShape.h"
#include "BulletCollision/CollisionShapes/btTriangleMesh.h"
#include "BulletCollision/CollisionShapes/btBvhTriangleMeshShape.h"

namespace Viry3D
{
	Collider::~Collider()
	{
	}

	btCollisionShape* BoxCollider::CreateShape()
	{
		return new btBoxShape(btVector3(m_size.x * 0.5f, m_size.y * 0.5f, m_size.z * 0.5f));
	}

	btCollisionShape* SphereCollider::CreateShape()
	{
		return new btSphereShape(m_radius);
	}

	btCollisionShape* CapsuleCollider::CreateShape()
	{
		return new btCapsuleShape(m_radius, m_height);
	}

	MeshCollider::~MeshCollider()
	{
		if (m_mesh_interface)
		{
			delete m_mesh_interface;
			m_mesh_interface = nullptr;
		}
	}

	btCollisionShape* MeshCollider::CreateShape()
	{
		if (!m_mesh)
		{
			return nullptr;
		}

		auto* tri_mesh = new btTriangleMesh();
		const auto& vertices = m_mesh->GetVertices();
		const auto& indices = m_mesh->GetIndices();

		for (int i = 0; i + 2 < indices.Size(); i += 3)
		{
			const auto& v0 = vertices[indices[i]].vertex;
			const auto& v1 = vertices[indices[i + 1]].vertex;
			const auto& v2 = vertices[indices[i + 2]].vertex;
			tri_mesh->addTriangle(
				btVector3(v0.x, v0.y, v0.z),
				btVector3(v1.x, v1.y, v1.z),
				btVector3(v2.x, v2.y, v2.z));
		}

		m_mesh_interface = tri_mesh;
		return new btBvhTriangleMeshShape(tri_mesh, true);
	}
}
