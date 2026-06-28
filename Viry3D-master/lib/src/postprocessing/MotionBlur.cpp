#include "MotionBlur.h"
#include "graphics/Camera.h"
#include "graphics/Material.h"
#include "graphics/RenderTarget.h"

namespace Viry3D
{
    MotionBlur::MotionBlur()
    {
        m_material = RefMake<Material>(Shader::Find("PostProcessing/MotionBlur"));
    }

    MotionBlur::~MotionBlur()
    {
        m_material.reset();
    }

    void MotionBlur::OnRenderImage(const Ref<RenderTarget>& src, const Ref<RenderTarget>& dst)
    {
        m_material->SetVector("u_blur_params", Vector4(m_strength, (float)m_samples, 0, 0));
        m_material->SetVector("u_velocity", m_velocity);
        m_material->SetTexture(MaterialProperty::TEXTURE, src->color);
        Camera::Blit(src, dst, m_material, 0);
    }
}
