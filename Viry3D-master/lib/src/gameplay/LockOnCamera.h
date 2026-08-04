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
#include "container/Vector.h"
#include "math/Vector3.h"
#include "math/Mathf.h"

namespace Viry3D
{
	//	Lock-on target management: keeps a candidate list, cycles to the target
	//	nearest the camera's view direction, drops dead/expired targets.
	class LockOnCamera : public Component
	{
	public:
		float max_range = 20.0f;

		void SetTargets(const Vector<WeakRef<Transform>>& targets)
		{
			m_targets = targets;
			m_current = -1;
		}

		void CycleTarget()
		{
			PruneTargets();

			if (m_targets.Size() == 0)
			{
				m_current = -1;
				return;
			}

			m_current = (m_current + 1) % m_targets.Size();
		}

		void ClearTarget()
		{
			m_current = -1;
		}

		Ref<Transform> GetTarget()
		{
			PruneTargets();

			if (m_current >= 0 && m_current < m_targets.Size())
			{
				return m_targets[m_current].lock();
			}

			return Ref<Transform>();
		}

		virtual void Update() override
		{
			//	auto-drop the current target when it expires (e.g. destroyed on death)
			if (m_current >= 0)
			{
				if (m_current >= m_targets.Size() || m_targets[m_current].expired())
				{
					m_current = -1;
				}
			}
		}

	private:
		void PruneTargets()
		{
			auto self = this->GetTransform();

			for (int i = m_targets.Size() - 1; i >= 0; --i)
			{
				auto t = m_targets[i].lock();
				bool drop = !t;
				if (!drop && self)
				{
					drop = (t->GetPosition() - self->GetPosition()).SqrMagnitude() > max_range * max_range;
				}

				if (drop)
				{
					if (i == m_current)
					{
						m_current = -1;
					}
					else if (m_current > i)
					{
						m_current--;
					}
					m_targets.Remove(i);
				}
			}
		}

		Vector<WeakRef<Transform>> m_targets;
		int m_current = -1;
	};
}
