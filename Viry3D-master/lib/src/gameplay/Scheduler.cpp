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

#include "Scheduler.h"
#include "../time/Time.h"

namespace Viry3D
{
    Vector<Scheduler::Entry> Scheduler::m_entries;
    int Scheduler::m_next_id = 0;

    Scheduler::Handle Scheduler::Schedule(float delay, const Action& action, bool unscaled)
    {
        Entry e;
        e.id = m_next_id++;
        e.delay = delay;
        e.interval = 0;
        e.repeat = 0;
        e.unscaled = unscaled;
        e.action = action;
        m_entries.Add(e);

        return Handle { e.id };
    }

    Scheduler::Handle Scheduler::ScheduleRepeating(float delay, float interval, int repeat_count, const Action& action, bool unscaled)
    {
        Entry e;
        e.id = m_next_id++;
        e.delay = delay;
        e.interval = interval;
        e.repeat = repeat_count;
        e.unscaled = unscaled;
        e.action = action;
        m_entries.Add(e);

        return Handle { e.id };
    }

    void Scheduler::Cancel(Handle handle)
    {
        for (int i = 0; i < m_entries.Size(); ++i)
        {
            if (m_entries[i].id == handle.id)
            {
                m_entries[i].id = -1;
                break;
            }
        }
    }

    void Scheduler::Update()
    {
        float dt = Time::GetDeltaTime();
        float unscaled_dt = Time::GetUnscaledDeltaTime();

        for (int i = 0; i < m_entries.Size(); ++i)
        {
            auto& e = m_entries[i];
            if (e.id >= 0)
            {
                e.delay -= (e.unscaled ? unscaled_dt : dt);
            }
        }

        for (int i = 0; i < m_entries.Size(); ++i)
        {
            if (m_entries[i].id >= 0 && m_entries[i].delay <= 0)
            {
                //  copy out: the action may Schedule/Cancel and mutate m_entries
                Entry e = m_entries[i];

                if (e.repeat != 0)
                {
                    if (e.repeat > 0)
                    {
                        e.repeat--;
                    }
                    if (e.repeat == 0)
                    {
                        m_entries[i].id = -1;
                    }
                    else
                    {
                        m_entries[i].delay = e.delay + e.interval;
                        m_entries[i].repeat = e.repeat;
                    }
                }
                else
                {
                    m_entries[i].id = -1;
                }

                if (e.action)
                {
                    e.action();
                }
            }
        }

        for (int i = m_entries.Size() - 1; i >= 0; --i)
        {
            if (m_entries[i].id < 0)
            {
                m_entries.Remove(i);
            }
        }
    }

    void Scheduler::Clear()
    {
        m_entries.Clear();
    }
}
