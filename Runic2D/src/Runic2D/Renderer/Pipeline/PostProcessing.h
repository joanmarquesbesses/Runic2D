#pragma once

#include "Runic2D/Renderer/Core/FrameBuffer.h"
#include "Runic2D/Renderer/Core/Shader.h"
#include "Runic2D/Renderer/Core/VertexArray.h"
#include "Runic2D/Renderer/Core/Texture.h"
#include "Runic2D/Renderer/Pipeline/SceneRenderer.h"

namespace Runic2D {

    class RUNIC_API PostProcessing
    {
    public:
        static void Init();
        static void Shutdown();

        static void OnWindowResize(uint32_t width, uint32_t height);

        static Ref<Texture2D> ApplyBlur(const Ref<Texture2D>& texture, int iterations = 10, float threshold = 0.0f, int downsample = 1);

        static void Render(const Ref<Texture2D>& baseTexture, const PostProcessSettings& settings);

    private:
        static void EnsureBloomResources(uint32_t width, uint32_t height, int downsample);
        static void EnsureAAResources(uint32_t width, uint32_t height, bool needSMAA);

    private:
        static Ref<FrameBuffer> s_PingPongFBO[2];
        static Ref<Texture2D> s_PingPongTextures[2];
        static uint32_t s_BloomWidth;
        static uint32_t s_BloomHeight;

        static Ref<FrameBuffer> s_CompositeFBO;
        static Ref<Texture2D> s_CompositeTexture;

        static Ref<FrameBuffer> s_SMAAEdgesFBO;
        static Ref<Texture2D> s_SMAAEdgesTexture;
        static Ref<FrameBuffer> s_SMAABlendFBO;
        static Ref<Texture2D> s_SMAABlendTexture;

        static uint32_t s_AAWidth;
        static uint32_t s_AAHeight;

        static Ref<Shader> s_PostProcessShader;
        static Ref<Shader> s_BlurShader;
        static Ref<Shader> s_FXAAShader;
        static Ref<Shader> s_SMAAEdgeShader;
        static Ref<Shader> s_SMAAWeightsShader;
        static Ref<Shader> s_SMAABlendShader;

        static Ref<VertexArray> s_FullscreenQuadVAO;
    };

}