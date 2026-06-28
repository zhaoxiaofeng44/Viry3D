#pragma once

#include "PostProcessing.h"
#include "math/Vector4.h"

namespace Viry3D
{
    class Material;

    class MotionBlur : public PostProcessing
    {
    public:
        MotionBlur();
        virtual ~MotionBlur();
        virtual void OnRenderImage(const Ref<RenderTarget>& src, const Ref<RenderTarget>& dst);
        void SetStrength(float strength) { m_strength = strength; }
        void SetSamples(int samples) { m_samples = samples; }
        void SetVelocity(const Vector4& velocity) { m_velocity = velocity; }

    private:
        Ref<Material> m_material;
        float m_strength = 0.02f;
        int m_samples = 8;
        Vector4 m_velocity;
    };
}
