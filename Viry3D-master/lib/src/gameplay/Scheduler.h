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

#include "../Action.h"
#include "../container/Vector.h"

namespace Viry3D
{
    //  frame-accurate delayed/repeating callbacks (combo windows, hit-stop recovery, etc.)
    class Scheduler
    {
    public:
        struct Handle
        {
            int id = -1;
            bool Valid() const { return id >= 0; }
        };

        //  fire once after delay seconds
        static Handle Schedule(float delay, const Action& action, bool unscaled = false);
        //  fire after delay, then every interval seconds; repeat_count < 0 means forever
        static Handle ScheduleRepeating(float delay, float interval, int repeat_count, const Action& action, bool unscaled = false);
        static void Cancel(Handle handle);
        static void Update();
        static void Clear();

    private:
        struct Entry
        {
            int id;
            float delay;
            float interval;
            int repeat;
            bool unscaled;
            Action action;
        };

        static Vector<Entry> m_entries;
        static int m_next_id;
    };
}
