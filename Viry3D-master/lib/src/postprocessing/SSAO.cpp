/*
* Viry3D
* Screen Space Ambient Occlusion post-processing effect
*/

#include "SSAO.h"
#include "graphics/Camera.h"
#include "graphics/Material.h"
#include "graphics/RenderTarget.h"

namespace Viry3D
{
    SSAO::SSAO()
    {
        m_material = RefMake<Material>(Shader::Find("PostProcessing/SSAO"));
    }

    SSAO::~SSAO()
    {
        m_material.reset();
    }

    //  KNOWN BROKEN on the Metal backend: enabling this pass distorts the framing
    //  of the whole image, on its own and in any combination. Every other post
    //  pass (tonemap, bloom, FXAA) renders correctly, so the fault is specific to
    //  this one. Already ruled out by bisection:
    //    - the half-resolution intermediate targets (still wrong at full res)
    //    - the HDR half-float chain (still wrong with the chain in LDR)
    //    - a stale swap chain surface height (fixed separately, did not help)
    //  What remains untested is this being the only pass that samples the depth
    //  attachment, whose format carries a stencil component on macOS.
    void SSAO::OnRenderImage(const Ref<RenderTarget>& src, const Ref<RenderTarget>& dst)
    {
        enum Pass
        {
            AO = 0,
            BlurH,
            BlurV,
            Composite,
        };

        int w = src->key.width;
        int h = src->key.height;
        int half_w = w / 2;
        int half_h = h / 2;
        if (half_w < 1) half_w = 1;
        if (half_h < 1) half_h = 1;

        m_material->SetVector("u_ao_params", Vector4(m_radius, m_bias, m_intensity, 0));
        m_material->SetVector("u_proj_params", Vector4(m_near_clip, m_far_clip, (float)w, (float)h));

        // Pass 0: Generate AO at half resolution
        auto ao_rt = RenderTarget::GetTemporaryRenderTarget(
            half_w, half_h,
            TextureFormat::R8G8B8A8,
            TextureFormat::None,
            FilterMode::Linear,
            SamplerAddressMode::ClampToEdge,
            filament::backend::TargetBufferFlags::COLOR);

        auto depth_tex = this->GetCameraDepthTexture();
        if (depth_tex)
        {
            m_material->SetTexture("u_depth_texture", depth_tex);
        }
        Camera::Blit(src, ao_rt, m_material, (int)Pass::AO);

        // Pass 1: Horizontal blur
        auto blur_h_rt = RenderTarget::GetTemporaryRenderTarget(
            half_w, half_h,
            TextureFormat::R8G8B8A8,
            TextureFormat::None,
            FilterMode::Linear,
            SamplerAddressMode::ClampToEdge,
            filament::backend::TargetBufferFlags::COLOR);

        m_material->SetTexture(MaterialProperty::TEXTURE, ao_rt->color);
        Camera::Blit(ao_rt, blur_h_rt, m_material, (int)Pass::BlurH);

        // Pass 2: Vertical blur
        auto blur_v_rt = RenderTarget::GetTemporaryRenderTarget(
            half_w, half_h,
            TextureFormat::R8G8B8A8,
            TextureFormat::None,
            FilterMode::Linear,
            SamplerAddressMode::ClampToEdge,
            filament::backend::TargetBufferFlags::COLOR);

        m_material->SetTexture(MaterialProperty::TEXTURE, blur_h_rt->color);
        Camera::Blit(blur_h_rt, blur_v_rt, m_material, (int)Pass::BlurV);

        // Pass 3: Composite AO onto scene
        m_material->SetTexture(MaterialProperty::TEXTURE, src->color);
        m_material->SetTexture("u_ao_texture", blur_v_rt->color);
        Camera::Blit(src, dst, m_material, (int)Pass::Composite);

        // Cleanup
        RenderTarget::ReleaseTemporaryRenderTarget(ao_rt);
        RenderTarget::ReleaseTemporaryRenderTarget(blur_h_rt);
        RenderTarget::ReleaseTemporaryRenderTarget(blur_v_rt);
    }
}
