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
				case ImageFormat::R8:      return GL_RED;
				case ImageFormat::RGB8:    return GL_RGB;
				case ImageFormat::RGBA8:   return GL_RGBA;
				case ImageFormat::RG16F:   return GL_RG;
				case ImageFormat::RGBA16F: return GL_RGBA;
				case ImageFormat::RGBA32F: return GL_RGBA;
			}

			R2D_CORE_ASSERT(false);
			return 0;
		}

		static GLenum RunicImageFormatToGLInternalFormat(ImageFormat format)
		{
			switch (format)
			{
				case ImageFormat::R8:      return GL_R8;
				case ImageFormat::RGB8:    return GL_RGB8;
				case ImageFormat::RGBA8:   return GL_RGBA8;
				case ImageFormat::RG16F:   return GL_RG16F;
				case ImageFormat::RGBA16F: return GL_RGBA16F;
				case ImageFormat::RGBA32F: return GL_RGBA32F;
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
			glTextureParameteri(rendererID, GL_TEXTURE_WRAP_R, wrapMode);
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

	OpenGLTexture2D::OpenGLTexture2D(uint32_t rendererID, uint32_t width, uint32_t height)
		: m_Width(width), m_Height(height), m_RendererID(rendererID)
	{
		m_InternalFormat = GL_RGBA8; 
		m_DataFormat = GL_RGBA;
		m_IsWrapper = true;
	}

	OpenGLTexture2D::OpenGLTexture2D(const std::string& path, TextureFilter filter, bool generateMips, bool isHDR)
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

		m_InternalFormat = isHDR ? GL_RGBA16F : GL_RGBA8;
		m_DataFormat = GL_RGBA;

		glCreateTextures(GL_TEXTURE_2D, 1, &m_RendererID);
		glTextureStorage2D(m_RendererID, 1, m_InternalFormat, 1, 1);

		Utils::ApplyTextureParameters(m_RendererID, filter, isHDR ? TextureWrap::ClampToEdge : TextureWrap::Repeat, false);

		if (isHDR)
		{
			float placeholder[4] = { 0.1f, 0.1f, 0.1f, 1.0f };
			glTextureSubImage2D(m_RendererID, 0, 0, 0, 1, 1, GL_RGBA, GL_FLOAT, placeholder);
		}
		else
		{
			uint32_t whiteTextureData = 0xffffffff;
			glTextureSubImage2D(m_RendererID, 0, 0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &whiteTextureData);
		}

		std::shared_ptr<std::atomic<bool>> alive = m_Alive;
		BackgroundTaskSystem::Execute([this, alive, path, filter, generateMips, isHDR]() {
			if (!alive->load())
				return;

			int width = 0, height = 0, channels = 0;
			stbi_set_flip_vertically_on_load(true);

			if (isHDR)
			{
				float* data = stbi_loadf(path.c_str(), &width, &height, &channels, 4);
				if (data)
				{
					Application::Get().SubmitToMainThread([this, alive, data, width, height, filter]() {
						if (!alive->load())
						{
							stbi_image_free(data);
							return;
						}

						m_Width = width;
						m_Height = height;
						m_InternalFormat = GL_RGBA16F;
						m_DataFormat = GL_RGBA;

						glDeleteTextures(1, &m_RendererID);
						glCreateTextures(GL_TEXTURE_2D, 1, &m_RendererID);
						glTextureStorage2D(m_RendererID, 1, m_InternalFormat, m_Width, m_Height);

						glTextureParameteri(m_RendererID, GL_TEXTURE_MIN_FILTER, filter == TextureFilter::Linear ? GL_LINEAR : GL_NEAREST);
						glTextureParameteri(m_RendererID, GL_TEXTURE_MAG_FILTER, filter == TextureFilter::Linear ? GL_LINEAR : GL_NEAREST);
						glTextureParameteri(m_RendererID, GL_TEXTURE_WRAP_S, GL_REPEAT);
						glTextureParameteri(m_RendererID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

						glTextureSubImage2D(m_RendererID, 0, 0, 0, m_Width, m_Height, GL_RGBA, GL_FLOAT, data);
						stbi_image_free(data);
						});
				}
				else
				{
					R2D_CORE_WARN("Failed to async load HDR texture: {0}", path);
				}
				return;
			}

			stbi_uc* data = stbi_load(path.c_str(), &width, &height, &channels, 0);
			if (data) {
				Application::Get().SubmitToMainThread([this, alive, path, data, width, height, channels, filter, generateMips]() {
					if (!alive->load())
					{
						stbi_image_free(data);
						return;
					}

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
						R2D_CORE_WARN("Texture '{0}' té {1} canals no suportats directament", path, channels);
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

	OpenGLTexture2D::~OpenGLTexture2D()
	{
		R2D_PROFILE_FUNCTION();
		*m_Alive = false;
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
		if (m_InternalFormat == GL_RGBA32F)
		{
			R2D_CORE_ASSERT(size == m_Width * m_Height * 4 * sizeof(float), "Data must be entire texture!");
			glTextureSubImage2D(m_RendererID, 0, 0, 0, m_Width, m_Height, GL_RGBA, GL_FLOAT, data);
		}
		else
		{
			uint32_t bpp = 4;
			if (m_DataFormat == GL_RGB) bpp = 3;
			else if (m_DataFormat == GL_RED) bpp = 1;

			R2D_CORE_ASSERT(size == m_Width * m_Height * bpp, "Data must be entire texture!");
			glTextureSubImage2D(m_RendererID, 0, 0, 0, m_Width, m_Height, m_DataFormat, GL_UNSIGNED_BYTE, data);
		}

		if (m_Specification.GenerateMips)
			glGenerateTextureMipmap(m_RendererID);
	}

	void OpenGLTexture2D::GenerateMips() const
	{
		glGenerateTextureMipmap(m_RendererID);
	}

	OpenGLTextureCube::OpenGLTextureCube(const TextureSpecification& specification)
		: m_Specification(specification), m_Width(m_Specification.Width), m_Height(m_Specification.Height)
	{
		R2D_PROFILE_FUNCTION();

		m_InternalFormat = Utils::RunicImageFormatToGLInternalFormat(m_Specification.Format);
		m_DataFormat = Utils::RunicImageFormatToGLDataFormat(m_Specification.Format);

		GLsizei levels = m_Specification.GenerateMips
			? (1 + (GLsizei)std::floor(std::log2(std::max(m_Width, m_Height))))
			: 1;

		glCreateTextures(GL_TEXTURE_CUBE_MAP, 1, &m_RendererID);
		glTextureStorage2D(m_RendererID, levels, m_InternalFormat, m_Width, m_Height);

		Utils::ApplyTextureParameters(m_RendererID, m_Specification.Filter, m_Specification.Wrap, m_Specification.GenerateMips);
	}

	OpenGLTextureCube::~OpenGLTextureCube()
	{
		R2D_PROFILE_FUNCTION();
		glDeleteTextures(1, &m_RendererID);
	}

	void OpenGLTextureCube::Bind(uint32_t slot) const
	{
		glActiveTexture(GL_TEXTURE0 + slot);
		glBindTexture(GL_TEXTURE_CUBE_MAP, m_RendererID);
	}

	void OpenGLTextureCube::Unbind() const
	{
		glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
	}

	void OpenGLTextureCube::SetData(void* data, uint32_t size)
	{
		R2D_CORE_ASSERT(false, "TextureCube::SetData is not supported!");
	}

	void OpenGLTextureCube::GenerateMips() const
	{
		glGenerateTextureMipmap(m_RendererID);
	}
}
