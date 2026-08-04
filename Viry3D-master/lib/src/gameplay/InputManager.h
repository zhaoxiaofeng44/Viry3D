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

#include "../KeyCode.h"
#include "../string/String.h"
#include "../container/Vector.h"
#include "../math/Vector2.h"

namespace Viry3D
{
    //  action mapping + input buffering on top of the raw Input polling API.
    //  a press is remembered for buffer_window seconds so combat can consume it
    //  even if it happened during startup/recovery frames.
    class InputManager
    {
    public:
        static void RegisterAction(const String& name, const Vector<KeyCode>& keys, float buffer_window = 0.15f);
        static void RegisterAxis(const String& name, KeyCode negative, KeyCode positive);
        //  call once per frame before gameplay reads input
        static void Update();
        static bool GetAction(const String& name);
        static bool GetActionDown(const String& name);
        static bool GetActionUp(const String& name);
        static float GetAxis(const String& name);
        //  true if the action was pressed within its buffer window; clears the press
        static bool ConsumeBuffered(const String& name);
        //  peek without consuming
        static bool HasBuffered(const String& name);
        static Vector2 GetMoveAxis2D(const String& horizontal, const String& vertical);
        static void Clear();

    private:
        struct ActionDef
        {
            String name;
            Vector<KeyCode> keys;
            float buffer_window;
            float buffer_stamp;
            bool held;
            bool down;
            bool up;
        };

        struct AxisDef
        {
            String name;
            KeyCode negative;
            KeyCode positive;
        };

        static ActionDef* FindAction(const String& name);

        static Vector<ActionDef> m_actions;
        static Vector<AxisDef> m_axes;
    };
}
