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

#include "../container/Map.h"
#include "../container/Vector.h"
#include <functional>

namespace Viry3D
{
    //  typed synchronous event bus for gameplay (damage events, combat signals, etc.).
    //  coexists with Engine::SendMessage, which stays the cross-thread int+string bus.
    class EventSystem
    {
    public:
        template <class T>
        static int Subscribe(std::function<void(const T&)> handler)
        {
            int id = NextHandlerId()++;

            //  Viry3D Map::operator[] does not insert, so add the list explicitly
            Vector<Handler>* list;
            if (!Handlers().TryGet(TypeId<T>(), &list))
            {
                Handlers().Add(TypeId<T>(), Vector<Handler>());
                Handlers().TryGet(TypeId<T>(), &list);
            }

            list->Add({ id, [handler](const void* e) { handler(*static_cast<const T*>(e)); } });
            return id;
        }

        template <class T>
        static void Unsubscribe(int id)
        {
            Vector<Handler>* list;
            if (Handlers().TryGet(TypeId<T>(), &list))
            {
                for (int i = 0; i < list->Size(); ++i)
                {
                    if ((*list)[i].id == id)
                    {
                        list->Remove(i);
                        break;
                    }
                }
            }
        }

        template <class T>
        static void Publish(const T& event)
        {
            Vector<Handler>* list;
            if (Handlers().TryGet(TypeId<T>(), &list))
            {
                //  copy: handlers may Unsubscribe during dispatch
                Vector<Handler> copy = *list;
                for (int i = 0; i < copy.Size(); ++i)
                {
                    copy[i].invoke(&event);
                }
            }
        }

        static void Clear()
        {
            Handlers().Clear();
        }

    private:
        struct Handler
        {
            int id;
            std::function<void(const void*)> invoke;
        };

        static Map<int, Vector<Handler>>& Handlers()
        {
            static Map<int, Vector<Handler>> handlers;
            return handlers;
        }

        static int& NextHandlerId()
        {
            static int id = 0;
            return id;
        }

        template <class T>
        static int TypeId()
        {
            static int id = NextTypeId()++;
            return id;
        }

        static int& NextTypeId()
        {
            static int id = 0;
            return id;
        }
    };
}
