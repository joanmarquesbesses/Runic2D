#include "R2Dpch.h"
#include "Runic2D/Renderer/Pipeline/PostProcessing.h"

#include "Runic2D/Renderer/Core/RenderCommand.h"
#include "Runic2D/Renderer/Core/Buffer.h"
#include "Runic2D/Assets/ResourceManager.h"

namespace Runic2D {

    Ref<FrameBuffer> PostProcessing::s_PingPongFBO[2];
    Ref<Texture2D> PostProcessing::s_PingPongTextures[2];
    Ref<Shader> PostProcessing::s_PostProcessShader;
    Ref<Shader> PostProcessing::s_BlurShader;
    Ref<VertexArray> PostProcessing::s_FullscreenQuadVAO;

    static uint32_t s_EmptyVAO = 0;

    void PostProcessing::Init()
    {
        s_PostProcessShader = ResourceManager::Get<Shader>("Resources/Shaders/PostProcess.glsl");
        s_BlurShader = ResourceManager::Get<Shader>("Resources/Shaders/Blur.glsl");        
        // 1. FBOs HDR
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
        s_PostProcessShader = nullptr;
        s_BlurShader = nullptr;
    }

    void PostProcessing::OnWindowResize(uint32_t width, uint32_t height)
    {
        if (width == 0 || height == 0) return;

        s_PingPongFBO[0]->Resize(width, height);
        s_PingPongFBO[1]->Resize(width, height);

        s_PingPongTextures[0] = Texture2D::Create(s_PingPongFBO[0]->GetColorAttachmentRendererID(), width, height);
        s_PingPongTextures[1] = Texture2D::Create(s_PingPongFBO[1]->GetColorAttachmentRendererID(), width, height);
    }

    Ref<Texture2D> PostProcessing::ApplyBlur(const Ref<Texture2D>& texture, int iterations, float threshold)
    {
        int originalFBO = RenderCommand::GetBoundFramebuffer();

        RenderCommand::SetCullMode(CullMode::None);
        RenderCommand::SetDepthTest(false);
        RenderCommand::SetBlendMode(BlendMode::Alpha);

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

            if (first_iteration) {
                texture->Bind(0);
            }
            else {
                s_PingPongTextures[!horizontal]->Bind(0);
            }

            RenderCommand::DrawIndexed(s_FullscreenQuadVAO);

            horizontal = !horizontal;
            first_iteration = false;
        }

        RenderCommand::BindFramebuffer(originalFBO);
        RenderCommand::SetDepthMask(true);
        RenderCommand::SetDepthTest(true);

        return s_PingPongTextures[!horizontal];
    }

    void PostProcessing::Render(const Ref<Texture2D>& baseTexture, bool bloomEnabled, int bloomIterations, float bloomIntensity, float bloomThreshold)
    {
        int originalFBO = RenderCommand::GetBoundFramebuffer();

        Ref<Texture2D> bloomTex = baseTexture;
        float finalIntensity = 0.0f;

        if (bloomEnabled && bloomIterations > 0 && bloomIntensity > 0.0f)
        {
            bloomTex = ApplyBlur(baseTexture, bloomIterations, bloomThreshold);
            finalIntensity = bloomIntensity;
        }

        RenderCommand::BindFramebuffer(originalFBO);
        RenderCommand::SetViewport(0, 0, baseTexture->GetWidth(), baseTexture->GetHeight());

        RenderCommand::SetCullMode(CullMode::None);
        RenderCommand::SetDepthTest(false);
        RenderCommand::SetDepthMask(false);
        RenderCommand::SetBlendMode(BlendMode::Alpha);

        s_PostProcessShader->Bind();
        s_PostProcessShader->SetInt("u_SceneTexture", 0);
        s_PostProcessShader->SetInt("u_BloomTexture", 1);
        s_PostProcessShader->SetFloat("u_BloomIntensity", finalIntensity);

        baseTexture->Bind(0);
        bloomTex->Bind(1);
        RenderCommand::DrawIndexed(s_FullscreenQuadVAO);

        RenderCommand::SetDepthMask(true);
        RenderCommand::SetDepthTest(true);
    }
}