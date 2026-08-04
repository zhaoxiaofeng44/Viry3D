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

#include "InputManager.h"
#include "../Input.h"
#include "../time/Time.h"

namespace Viry3D
{
    Vector<InputManager::ActionDef> InputManager::m_actions;
    Vector<InputManager::AxisDef> InputManager::m_axes;

    void InputManager::RegisterAction(const String& name, const Vector<KeyCode>& keys, float buffer_window)
    {
        if (FindAction(name))
        {
            return;
        }

        ActionDef def;
        def.name = name;
        def.keys = keys;
        def.buffer_window = buffer_window;
        def.buffer_stamp = -1;
        def.held = false;
        def.down = false;
        def.up = false;
        m_actions.Add(def);
    }

    void InputManager::RegisterAxis(const String& name, KeyCode negative, KeyCode positive)
    {
        for (int i = 0; i < m_axes.Size(); ++i)
        {
            if (m_axes[i].name == name)
            {
                return;
            }
        }

        AxisDef def;
        def.name = name;
        def.negative = negative;
        def.positive = positive;
        m_axes.Add(def);
    }

    void InputManager::Update()
    {
        float now = Time::GetRealTimeSinceStartup();

        for (int i = 0; i < m_actions.Size(); ++i)
        {
            auto& def = m_actions[i];
            def.held = false;
            def.down = false;
            def.up = false;

            for (int j = 0; j < def.keys.Size(); ++j)
            {
                def.held |= Input::GetKey(def.keys[j]);
                def.down |= Input::GetKeyDown(def.keys[j]);
                def.up |= Input::GetKeyUp(def.keys[j]);
            }

            if (def.down)
            {
                def.buffer_stamp = now;
            }
        }
    }

    bool InputManager::GetAction(const String& name)
    {
        auto* def = FindAction(name);
        return def && def->held;
    }

    bool InputManager::GetActionDown(const String& name)
    {
        auto* def = FindAction(name);
        return def && def->down;
    }

    bool InputManager::GetActionUp(const String& name)
    {
        auto* def = FindAction(name);
        return def && def->up;
    }

    float InputManager::GetAxis(const String& name)
    {
        for (int i = 0; i < m_axes.Size(); ++i)
        {
            if (m_axes[i].name == name)
            {
                float v = 0;
                if (Input::GetKey(m_axes[i].positive))
                {
                    v += 1;
                }
                if (Input::GetKey(m_axes[i].negative))
                {
                    v -= 1;
                }
                return v;
            }
        }

        return 0;
    }

    bool InputManager::HasBuffered(const String& name)
    {
        auto* def = FindAction(name);
        if (!def || def->buffer_stamp < 0)
        {
            return false;
        }

        float now = Time::GetRealTimeSinceStartup();
        if (now - def->buffer_stamp <= def->buffer_window)
        {
            return true;
        }

        def->buffer_stamp = -1;
        return false;
    }

    bool InputManager::ConsumeBuffered(const String& name)
    {
        if (HasBuffered(name))
        {
            FindAction(name)->buffer_stamp = -1;
            return true;
        }

        return false;
    }

    Vector2 InputManager::GetMoveAxis2D(const String& horizontal, const String& vertical)
    {
        return Vector2(GetAxis(horizontal), GetAxis(vertical));
    }

    void InputManager::Clear()
    {
        m_actions.Clear();
        m_axes.Clear();
    }

    InputManager::ActionDef* InputManager::FindAction(const String& name)
    {
        for (int i = 0; i < m_actions.Size(); ++i)
        {
            if (m_actions[i].name == name)
            {
                return &m_actions[i];
            }
        }

        return nullptr;
    }
}
