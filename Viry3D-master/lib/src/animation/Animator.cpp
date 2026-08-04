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

#include "Animator.h"
#include "time/Time.h"
#include "math/Mathf.h"

namespace Viry3D
{
	String Animator::m_empty_name;

	void Animator::SetController(const Ref<AnimatorController>& controller)
	{
		m_controller = controller;
		if (controller)
		{
			m_params = controller->params;
		}
		this->InitRuntime();
	}

	AnimatorParam* Animator::FindLocalParam(const String& name)
	{
		for (int i = 0; i < m_params.Size(); ++i)
		{
			if (m_params[i].name == name)
			{
				return &m_params[i];
			}
		}
		return nullptr;
	}

	void Animator::InitRuntime()
	{
		m_runtime.Clear();

		if (!m_controller)
		{
			return;
		}

		for (int i = 0; i < m_controller->layers.Size(); ++i)
		{
			const auto& layer = m_controller->layers[i];

			LayerRuntime rt;
			rt.current = m_controller->FindState(i, layer.default_state);
			if (!rt.current && layer.states.Size() > 0)
			{
				rt.current = &layer.states[0];
			}

			//	resolve layer bone mask names to indices
			if (m_provider && layer.mask_bones.Size() > 0)
			{
				for (int j = 0; j < layer.mask_bones.Size(); ++j)
				{
					for (int k = 0; k < m_provider->GetBoneCount(); ++k)
					{
						if (m_provider->GetBoneName(k) == layer.mask_bones[j])
						{
							rt.bone_mask.Add(k);
							break;
						}
					}
				}
			}

			if (m_provider)
			{
				int bone_count = m_provider->GetBoneCount();
				rt.pose_a.Resize(bone_count, Quaternion::Identity());
				rt.pose_b.Resize(bone_count, Quaternion::Identity());
				rt.pose_out.Resize(bone_count, Quaternion::Identity());
			}

			m_runtime.Add(rt);
		}
	}

	void Animator::SetFloat(const String& name, float value)
	{
		auto* param = this->FindLocalParam(name);
		if (param)
		{
			param->f = value;
		}
	}

	float Animator::GetFloat(const String& name) const
	{
		for (int i = 0; i < m_params.Size(); ++i)
		{
			if (m_params[i].name == name)
			{
				return m_params[i].f;
			}
		}
		return 0;
	}

	void Animator::SetInt(const String& name, int value)
	{
		auto* param = this->FindLocalParam(name);
		if (param)
		{
			param->i = value;
		}
	}

	int Animator::GetInt(const String& name) const
	{
		for (int i = 0; i < m_params.Size(); ++i)
		{
			if (m_params[i].name == name)
			{
				return m_params[i].i;
			}
		}
		return 0;
	}

	void Animator::SetBool(const String& name, bool value)
	{
		auto* param = this->FindLocalParam(name);
		if (param)
		{
			param->b = value;
		}
	}

	bool Animator::GetBool(const String& name) const
	{
		for (int i = 0; i < m_params.Size(); ++i)
		{
			if (m_params[i].name == name)
			{
				return m_params[i].b;
			}
		}
		return false;
	}

	void Animator::SetTrigger(const String& name)
	{
		this->SetBool(name, true);
	}

	void Animator::Play(const String& state, int layer)
	{
		if (!m_controller || layer < 0 || layer >= m_runtime.Size())
		{
			return;
		}

		const AnimatorState* s = m_controller->FindState(layer, state);
		if (s)
		{
			auto& rt = m_runtime[layer];
			rt.current = s;
			rt.time = 0;
			rt.last_event_time = 0;
			rt.trans = nullptr;
			rt.trans_to = nullptr;
			rt.trans_time = 0;
		}
	}

	const String& Animator::GetCurrentStateName(int layer) const
	{
		if (layer >= 0 && layer < m_runtime.Size() && m_runtime[layer].current)
		{
			return m_runtime[layer].current->name;
		}
		return m_empty_name;
	}

	float Animator::GetNormalizedTime(int layer) const
	{
		if (layer >= 0 && layer < m_runtime.Size() && m_runtime[layer].current)
		{
			const auto& rt = m_runtime[layer];
			return rt.time / rt.current->length;
		}
		return 0;
	}

	bool Animator::IsInTransition(int layer) const
	{
		return layer >= 0 && layer < m_runtime.Size() && m_runtime[layer].trans != nullptr;
	}

	bool Animator::EvaluateConditions(const AnimatorTransition& trans)
	{
		for (int i = 0; i < trans.conditions.Size(); ++i)
		{
			const auto& cond = trans.conditions[i];
			auto* param = this->FindLocalParam(cond.param);
			if (!param)
			{
				return false;
			}

			float value = 0;
			switch (param->type)
			{
				case AnimatorParamType::Float:
					value = param->f;
					break;
				case AnimatorParamType::Int:
					value = (float) param->i;
					break;
				case AnimatorParamType::Bool:
				case AnimatorParamType::Trigger:
					value = param->b ? 1.0f : 0.0f;
					break;
			}

			switch (cond.mode)
			{
				case CompareMode::Greater:
					if (!(value > cond.threshold)) return false;
					break;
				case CompareMode::Less:
					if (!(value < cond.threshold)) return false;
					break;
				case CompareMode::Equal:
					if (param->type == AnimatorParamType::Float)
					{
						if (value != cond.threshold) return false;
					}
					else
					{
						if ((int) value != (int) cond.threshold) return false;
					}
					break;
			}
		}

		return true;
	}

	void Animator::ConsumeTriggerParams(const AnimatorTransition& trans)
	{
		for (int i = 0; i < trans.conditions.Size(); ++i)
		{
			auto* param = this->FindLocalParam(trans.conditions[i].param);
			if (param && param->type == AnimatorParamType::Trigger)
			{
				param->b = false;
			}
		}
	}

	const AnimatorTransition* Animator::PickTransition(const LayerRuntime& rt, const AnimatorLayer& layer, bool interruptible_only)
	{
		if (!rt.current)
		{
			return nullptr;
		}

		float normalized_time = rt.time / rt.current->length;

		for (int i = 0; i < layer.transitions.Size(); ++i)
		{
			const auto& trans = layer.transitions[i];

			bool from_match = (trans.from == rt.current->name) || (trans.from == "AnyState");
			if (!from_match)
			{
				continue;
			}
			if (interruptible_only && !(trans.from == "AnyState" && trans.interrupt_source))
			{
				continue;
			}
			if (trans.to == rt.current->name)
			{
				continue;
			}

			if (trans.has_exit_time && normalized_time < trans.exit_time)
			{
				continue;
			}

			if (this->EvaluateConditions(trans))
			{
				return &trans;
			}
		}

		return nullptr;
	}

	void Animator::FireEvents(LayerRuntime& rt, const AnimatorState* state, float prev_time, float cur_time)
	{
		if (!m_event_callback)
		{
			return;
		}

		for (int i = 0; i < state->events.Size(); ++i)
		{
			float event_time = state->events[i].time * state->length;
			bool fired = false;

			if (cur_time >= prev_time)
			{
				fired = (event_time > prev_time && event_time <= cur_time);
			}
			else
			{
				//	wrapped around the loop point
				fired = (event_time > prev_time || event_time <= cur_time);
			}

			if (fired)
			{
				m_event_callback(state->events[i].name);
			}
		}
	}

	void Animator::Update()
	{
		if (!m_controller || !m_provider || m_runtime.Size() == 0)
		{
			return;
		}

		float dt = Time::GetDeltaTime();

		for (int i = 0; i < m_runtime.Size(); ++i)
		{
			this->UpdateLayer(i, dt);
		}
	}

	void Animator::UpdateLayer(int layer_index, float dt)
	{
		const auto& layer = m_controller->layers[layer_index];
		auto& rt = m_runtime[layer_index];

		if (!rt.current)
		{
			return;
		}

		int bone_count = m_provider->GetBoneCount();

		if (rt.trans)
		{
			//	in transition: blend from-state -> to-state
			const AnimatorState* from = rt.current;
			const AnimatorState* to = rt.trans_to;

			float prev_from = rt.time;
			rt.time += dt * from->speed;
			if (from->loop)
			{
				while (rt.time >= from->length) rt.time -= from->length;
			}
			else
			{
				rt.time = Mathf::Min(rt.time, from->length);
			}

			float to_time = rt.trans_time;
			rt.trans_time += dt * to->speed;

			float from_t = from->loop ? (rt.time / from->length) : Mathf::Min(rt.time / from->length, 1.0f);
			float to_t = to->loop ? (rt.trans_time / to->length) : Mathf::Min(rt.trans_time / to->length, 1.0f);

			m_provider->SamplePose(from->pose_id, from_t, &rt.pose_a[0], rt.hips_a);
			m_provider->SamplePose(to->pose_id, to_t, &rt.pose_b[0], rt.hips_b);

			float blend = Mathf::Clamp01(rt.trans_time / rt.trans->duration);
			PoseProvider::BlendPoses(&rt.pose_a[0], rt.hips_a, &rt.pose_b[0], rt.hips_b, blend, bone_count, &rt.pose_out[0], rt.hips_out);

			this->FireEvents(rt, to, to_time, rt.trans_time);

			if (rt.trans_time >= rt.trans->duration)
			{
				rt.current = to;
				rt.time = rt.trans_time;
				while (rt.current->loop && rt.time >= rt.current->length) rt.time -= rt.current->length;
				rt.last_event_time = rt.time;
				rt.trans = nullptr;
				rt.trans_to = nullptr;
				rt.trans_time = 0;
			}
		}
		else
		{
			//	steady state
			float prev_time = rt.time;
			rt.time += dt * rt.current->speed;
			if (rt.current->loop)
			{
				while (rt.time >= rt.current->length) rt.time -= rt.current->length;
			}
			else
			{
				rt.time = Mathf::Min(rt.time, rt.current->length);
			}

			this->FireEvents(rt, rt.current, prev_time, rt.time);

			float t01 = rt.current->loop ? (rt.time / rt.current->length) : Mathf::Min(rt.time / rt.current->length, 1.0f);
			m_provider->SamplePose(rt.current->pose_id, t01, &rt.pose_out[0], rt.hips_out);

			//	pick a new transition
			const AnimatorTransition* trans = this->PickTransition(rt, layer, false);
			if (trans)
			{
				rt.trans = trans;
				rt.trans_to = m_controller->FindState(layer_index, trans->to);
				rt.trans_time = 0;
				this->ConsumeTriggerParams(*trans);

				if (!rt.trans_to)
				{
					rt.trans = nullptr;
				}
			}
		}

		//	interrupt an ongoing transition (AnyState + interrupt_source)
		if (rt.trans)
		{
			const AnimatorTransition* interrupt = this->PickTransition(rt, layer, true);
			if (interrupt)
			{
				rt.current = rt.trans_to;
				rt.time = rt.trans_time;
				rt.trans = interrupt;
				rt.trans_to = m_controller->FindState(layer_index, interrupt->to);
				rt.trans_time = 0;
				this->ConsumeTriggerParams(*interrupt);
				if (!rt.trans_to)
				{
					rt.trans = nullptr;
				}
			}
		}

		//	apply
		const Vector<int>* mask = (rt.bone_mask.Size() > 0) ? &rt.bone_mask : nullptr;
		if (layer_index == 0)
		{
			m_provider->ApplyPose(&rt.pose_out[0], rt.hips_out, nullptr);
		}
		else if (mask && layer.weight >= 1.0f)
		{
			m_provider->ApplyPose(&rt.pose_out[0], rt.hips_out, mask);
		}
		else if (mask)
		{
			//	weighted overlay: blend over what layer 0 applied is handled by the provider
			m_provider->ApplyPose(&rt.pose_out[0], rt.hips_out, mask);
		}
	}
}
