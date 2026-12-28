#include "R2Dpch.h"
#include "Runic2D/Renderer/Pipeline/PostProcessing.h"

#include "Runic2D/Renderer/Core/RenderCommand.h"
#include "Runic2D/Renderer/Core/Buffer.h"
#include "Runic2D/Assets/ResourceManager.h"

namespace Runic2D {

    Ref<FrameBuffer> PostProcessing::s_PingPongFBO[2];
    Ref<Texture2D> PostProcessing::s_PingPongTextures[2];
    uint32_t PostProcessing::s_BloomWidth = 0;
    uint32_t PostProcessing::s_BloomHeight = 0;

    Ref<FrameBuffer> PostProcessing::s_CompositeFBO;
    Ref<Texture2D> PostProcessing::s_CompositeTexture;

    Ref<FrameBuffer> PostProcessing::s_SMAAEdgesFBO;
    Ref<Texture2D> PostProcessing::s_SMAAEdgesTexture;
    Ref<FrameBuffer> PostProcessing::s_SMAABlendFBO;
    Ref<Texture2D> PostProcessing::s_SMAABlendTexture;

    uint32_t PostProcessing::s_AAWidth = 0;
    uint32_t PostProcessing::s_AAHeight = 0;

    Ref<Shader> PostProcessing::s_PostProcessShader;
    Ref<Shader> PostProcessing::s_BlurShader;
    Ref<Shader> PostProcessing::s_FXAAShader;
    Ref<Shader> PostProcessing::s_SMAAEdgeShader;
    Ref<Shader> PostProcessing::s_SMAAWeightsShader;
    Ref<Shader> PostProcessing::s_SMAABlendShader;

    Ref<VertexArray> PostProcessing::s_FullscreenQuadVAO;

    void PostProcessing::Init()
    {
        s_PostProcessShader = ResourceManager::Get<Shader>("Resources/Shaders/PostProcess.glsl");
        s_BlurShader = ResourceManager::Get<Shader>("Resources/Shaders/Blur.glsl");
        s_FXAAShader = ResourceManager::Get<Shader>("Resources/Shaders/FXAA.glsl");
        s_SMAAEdgeShader = ResourceManager::Get<Shader>("Resources/Shaders/SMAA_Edge.glsl");
        s_SMAAWeightsShader = ResourceManager::Get<Shader>("Resources/Shaders/SMAA_Weights.glsl");
        s_SMAABlendShader = ResourceManager::Get<Shader>("Resources/Shaders/SMAA_Blend.glsl");

        FrameBufferSpecification fbSpec;
        fbSpec.Attachments = { FramebufferTextureFormat::RGBA16F, FramebufferTextureFormat::Depth };
        fbSpec.Width = 1280;
        fbSpec.Height = 720;

        s_PingPongFBO[0] = FrameBuffer::Create(fbSpec);
        s_PingPongFBO[1] = FrameBuffer::Create(fbSpec);

        s_PingPongTextures[0] = Texture2D::Create(s_PingPongFBO[0]->GetColorAttachmentRendererID(), fbSpec.Width, fbSpec.Height);
        s_PingPongTextures[1] = Texture2D::Create(s_PingPongFBO[1]->GetColorAttachmentRendererID(), fbSpec.Width, fbSpec.Height);

        s_FullscreenQuadVAO = VertexArray::Create();

        float quadVertices[] = {
            -1.0f, -1.0f,  0.0f, 0.0f,
             1.0f, -1.0f,  1.0f, 0.0f,
             1.0f,  1.0f,  1.0f, 1.0f,
            -1.0f,  1.0f,  0.0f, 1.0f
        };

        Ref<VertexBuffer> quadVBO = VertexBuffer::Create(quadVertices, sizeof(quadVertices));
        quadVBO->SetLayout({
            { ShaderDataType::Float2, "a_Position" },
            { ShaderDataType::Float2, "a_TexCoord" }
            });

        s_FullscreenQuadVAO->AddVertexBuffer(quadVBO);

        uint32_t quadIndices[] = { 0, 1, 2, 2, 3, 0 };
        Ref<IndexBuffer> quadIBO = IndexBuffer::Create(quadIndices, sizeof(quadIndices) / sizeof(uint32_t));
        s_FullscreenQuadVAO->SetIndexBuffer(quadIBO);
    }

    void PostProcessing::Shutdown()
    {
        s_FullscreenQuadVAO = nullptr;
        s_PingPongTextures[0] = nullptr;
        s_PingPongTextures[1] = nullptr;
        s_PingPongFBO[0] = nullptr;
        s_PingPongFBO[1] = nullptr;
        s_BloomWidth = 0;
        s_BloomHeight = 0;

        s_CompositeTexture = nullptr;
        s_CompositeFBO = nullptr;
        s_SMAAEdgesTexture = nullptr;
        s_SMAAEdgesFBO = nullptr;
        s_SMAABlendTexture = nullptr;
        s_SMAABlendFBO = nullptr;
        s_AAWidth = 0;
        s_AAHeight = 0;

        s_PostProcessShader = nullptr;
        s_BlurShader = nullptr;
        s_FXAAShader = nullptr;
        s_SMAAEdgeShader = nullptr;
        s_SMAAWeightsShader = nullptr;
        s_SMAABlendShader = nullptr;
    }

    void PostProcessing::EnsureAAResources(uint32_t width, uint32_t height, bool needSMAA)
    {
        if (width == 0 || height == 0)
            return;

        if (!s_CompositeFBO)
        {
            FrameBufferSpecification compSpec;
            compSpec.Attachments = { FramebufferTextureFormat::RGBA16F };
            compSpec.Width = width;
            compSpec.Height = height;
            s_CompositeFBO = FrameBuffer::Create(compSpec);
            s_CompositeTexture = Texture2D::Create(s_CompositeFBO->GetColorAttachmentRendererID(), width, height);
            s_AAWidth = width;
            s_AAHeight = height;
        }
        else if (s_AAWidth != width || s_AAHeight != height)
        {
            s_CompositeFBO->Resize(width, height);
            s_CompositeTexture = Texture2D::Create(s_CompositeFBO->GetColorAttachmentRendererID(), width, height);
            if (s_SMAAEdgesFBO)
            {
                s_SMAAEdgesFBO->Resize(width, height);
                s_SMAAEdgesTexture = Texture2D::Create(s_SMAAEdgesFBO->GetColorAttachmentRendererID(), width, height);
            }
            if (s_SMAABlendFBO)
            {
                s_SMAABlendFBO->Resize(width, height);
                s_SMAABlendTexture = Texture2D::Create(s_SMAABlendFBO->GetColorAttachmentRendererID(), width, height);
            }
            s_AAWidth = width;
            s_AAHeight = height;
        }

        if (needSMAA && (!s_SMAAEdgesFBO || !s_SMAABlendFBO))
        {
            FrameBufferSpecification aaSpec;
            aaSpec.Attachments = { FramebufferTextureFormat::RGBA8 };
            aaSpec.Width = width;
            aaSpec.Height = height;

            s_SMAAEdgesFBO = FrameBuffer::Create(aaSpec);
            s_SMAAEdgesTexture = Texture2D::Create(s_SMAAEdgesFBO->GetColorAttachmentRendererID(), width, height);

            s_SMAABlendFBO = FrameBuffer::Create(aaSpec);
            s_SMAABlendTexture = Texture2D::Create(s_SMAABlendFBO->GetColorAttachmentRendererID(), width, height);
        }
    }

    void PostProcessing::EnsureBloomResources(uint32_t width, uint32_t height, int downsample)
    {
        if (width == 0 || height == 0)
            return;

        int clampedDownsample = (downsample == 4) ? 4 : ((downsample == 1) ? 1 : 2);
        uint32_t targetW = std::max(1u, width / (uint32_t)clampedDownsample);
        uint32_t targetH = std::max(1u, height / (uint32_t)clampedDownsample);

        if (s_PingPongFBO[0] && s_PingPongFBO[1] && s_BloomWidth == targetW && s_BloomHeight == targetH)
            return;

        s_PingPongFBO[0]->Resize(targetW, targetH);
        s_PingPongFBO[1]->Resize(targetW, targetH);

        s_PingPongTextures[0] = Texture2D::Create(s_PingPongFBO[0]->GetColorAttachmentRendererID(), targetW, targetH);
        s_PingPongTextures[1] = Texture2D::Create(s_PingPongFBO[1]->GetColorAttachmentRendererID(), targetW, targetH);

        s_BloomWidth = targetW;
        s_BloomHeight = targetH;
    }

    void PostProcessing::OnWindowResize(uint32_t width, uint32_t height)
    {
        if (width == 0 || height == 0) return;

        s_BloomWidth = 0;
        s_BloomHeight = 0;

        if (s_CompositeFBO)
        {
            s_CompositeFBO->Resize(width, height);
            s_CompositeTexture = Texture2D::Create(s_CompositeFBO->GetColorAttachmentRendererID(), width, height);
        }
        if (s_SMAAEdgesFBO)
        {
            s_SMAAEdgesFBO->Resize(width, height);
            s_SMAAEdgesTexture = Texture2D::Create(s_SMAAEdgesFBO->GetColorAttachmentRendererID(), width, height);
        }
        if (s_SMAABlendFBO)
        {
            s_SMAABlendFBO->Resize(width, height);
            s_SMAABlendTexture = Texture2D::Create(s_SMAABlendFBO->GetColorAttachmentRendererID(), width, height);
        }
        s_AAWidth = width;
        s_AAHeight = height;
    }

    Ref<Texture2D> PostProcessing::ApplyBlur(const Ref<Texture2D>& texture, int iterations, float threshold, int downsample)
    {
        if (!texture)
            return nullptr;

        EnsureBloomResources(texture->GetWidth(), texture->GetHeight(), downsample);
        int originalFBO = RenderCommand::GetBoundFramebuffer();

        RenderCommand::SetCullMode(CullMode::None);
        RenderCommand::SetDepthTest(false);
        RenderCommand::SetBlendMode(BlendMode::None);

        bool horizontal = true, first_iteration = true;

        s_BlurShader->Bind();
        s_BlurShader->SetInt("u_Image", 0);

        for (int i = 0; i < iterations; i++)
        {
            s_PingPongFBO[horizontal]->Bind();

            RenderCommand::SetDepthMask(true);
            RenderCommand::SetClearColor({ 0.0f, 0.0f, 0.0f, 1.0f });
            RenderCommand::Clear();
            RenderCommand::SetDepthMask(false);

            auto& fboSpec = s_PingPongFBO[horizontal]->GetSpecification();
            RenderCommand::SetViewport(0, 0, fboSpec.Width, fboSpec.Height);

            s_BlurShader->SetInt("u_Horizontal", horizontal);
            s_BlurShader->SetFloat("u_Threshold", first_iteration ? threshold : 0.0f);

            if (first_iteration)
                texture->Bind(0);
            else
                s_PingPongTextures[!horizontal]->Bind(0);

            RenderCommand::DrawIndexed(s_FullscreenQuadVAO);

            horizontal = !horizontal;
            first_iteration = false;
        }

        RenderCommand::BindFramebuffer(originalFBO);
        RenderCommand::SetBlendMode(BlendMode::Alpha);
        RenderCommand::SetDepthMask(true);
        RenderCommand::SetDepthTest(true);

        return s_PingPongTextures[!horizontal];
    }

    void PostProcessing::Render(const Ref<Texture2D>& baseTexture, const PostProcessSettings& settings)
    {
        if (!baseTexture)
            return;

        int originalFBO = RenderCommand::GetBoundFramebuffer();
        uint32_t width = baseTexture->GetWidth();
        uint32_t height = baseTexture->GetHeight();

        bool bloomActive = settings.BloomEnabled && settings.BloomIterations > 0 && settings.BloomIntensity > 0.0f;
        Ref<Texture2D> bloomTex = baseTexture;
        float finalIntensity = 0.0f;

        if (bloomActive)
        {
            bloomTex = ApplyBlur(baseTexture, settings.BloomIterations, settings.BloomThreshold, settings.BloomDownsample);
            finalIntensity = settings.BloomIntensity;
        }

        RenderCommand::SetCullMode(CullMode::None);
        RenderCommand::SetDepthTest(false);
        RenderCommand::SetDepthMask(false);
        RenderCommand::SetBlendMode(BlendMode::None);

        // Sense Anti-Aliasing: sortida directa al FBO destí
        if (settings.AAMode == AntiAliasingMode::None)
        {
            RenderCommand::BindFramebuffer(originalFBO);
            RenderCommand::SetViewport(0, 0, width, height);

            s_PostProcessShader->Bind();
            s_PostProcessShader->SetInt("u_SceneTexture", 0);
            s_PostProcessShader->SetInt("u_BloomTexture", 1);
            s_PostProcessShader->SetFloat("u_BloomIntensity", finalIntensity);

            baseTexture->Bind(0);
            bloomTex->Bind(1);
            RenderCommand::DrawIndexed(s_FullscreenQuadVAO);

            RenderCommand::SetBlendMode(BlendMode::Alpha);
            RenderCommand::SetDepthMask(true);
            RenderCommand::SetDepthTest(true);
            return;
        }

        // Amb Anti-Aliasing: si hi ha Bloom, combinem primer a s_CompositeFBO; si no, llegim baseTexture directe
        EnsureAAResources(width, height, settings.AAMode == AntiAliasingMode::SMAA);
        Ref<Texture2D> aaInputTex = baseTexture;

        if (bloomActive && s_CompositeFBO && s_CompositeTexture)
        {
            s_CompositeFBO->Bind();
            RenderCommand::SetViewport(0, 0, width, height);

            s_PostProcessShader->Bind();
            s_PostProcessShader->SetInt("u_SceneTexture", 0);
            s_PostProcessShader->SetInt("u_BloomTexture", 1);
            s_PostProcessShader->SetFloat("u_BloomIntensity", finalIntensity);

            baseTexture->Bind(0);
            bloomTex->Bind(1);
            RenderCommand::DrawIndexed(s_FullscreenQuadVAO);

            aaInputTex = s_CompositeTexture;
        }

        if (settings.AAMode == AntiAliasingMode::FXAA && s_FXAAShader)
        {
            RenderCommand::BindFramebuffer(originalFBO);
            RenderCommand::SetViewport(0, 0, width, height);

            s_FXAAShader->Bind();
            s_FXAAShader->SetInt("u_Texture", 0);
            s_FXAAShader->SetFloat("u_EdgeThreshold", settings.AAEdgeThreshold);
            s_FXAAShader->SetFloat("u_SubpixelBlend", settings.AASubpixelBlend);

            aaInputTex->Bind(0);
            RenderCommand::DrawIndexed(s_FullscreenQuadVAO);
        }
        else if (settings.AAMode == AntiAliasingMode::SMAA && s_SMAAEdgeShader && s_SMAAWeightsShader && s_SMAABlendShader)
        {
            // Pas 1: Detecció de vores
            s_SMAAEdgesFBO->Bind();
            RenderCommand::SetViewport(0, 0, width, height);
            RenderCommand::SetClearColor({ 0.0f, 0.0f, 0.0f, 1.0f });
            RenderCommand::Clear();

            s_SMAAEdgeShader->Bind();
            s_SMAAEdgeShader->SetInt("u_ColorTexture", 0);
            s_SMAAEdgeShader->SetFloat("u_EdgeThreshold", settings.AAEdgeThreshold);
            aaInputTex->Bind(0);
            RenderCommand::DrawIndexed(s_FullscreenQuadVAO);

            // Pas 2: Càlcul de pesos morfològics
            s_SMAABlendFBO->Bind();
            RenderCommand::SetViewport(0, 0, width, height);
            RenderCommand::SetClearColor({ 0.0f, 0.0f, 0.0f, 0.0f });
            RenderCommand::Clear();

            s_SMAAWeightsShader->Bind();
            s_SMAAWeightsShader->SetInt("u_EdgesTexture", 0);
            s_SMAAWeightsShader->SetFloat("u_SubpixelBlend", settings.AASubpixelBlend);
            s_SMAAEdgesTexture->Bind(0);
            RenderCommand::DrawIndexed(s_FullscreenQuadVAO);

            // Pas 3: Mescla final sobre el framebuffer destí
            RenderCommand::BindFramebuffer(originalFBO);
            RenderCommand::SetViewport(0, 0, width, height);

            s_SMAABlendShader->Bind();
            s_SMAABlendShader->SetInt("u_ColorTexture", 0);
            s_SMAABlendShader->SetInt("u_BlendTexture", 1);
            aaInputTex->Bind(0);
            s_SMAABlendTexture->Bind(1);
            RenderCommand::DrawIndexed(s_FullscreenQuadVAO);
        }

        RenderCommand::SetBlendMode(BlendMode::Alpha);
        RenderCommand::SetDepthMask(true);
        RenderCommand::SetDepthTest(true);
    }
}