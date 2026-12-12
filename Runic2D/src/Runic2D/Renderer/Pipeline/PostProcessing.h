#pragma once

#include "Runic2D/Renderer/Core/FrameBuffer.h"
#include "Runic2D/Renderer/Core/Shader.h"
#include "Runic2D/Renderer/Core/VertexArray.h"
#include "Runic2D/Renderer/Core/Texture.h"

namespace Runic2D {

    class RUNIC_API PostProcessing
    {
    public:
        static void Init();
        static void Shutdown();

        static void OnWindowResize(uint32_t width, uint32_t height);

        static Ref<Texture2D> ApplyBlur(const Ref<Texture2D>& texture, int iterations = 10, float threshold = 0.0f);

        static void Render(const Ref<Texture2D>& baseTexture, bool bloomEnabled = true, int bloomIterations = 10, float bloomIntensity = 2.5f, 
            float bloomThreshold = 1.0f);

    private:
        static Ref<FrameBuffer> s_PingPongFBO[2];
        static Ref<Texture2D> s_PingPongTextures[2];

        static Ref<Shader> s_PostProcessShader;
        static Ref<Shader> s_BlurShader;

        static Ref<VertexArray> s_FullscreenQuadVAO;
    };

}