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
#include "AnimatorController.h"
#include "PoseProvider.h"
#include "container/Vector.h"
#include <functional>

namespace Viry3D
{
	//	Layered animation state machine driving a PoseProvider.
	//	Layer 0 = full body; extra layers overlay masked bones (upper-body split).
	class Animator : public Component
	{
	public:
		void SetController(const Ref<AnimatorController>& controller);
		void SetPoseProvider(PoseProvider* provider) { m_provider = provider; }

		void SetFloat(const String& name, float value);
		float GetFloat(const String& name) const;
		void SetInt(const String& name, int value);
		int GetInt(const String& name) const;
		void SetBool(const String& name, bool value);
		bool GetBool(const String& name) const;
		void SetTrigger(const String& name);

		void Play(const String& state, int layer = 0);
		const String& GetCurrentStateName(int layer = 0) const;
		float GetNormalizedTime(int layer = 0) const;
		bool IsInTransition(int layer = 0) const;

		void SetEventCallback(std::function<void(const String&)> callback) { m_event_callback = callback; }

	protected:
		virtual void Update() override;

	private:
		struct LayerRuntime
		{
			const AnimatorState* current = nullptr;
			float time = 0;
			const AnimatorTransition* trans = nullptr;
			const AnimatorState* trans_to = nullptr;
			float trans_time = 0;
			float last_event_time = 0;
			Vector<int> bone_mask;      // resolved indices for masked layers
			Vector<Quaternion> pose_a;
			Vector<Quaternion> pose_b;
			Vector<Quaternion> pose_out;
			Vector3 hips_a;
			Vector3 hips_b;
			Vector3 hips_out;
		};

		void InitRuntime();
		void UpdateLayer(int layer_index, float dt);
		bool EvaluateConditions(const AnimatorTransition& trans);
		void ConsumeTriggerParams(const AnimatorTransition& trans);
		const AnimatorTransition* PickTransition(const LayerRuntime& rt, const AnimatorLayer& layer, bool interruptible_only);
		void FireEvents(LayerRuntime& rt, const AnimatorState* state, float prev_time, float cur_time);
		AnimatorParam* FindLocalParam(const String& name);

		Ref<AnimatorController> m_controller;
		Vector<AnimatorParam> m_params;   // per-instance copy; controllers are shared between animators
		PoseProvider* m_provider = nullptr;
		Vector<LayerRuntime> m_runtime;
		std::function<void(const String&)> m_event_callback;
		static String m_empty_name;
	};
}
