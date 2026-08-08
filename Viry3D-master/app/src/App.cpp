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

#include "AppImplementUnityChan.h"
#include "AppImplementGLES2.h"
#include "AppRenderingDemo.h"
#include "AppFightingDemo.h"
#include "AppMotionCaptureDemo.h"
#include "AppMultiFightDemo.h"
#include "AppStellarDemo.h"
#include "AppShowcaseDemo.h"
#include "AppAvatarDemo.h"

//  3 = AppAvatarDemo (character shape editor: data-driven bone customization, default)
//  2 = AppShowcaseDemo (rendering showcase: fixed camera + effect toggles)
//  1 = AppStellarDemo (Stellar Blade-style action demo)
//  0 = AppMultiFightDemo (regression reference)
#define ACTIVE_DEMO 3

namespace Viry3D
{
    App::App()
    {
#if ACTIVE_DEMO == 3
        m_implement = RefMake<AppAvatarDemo>();
#elif ACTIVE_DEMO == 2
        m_implement = RefMake<Showcase::AppShowcaseDemo>();
#elif ACTIVE_DEMO == 1
        m_implement = RefMake<AppStellarDemo>();
#else
        m_implement = RefMake<AppMultiFightDemo>();
#endif
    }

    void App::Update()
    {
#if ACTIVE_DEMO == 3
        RefCast<AppAvatarDemo>(m_implement)->Update();
#elif ACTIVE_DEMO == 2
        RefCast<Showcase::AppShowcaseDemo>(m_implement)->Update();
#elif ACTIVE_DEMO == 1
        RefCast<AppStellarDemo>(m_implement)->Update();
#else
        RefCast<AppMultiFightDemo>(m_implement)->Update();
#endif
    }
}
