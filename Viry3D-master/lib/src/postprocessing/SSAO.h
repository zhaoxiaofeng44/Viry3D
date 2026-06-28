/*
* Viry3D
* Screen Space Ambient Occlusion post-processing effect
*/

#pragma once

#include "PostProcessing.h"

namespace Viry3D
{
    class Material;

    class SSAO : public PostProcessing
    {
    public:
        SSAO();
        virtual ~SSAO();
        virtual void OnRenderImage(const Ref<RenderTarget>& src, const Ref<RenderTarget>& dst);
        void SetRadius(float radius) { m_radius = radius; }
        void SetBias(float bias) { m_bias = bias; }
        void SetIntensity(float intensity) { m_intensity = intensity; }
        void SetNearClip(float near_clip) { m_near_clip = near_clip; }
        void SetFarClip(float far_clip) { m_far_clip = far_clip; }

    private:
        Ref<Material> m_material;
        float m_radius = 0.5f;
        float m_bias = 0.025f;
        float m_intensity = 1.5f;
        float m_near_clip = 0.1f;
        float m_far_clip = 100.0f;
    };
}
