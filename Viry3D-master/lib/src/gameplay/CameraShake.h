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
#include "math/Mathf.h"
#include "time/Time.h"

namespace Viry3D
{
	//	Trauma-based camera shake: AddTrauma on impact, shake decays smoothly.
	//	Add after CameraFollow on the same GameObject so it offsets the final pose.
	class CameraShake : public Component
	{
	public:
		float trauma_decay = 1.5f;
		float max_offset = 0.25f;      // world units at trauma = 1
		float max_angle = 2.0f;        // degrees at trauma = 1
		float noise_speed = 25.0f;

		void AddTrauma(float amount)
		{
			m_trauma = Mathf::Clamp01(m_trauma + amount);
		}

		float GetTrauma() const { return m_trauma; }

		virtual void LateUpdate() override
		{
			if (m_trauma <= 0)
			{
				return;
			}

			float dt = Time::GetDeltaTime();
			m_trauma = Mathf::Max(m_trauma - trauma_decay * dt, 0.0f);

			float shake = m_trauma * m_trauma;
			float t = Time::GetRealTimeSinceStartup() * noise_speed;

			//	seeded sin octaves as a cheap gradient-noise stand-in
			float nx = Noise(t, 1.0f) * 0.6f + Noise(t, 2.7f) * 0.4f;
			float ny = Noise(t, 1.3f) * 0.6f + Noise(t, 3.1f) * 0.4f;
			float nz = Noise(t, 1.7f) * 0.6f + Noise(t, 2.3f) * 0.4f;

			auto transform = this->GetTransform();
			transform->SetPosition(transform->GetPosition() + Vector3(nx, ny, nz) * (shake * max_offset));

			float roll = Noise(t, 1.9f) * shake * max_angle;
			Quaternion tilt = Quaternion::AngleAxis(roll, transform->GetForward());
			transform->SetRotation(transform->GetRotation() * tilt);
		}

	private:
		static float Noise(float t, float freq)
		{
			return sinf(t * freq + freq * 37.0f);
		}

		float m_trauma = 0;
	};
}
