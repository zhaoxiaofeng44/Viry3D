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

#include "../Object.h"
#include "../container/Vector.h"
#include <functional>

namespace Viry3D
{
    //  simple object pool for Ref<T> objects (effects, damage numbers, etc.)
    template <class T>
    class ObjectPool
    {
    public:
        ObjectPool(std::function<void(T*)> on_reset = nullptr): m_on_reset(on_reset)
        {
        }

        Ref<T> Acquire()
        {
            if (m_idle.Size() > 0)
            {
                Ref<T> obj = m_idle[m_idle.Size() - 1];
                m_idle.Remove(m_idle.Size() - 1);
                return obj;
            }

            return RefMake<T>();
        }

        void Release(const Ref<T>& obj)
        {
            if (obj && !m_idle.Contains(obj))
            {
                if (m_on_reset)
                {
                    m_on_reset(obj.get());
                }
                m_idle.Add(obj);
            }
        }

        void Clear()
        {
            m_idle.Clear();
        }

        int GetIdleCount() const
        {
            return m_idle.Size();
        }

    private:
        Vector<Ref<T>> m_idle;
        std::function<void(T*)> m_on_reset;
    };
}
