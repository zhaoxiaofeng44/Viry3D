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

#include "Object.h"
#include "string/String.h"
#include "container/Vector.h"

namespace Viry3D
{
	enum class AnimatorParamType
	{
		Float,
		Int,
		Bool,
		Trigger,
	};

	struct AnimatorParam
	{
		String name;
		AnimatorParamType type = AnimatorParamType::Float;
		float f = 0;
		int i = 0;
		bool b = false;
	};

	enum class CompareMode
	{
		Greater,
		Less,
		Equal,
	};

	struct AnimatorCondition
	{
		String param;
		CompareMode mode = CompareMode::Greater;
		float threshold = 0;
	};

	struct AnimatorTransition
	{
		String from;                 // state name; "AnyState" matches every state
		String to;
		float duration = 0.2f;       // crossfade seconds
		bool has_exit_time = false;
		float exit_time = 1.0f;      // normalized time of the source state
		bool interrupt_source = false;
		Vector<AnimatorCondition> conditions;  // AND semantics; empty + has_exit_time = pure exit time
	};

	//	animation notify: fires once when the state's normalized time crosses time
	struct AnimatorEvent
	{
		float time = 0;
		String name;
	};

	struct AnimatorState
	{
		String name;
		int pose_id = 0;             // PoseProvider pose index
		float length = 1.0f;         // seconds per cycle
		float speed = 1.0f;
		bool loop = true;
		Vector<AnimatorEvent> events;
	};

	struct AnimatorLayer
	{
		String name = "Base";
		float weight = 1.0f;
		String default_state;
		Vector<AnimatorState> states;
		Vector<AnimatorTransition> transitions;
		Vector<String> mask_bones;   // empty = full body; else only these bone names (e.g. upper-body overlay)
	};

	//	Code-authored animator asset: params + layers of states/transitions/events.
	class AnimatorController : public Object
	{
	public:
		Vector<AnimatorParam> params;
		Vector<AnimatorLayer> layers;

		AnimatorParam* FindParam(const String& name)
		{
			for (int i = 0; i < params.Size(); ++i)
			{
				if (params[i].name == name)
				{
					return &params[i];
				}
			}
			return nullptr;
		}

		const AnimatorState* FindState(int layer, const String& name) const
		{
			if (layer < 0 || layer >= layers.Size())
			{
				return nullptr;
			}
			const auto& states = layers[layer].states;
			for (int i = 0; i < states.Size(); ++i)
			{
				if (states[i].name == name)
				{
					return &states[i];
				}
			}
			return nullptr;
		}
	};
}
