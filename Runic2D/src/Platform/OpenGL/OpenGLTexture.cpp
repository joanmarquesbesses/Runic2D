#include "R2Dpch.h"
#include "OpenGLTexture.h"

#include "stb_image.h"
#include "Runic2D/Core/Threading/BackgroundTaskSystem.h"
#include "Runic2D/Core/App/Application.h"

#include <glad/glad.h>

namespace Runic2D {

	namespace Utils {

		static GLenum RunicImageFormatToGLDataFormat(ImageFormat format)
		{
			switch (format)
			{
			case ImageFormat::R8:    return GL_RED;
			case ImageFormat::RGB8:  return GL_RGB;
			case ImageFormat::RGBA8: return GL_RGBA;
			}

			R2D_CORE_ASSERT(false);
			return 0;
		}

		static GLenum RunicImageFormatToGLInternalFormat(ImageFormat format)
		{
			switch (format)
			{
			case ImageFormat::R8:    return GL_R8;
			case ImageFormat::RGB8:  return GL_RGB8;
			case ImageFormat::RGBA8: return GL_RGBA8;
			}

			R2D_CORE_ASSERT(false);
			return 0;
		}

		static void ApplyTextureParameters(uint32_t rendererID, TextureFilter filter, TextureWrap wrap, bool hasMips)
		{
			GLenum minFilter = GL_NEAREST;
			GLenum magFilter = GL_NEAREST;

			if (filter == TextureFilter::Linear)
			{
				minFilter = hasMips ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR;
				magFilter = GL_LINEAR;
			}
			else
			{
				minFilter = hasMips ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST;
				magFilter = GL_NEAREST;
			}

			GLenum wrapMode = (wrap == TextureWrap::ClampToEdge) ? GL_CLAMP_TO_EDGE : GL_REPEAT;

			glTextureParameteri(rendererID, GL_TEXTURE_MIN_FILTER, minFilter);
			glTextureParameteri(rendererID, GL_TEXTURE_MAG_FILTER, magFilter);
			glTextureParameteri(rendererID, GL_TEXTURE_WRAP_S, wrapMode);
			glTextureParameteri(rendererID, GL_TEXTURE_WRAP_T, wrapMode);
		}

	}

	OpenGLTexture2D::OpenGLTexture2D(const TextureSpecification& specification)
		: m_Specification(specification), m_Width(m_Specification.Width), m_Height(m_Specification.Height)
	{
		R2D_PROFILE_FUNCTION();

		m_InternalFormat = Utils::RunicImageFormatToGLInternalFormat(m_Specification.Format);
		m_DataFormat = Utils::RunicImageFormatToGLDataFormat(m_Specification.Format);

		GLsizei levels = m_Specification.GenerateMips
			? (1 + (GLsizei)std::floor(std::log2(std::max(m_Width, m_Height))))
			: 1;

		glCreateTextures(GL_TEXTURE_2D, 1, &m_RendererID);
		glTextureStorage2D(m_RendererID, levels, m_InternalFormat, m_Width, m_Height);

		Utils::ApplyTextureParameters(m_RendererID, m_Specification.Filter, m_Specification.Wrap, m_Specification.GenerateMips);

		if (m_DataFormat == GL_RED)
		{
			GLint swizzleMask[] = { GL_RED, GL_RED, GL_RED, GL_ONE };
			glTextureParameteriv(m_RendererID, GL_TEXTURE_SWIZZLE_RGBA, swizzleMask);
		}
	}

	OpenGLTexture2D::OpenGLTexture2D(const std::string& path, TextureFilter filter, bool generateMips)
		: m_Path(path), m_Width(1), m_Height(1)
	{
		R2D_PROFILE_FUNCTION();

		m_Specification.Filter = filter;
		m_Specification.Wrap = TextureWrap::Repeat;
		m_Specification.GenerateMips = generateMips;

		int w = 1, h = 1, channels = 4;
		if (stbi_info(path.c_str(), &w, &h, &channels))
		{
			m_Width = w;
			m_Height = h;
		}

		// 1. Create a 1x1 white texture synchronously on the main thread (Placeholder)
		m_InternalFormat = GL_RGBA8;
		m_DataFormat = GL_RGBA;

		glCreateTextures(GL_TEXTURE_2D, 1, &m_RendererID);
		glTextureStorage2D(m_RendererID, 1, m_InternalFormat, 1, 1);

		Utils::ApplyTextureParameters(m_RendererID, filter, TextureWrap::Repeat, false);

		uint32_t whiteTextureData = 0xffffffff;
		glTextureSubImage2D(m_RendererID, 0, 0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &whiteTextureData);

		// 2. Dispatch a job to load the actual image from disk without blocking
		BackgroundTaskSystem::Execute([this, path, filter, generateMips]() {
			int width, height, channels;
			stbi_set_flip_vertically_on_load(true);
			stbi_uc* data = stbi_load(path.c_str(), &width, &height, &channels, 0);

			if (data) {
				// 3. Submit back to main thread to upload the pixels to OpenGL
				Application::Get().SubmitToMainThread([this, data, width, height, channels, filter, generateMips]() {
					m_Width = width;
					m_Height = height;

					if (channels == 4) {
						m_InternalFormat = GL_RGBA8;
						m_DataFormat = GL_RGBA;
					}
					else if (channels == 3) {
						m_InternalFormat = GL_RGB8;
						m_DataFormat = GL_RGB;
					}
					else if (channels == 1) {
						m_InternalFormat = GL_R8;
						m_DataFormat = GL_RED;
					}
					else {
						// 2 canals (ex: gray+alpha): expandim o tractem segons calgui; per seguretat alliberem si no és estàndard
						R2D_CORE_WARN("Texture '{0}' té {1} canals no suportats directament", m_Path, channels);
						stbi_image_free(data);
						return;
					}

					glDeleteTextures(1, &m_RendererID);

					GLsizei levels = generateMips
						? (1 + (GLsizei)std::floor(std::log2(std::max(m_Width, m_Height))))
						: 1;

					glCreateTextures(GL_TEXTURE_2D, 1, &m_RendererID);
					glTextureStorage2D(m_RendererID, levels, m_InternalFormat, m_Width, m_Height);

					Utils::ApplyTextureParameters(m_RendererID, filter, TextureWrap::Repeat, generateMips);

					if (m_DataFormat == GL_RED)
					{
						GLint swizzleMask[] = { GL_RED, GL_RED, GL_RED, GL_ONE };
						glTextureParameteriv(m_RendererID, GL_TEXTURE_SWIZZLE_RGBA, swizzleMask);
					}

					glTextureSubImage2D(m_RendererID, 0, 0, 0, m_Width, m_Height, m_DataFormat, GL_UNSIGNED_BYTE, data);

					if (generateMips)
						glGenerateTextureMipmap(m_RendererID);

					stbi_image_free(data);
					});
			}
			else {
				R2D_CORE_WARN("Failed to async load texture: {0}", path);
			}
		});
	}

	OpenGLTexture2D::OpenGLTexture2D(uint32_t rendererID, uint32_t width, uint32_t height)
		: m_Width(width), m_Height(height), m_RendererID(rendererID)
	{
		m_InternalFormat = GL_RGBA8; 
		m_DataFormat = GL_RGBA;
		m_IsWrapper = true;
	}

	OpenGLTexture2D::~OpenGLTexture2D()
	{
		R2D_PROFILE_FUNCTION();
		if (!m_IsWrapper)
		{
			glDeleteTextures(1, &m_RendererID);
		}
	}

	void OpenGLTexture2D::Bind(uint32_t slot) const
	{
		glActiveTexture(GL_TEXTURE0 + slot);
		glBindTexture(GL_TEXTURE_2D, m_RendererID);
	}

	void OpenGLTexture2D::Unbind() const
	{
		glBindTexture(GL_TEXTURE_2D, 0);
	}

	void OpenGLTexture2D::SetData(void* data, uint32_t size)
	{
		uint32_t bpp = 4;
		if (m_DataFormat == GL_RGB) bpp = 3;
		else if (m_DataFormat == GL_RED) bpp = 1;

		R2D_CORE_ASSERT(size == m_Width * m_Height * bpp, "Data must be entire texture!");
		glTextureSubImage2D(m_RendererID, 0, 0, 0, m_Width, m_Height, m_DataFormat, GL_UNSIGNED_BYTE, data);

		if (m_Specification.GenerateMips)
			glGenerateTextureMipmap(m_RendererID);
	}
}
