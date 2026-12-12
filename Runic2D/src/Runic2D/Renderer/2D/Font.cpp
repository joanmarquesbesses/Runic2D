#include "R2Dpch.h"
#include "Runic2D/Renderer/2D/Font.h"

#include "FontGeometry.h"
#include "GlyphGeometry.h"
#include "Runic2D/Project/Project.h"

namespace Runic2D {

	template<typename T, typename S, int N, msdf_atlas::GeneratorFunction<S, N> GenFunc>
	static Ref<Texture2D> CreateAndCacheAtlas(const std::string& fontName, float fontSize, const std::vector<msdf_atlas::GlyphGeometry>& glyphs, const msdf_atlas::FontGeometry& fontGeometry, uint32_t width, uint32_t height)
	{
		msdf_atlas::GeneratorAttributes attributes;
		attributes.config.overlapSupport = true;
		attributes.scanlinePass = true;

		msdf_atlas::ImmediateAtlasGenerator<S, N, GenFunc, msdf_atlas::BitmapAtlasStorage<T, N>> generator(width, height);
		generator.setAttributes(attributes);
		generator.setThreadCount(8); 
		generator.generate(glyphs.data(), (int)glyphs.size());

		const auto& storage = generator.atlasStorage();

		msdfgen::BitmapConstRef<T, N> bitmap = (msdfgen::BitmapConstRef<T, N>)storage;

		TextureSpecification spec;
		spec.Width = width;
		spec.Height = height;
		spec.Format = ImageFormat::RGBA8;
		spec.Filter = TextureFilter::Linear;
		spec.Wrap = TextureWrap::ClampToEdge;
		spec.GenerateMips = false;

		Ref<Texture2D> texture = Texture2D::Create(spec);

		texture->SetData((void*)bitmap.pixels, width * height * N);

		return texture;
	}

	Font::Font(const std::filesystem::path& filepath)
		: m_Data(new MSDFData())
	{
		msdfgen::FreetypeHandle* ft = msdfgen::initializeFreetype();
		if (!ft)
		{
			R2D_CORE_ERROR("Could not initialize FreeType library.");
			return;
		}

		// 2. Carregar la font
		std::string fileString = filepath.string();
		msdfgen::FontHandle* font = msdfgen::loadFont(ft, fileString.c_str());
		if (!font)
		{
			R2D_CORE_ERROR("Could not load font: {0}", fileString);
			msdfgen::deinitializeFreetype(ft);
			return;
		}

		struct CharsetRange { uint32_t Begin, End; };
		static const CharsetRange charsetRanges[] = { { 32, 126 } };

		msdf_atlas::Charset charset;
		for (CharsetRange range : charsetRanges)
		{
			for (uint32_t c = range.Begin; c <= range.End; c++)
				charset.add(c);
		}

		double fontScale = 1.0;
		m_Data->FontGeometry = msdf_atlas::FontGeometry(&m_Data->Glyphs);

		int glyphsLoaded = m_Data->FontGeometry.loadCharset(font, fontScale, charset);
		R2D_CORE_INFO("Loaded {0} glyphs from font {1}", glyphsLoaded, fileString);

		double emSize = 40.0; 
		msdf_atlas::TightAtlasPacker packer;

		packer.setDimensions(512, 512);
		packer.setOuterPixelPadding(0);
		packer.setScale(emSize);
		packer.setPixelRange(2.0); 
		packer.setMiterLimit(1.0);

		int remaining = packer.pack(m_Data->Glyphs.data(), (int)m_Data->Glyphs.size());
		if (remaining > 0)
		{
			R2D_CORE_ERROR("Font Atlas is too small! Could not pack {0} glyphs.", remaining);
		}

		int width, height;
		packer.getDimensions(width, height);

		m_AtlasTexture = CreateAndCacheAtlas<uint8_t, float, 4, msdf_atlas::mtsdfGenerator>(
			"TestFont",
			(float)emSize,
			m_Data->Glyphs,
			m_Data->FontGeometry,
			width, height
		);

		// 6. Neteja
		msdfgen::destroyFont(font);
		msdfgen::deinitializeFreetype(ft);
	}

	Font::~Font()
	{
		delete m_Data;
	}

	Ref<Font> Font::GetDefault()
	{
		static Ref<Font> DefaultFont;
		if (!DefaultFont)
		{
			std::filesystem::path path = Project::GetEngineResourcesDirectory() / "Fonts/Inter/Inter_18pt-Regular.ttf";
			DefaultFont = Font::Create(path.string());
		}

		return DefaultFont;
	}

	Ref<Font> Font::Create(const std::string& path)
	{
		return CreateRef<Font>(path);
	}

	float Font::GetStringWidth(const std::string& string, float kerning) const
	{
		if (!m_Data || string.empty()) return 0.0f;

		const auto& geometry = m_Data->FontGeometry;
		const auto& metrics = geometry.getMetrics();

		double maxWidth = 0.0;       
		double currentLineWidth = 0.0; 
		double fsScale = 1.0 / (metrics.ascenderY - metrics.descenderY);

		for (size_t i = 0; i < string.size(); i++)
		{
			char character = string[i];

			if (character == '\r') continue;

			if (character == '\n')
			{
				if (currentLineWidth > maxWidth) maxWidth = currentLineWidth;
				currentLineWidth = 0.0;
				continue;
			}

			auto glyph = geometry.getGlyph(character);
			if (glyph)
			{
				bool isLastCharOfLine = (i == string.size() - 1) || (string[i + 1] == '\n' || string[i + 1] == '\r');

				if (isLastCharOfLine && character != ' ')
				{
					double l, b, r, t;
					glyph->getQuadPlaneBounds(l, b, r, t);
					currentLineWidth += r * fsScale;
				}
				else
				{
					currentLineWidth += glyph->getAdvance() * fsScale;
					currentLineWidth += kerning;
				}
			}
		}

		if (currentLineWidth > maxWidth) maxWidth = currentLineWidth;

		return (float)maxWidth;
	}
}
