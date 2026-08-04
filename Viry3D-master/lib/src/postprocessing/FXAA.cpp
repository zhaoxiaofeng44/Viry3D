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

#include "FXAA.h"
#include "graphics/Camera.h"
#include "graphics/Material.h"
#include "graphics/RenderTarget.h"

namespace Viry3D
{
	FXAA::FXAA()
	{
		m_material = RefMake<Material>(Shader::Find("PostProcessing/FXAA"));
	}

	FXAA::~FXAA()
	{
		m_material.reset();
	}

	void FXAA::OnRenderImage(const Ref<RenderTarget>& src, const Ref<RenderTarget>& dst)
	{
		m_material->SetTexture(MaterialProperty::TEXTURE, src->color);
		m_material->SetVector("u_texel_size", Vector4(
			1.0f / (float) src->key.width,
			1.0f / (float) src->key.height,
			(float) src->key.width,
			(float) src->key.height));
		Camera::Blit(src, dst, m_material);
	}
}
