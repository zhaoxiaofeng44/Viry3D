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

#include "PostProcessing.h"

namespace Viry3D
{
	class Material;

	//	HDR -> LDR: ACES tonemap + exposure + saturation/contrast + vignette + grain + chromatic aberration
	class Tonemapping : public PostProcessing
	{
	public:
		Tonemapping();
		virtual ~Tonemapping();
		void SetExposure(float exposure) { m_exposure = exposure; }
		float GetExposure() const { return m_exposure; }
		void SetSaturation(float saturation) { m_saturation = saturation; }
		void SetContrast(float contrast) { m_contrast = contrast; }
		void SetVignette(float intensity) { m_vignette = intensity; }
		void SetGrain(float intensity) { m_grain = intensity; }
		void SetChromaticAberration(float amount) { m_chromatic_aberration = amount; }
		virtual void OnRenderImage(const Ref<RenderTarget>& src, const Ref<RenderTarget>& dst);

	private:
		Ref<Material> m_material;
		float m_exposure = 1.0f;
		float m_saturation = 1.0f;
		float m_contrast = 1.0f;
		float m_vignette = 0.25f;
		float m_grain = 0.0f;
		float m_chromatic_aberration = 0.0f;
	};
}
