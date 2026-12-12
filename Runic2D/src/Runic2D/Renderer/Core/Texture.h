#pragma once

#include <string>

#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Assets/Asset.h"

namespace Runic2D
{

	enum class ImageFormat
	{
		None = 0,
		R8,
		RGB8,
		RGBA8,
		RG16F,
		RGBA16F,
		RGBA32F
	};

	enum class TextureFilter
	{
		Nearest = 0,
		Linear
	};

	enum class TextureWrap
	{
		Repeat = 0,
		ClampToEdge
	};

	struct TextureSpecification
	{
		uint32_t Width = 1;
		uint32_t Height = 1;
		ImageFormat Format = ImageFormat::RGBA8;
		TextureFilter Filter = TextureFilter::Nearest;
		TextureWrap Wrap = TextureWrap::Repeat;
		bool GenerateMips = true;
	};

	class RUNIC_API Texture : public Asset
	{
	public:
		virtual ~Texture() = default;

		virtual const TextureSpecification& GetSpecification() const = 0;

		virtual void Bind(uint32_t slot = 0) const = 0;
		virtual void Unbind() const = 0;

		virtual uint32_t GetWidth() const = 0;
		virtual uint32_t GetHeight() const = 0;
		virtual uint32_t GetRendererID() const = 0;
		virtual void SetData(void* data, uint32_t size) = 0;
		virtual void GenerateMips() const = 0;

		virtual const std::string& GetPath() const = 0;

		virtual bool operator==(const Texture& other) const = 0;
	};

	class RUNIC_API Texture2D : public Texture
	{
	public:
		static Ref<Texture2D> Create(const TextureSpecification& specification);
		static Ref<Texture2D> Create(const std::string& path, TextureFilter filter = TextureFilter::Nearest, bool generateMips = false);
		static Ref<Texture2D> Create(uint32_t rendererID, uint32_t width, uint32_t height);
		static Ref<Texture2D> CreateHDR(const std::string& path);
	};

	class RUNIC_API TextureCube : public Texture
	{
	public:
		static Ref<TextureCube> Create(const TextureSpecification& specification);
	};
}
