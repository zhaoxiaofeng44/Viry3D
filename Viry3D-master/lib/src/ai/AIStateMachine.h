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

namespace Viry3D
{
	//	Lightweight game-layer FSM for AI (patrol/chase/attack/...).
	//	Update returns the next state; the machine handles Enter/Exit.
	template <class Owner>
	class AIState
	{
	public:
		virtual ~AIState() { }
		virtual void Enter(Owner* owner) { (void) owner; }
		virtual AIState* Update(Owner* owner, float dt) = 0;
		virtual void Exit(Owner* owner) { (void) owner; }
	};

	template <class Owner>
	class AIStateMachine
	{
	public:
		void Init(Owner* owner, AIState<Owner>* initial)
		{
			m_owner = owner;
			m_current = initial;
			if (m_current)
			{
				m_current->Enter(m_owner);
			}
		}

		void Update(float dt)
		{
			if (!m_current)
			{
				return;
			}

			AIState<Owner>* next = m_current->Update(m_owner, dt);
			if (next && next != m_current)
			{
				m_current->Exit(m_owner);
				m_current = next;
				m_current->Enter(m_owner);
			}
		}

		AIState<Owner>* GetCurrent() const { return m_current; }

	private:
		Owner* m_owner = nullptr;
		AIState<Owner>* m_current = nullptr;
	};
}
