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

#include "Tonemapping.h"
#include "graphics/Camera.h"
#include "graphics/Material.h"
#include "graphics/RenderTarget.h"
#include "time/Time.h"

namespace Viry3D
{
	Tonemapping::Tonemapping()
	{
		m_material = RefMake<Material>(Shader::Find("PostProcessing/Tonemap"));
	}

	Tonemapping::~Tonemapping()
	{
		m_material.reset();
	}

	void Tonemapping::OnRenderImage(const Ref<RenderTarget>& src, const Ref<RenderTarget>& dst)
	{
		m_material->SetTexture(MaterialProperty::TEXTURE, src->color);
		m_material->SetVector("u_grade_params", Vector4(m_exposure, m_saturation, m_contrast, m_vignette));
		m_material->SetVector("u_grade_params2", Vector4(m_grain, m_chromatic_aberration, Time::GetTime(), 0));
		Camera::Blit(src, dst, m_material);
	}
}
