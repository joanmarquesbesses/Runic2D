#include "R2Dpch.h"
#include "Runic2D/Renderer/2D/Renderer2D.h"

#include "Runic2D/Renderer/Core/Shader.h"
#include "Runic2D/Renderer/Core/VertexArray.h"
#include "Runic2D/Renderer/Core/UniformBuffer.h"
#include "Runic2D/Renderer/Core/RenderCommand.h"
#include "Runic2D/Assets/ResourceManager.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace Runic2D
{
	struct QuadVertex
	{
		glm::vec3 Position;
		glm::vec4 Color;
		glm::vec2 TexCoord;
		float TexIndex;
		float TilingFactor;
		float EmissiveTexIndex;
		float EmissiveIntensity;

		// Editor-only
		int EntityID;
	};

	struct CircleVertex
	{
		glm::vec3 WorldPosition;
		glm::vec3 LocalPosition;
		glm::vec4 Color;
		float Thickness;
		float Fade;

		// Editor-only
		int EntityID;
	};

	struct LineVertex
	{
		glm::vec3 Position;
		glm::vec4 Color;

		// Editor-only
		int EntityID;
	};

	struct TextVertex
	{
		glm::vec3 Position;
		glm::vec4 Color;
		glm::vec2 TexCoord;

		// TODO: bg color for outline/bg

		// Editor-only
		int EntityID;
	};

	struct Renderer2DData
	{
		static const uint32_t MaxQuads = 10000;
		static const uint32_t MaxVertices = MaxQuads * 4;
		static const uint32_t MaxIndices = MaxQuads * 6;
		static const uint32_t MaxTextureSlots = 32; // TODO: RenderCaps

		Ref<VertexArray> QuadVertexArray;
		Ref<VertexBuffer> QuadVertexBuffer;
		Ref<Shader> QuadShader;
		Ref<Texture2D> WhiteTexture;

		Ref<Shader> LightShader;
		Ref<Shader> CurrentShader;

		Ref<VertexArray> CircleVertexArray;
		Ref<VertexBuffer> CircleVertexBuffer;
		Ref<Shader> CircleShader;

		Ref<VertexArray> LineVertexArray;
		Ref<VertexBuffer> LineVertexBuffer;
		Ref<Shader> LineShader;

		Ref<VertexArray> TextVertexArray;
		Ref<VertexBuffer> TextVertexBuffer;
		Ref<Shader> TextShader;

		uint32_t QuadIndexCount = 0;
		QuadVertex* QuadVertexBufferBase = nullptr;
		QuadVertex* QuadVertexBufferPtr = nullptr;

		uint32_t CircleIndexCount = 0;
		CircleVertex* CircleVertexBufferBase = nullptr;
		CircleVertex* CircleVertexBufferPtr = nullptr;

		uint32_t LineVertexCount = 0;
		LineVertex* LineVertexBufferBase = nullptr;
		LineVertex* LineVertexBufferPtr = nullptr;

		uint32_t TextIndexCount = 0;
		TextVertex* TextVertexBufferBase = nullptr;
		TextVertex* TextVertexBufferPtr = nullptr;

		float LineWidth = 2.0f;

		std::array<Ref<Texture>, MaxTextureSlots> TextureSlots; // TODO: identify textures using assets handler
		uint32_t TextureSlotIndex = 1; // 0 = white texture

		Ref<Texture2D> FontAtlasTexture;

		glm::vec4 QuadVertexPositions[4] = { glm::vec4(0.0f) };

		Renderer2D::PrimitiveType CurrentPrimitive = Renderer2D::PrimitiveType::None;
		Renderer2D::Statistics Stats;
		bool RecordStats = true;

		struct CameraData
		{
			glm::mat4 ViewProjection;
		};
		CameraData CameraBuffer;
		Ref<UniformBuffer> CameraUniformBuffer;
	};

	static Renderer2DData s_Data;

	void Renderer2D::Init()
	{
		R2D_PROFILE_FUNCTION();

		// Quad
		s_Data.QuadVertexArray = VertexArray::Create();

		s_Data.QuadVertexBuffer = VertexBuffer::Create(s_Data.MaxVertices * sizeof(QuadVertex));

		BufferLayout squareLayout = {
			{ ShaderDataType::Float3, "a_Position" },
			{ ShaderDataType::Float4, "a_Color" },
			{ ShaderDataType::Float2, "a_TexCoord" },
			{ ShaderDataType::Float,  "a_TexIndex" },
			{ ShaderDataType::Float,  "a_TilingFactor" },
			{ ShaderDataType::Float, "a_EmissiveTexIndex" },
			{ ShaderDataType::Float, "a_EmissiveIntensity" },
			{ ShaderDataType::Int,    "a_EntityID"     }
		};
		s_Data.QuadVertexBuffer->SetLayout(squareLayout);

		s_Data.QuadVertexArray->AddVertexBuffer(s_Data.QuadVertexBuffer);

		s_Data.QuadVertexBufferBase = new QuadVertex[s_Data.MaxVertices];

		uint32_t* quadIndices = new uint32_t[s_Data.MaxIndices]; //vigilar al utilitzar threadsque la info no es borri abans de pujarla a la GPU

		uint32_t offset = 0;
		for (uint32_t i = 0; i < s_Data.MaxIndices; i += 6) {
			quadIndices[i + 0] = offset + 0;
			quadIndices[i + 1] = offset + 1;
			quadIndices[i + 2] = offset + 2;

			quadIndices[i + 3] = offset + 2;
			quadIndices[i + 4] = offset + 3;
			quadIndices[i + 5] = offset + 0;

			offset += 4;
		}

		Ref<IndexBuffer> quadIB = IndexBuffer::Create(quadIndices, s_Data.MaxIndices);
		s_Data.QuadVertexArray->SetIndexBuffer(quadIB);
		delete[] quadIndices;

		// Circles
		s_Data.CircleVertexArray = VertexArray::Create();

		s_Data.CircleVertexBuffer = VertexBuffer::Create(s_Data.MaxVertices * sizeof(CircleVertex));
		s_Data.CircleVertexBuffer->SetLayout({
			{ ShaderDataType::Float3, "a_WorldPosition" },
			{ ShaderDataType::Float3, "a_LocalPosition" },
			{ ShaderDataType::Float4, "a_Color"         },
			{ ShaderDataType::Float,  "a_Thickness"     },
			{ ShaderDataType::Float,  "a_Fade"          },
			{ ShaderDataType::Int,    "a_EntityID"      }
			});
		s_Data.CircleVertexArray->AddVertexBuffer(s_Data.CircleVertexBuffer);
		s_Data.CircleVertexArray->SetIndexBuffer(quadIB); // Use quad IB
		s_Data.CircleVertexBufferBase = new CircleVertex[s_Data.MaxVertices];

		// Lines
		s_Data.LineVertexArray = VertexArray::Create();

		s_Data.LineVertexBuffer = VertexBuffer::Create(s_Data.MaxVertices * sizeof(LineVertex));
		s_Data.LineVertexBuffer->SetLayout({
			{ ShaderDataType::Float3, "a_Position" },
			{ ShaderDataType::Float4, "a_Color"    },
			{ ShaderDataType::Int,    "a_EntityID" }
			});
		s_Data.LineVertexArray->AddVertexBuffer(s_Data.LineVertexBuffer);
		s_Data.LineVertexBufferBase = new LineVertex[s_Data.MaxVertices];

		// Text
		s_Data.TextVertexArray = VertexArray::Create();

		s_Data.TextVertexBuffer = VertexBuffer::Create(s_Data.MaxVertices * sizeof(TextVertex));
		s_Data.TextVertexBuffer->SetLayout({
			{ ShaderDataType::Float3, "a_Position"     },
			{ ShaderDataType::Float4, "a_Color"        },
			{ ShaderDataType::Float2, "a_TexCoord"     },
			{ ShaderDataType::Int,    "a_EntityID"     }
			});
		s_Data.TextVertexArray->AddVertexBuffer(s_Data.TextVertexBuffer);
		s_Data.TextVertexArray->SetIndexBuffer(quadIB);
		s_Data.TextVertexBufferBase = new TextVertex[s_Data.MaxVertices];

		s_Data.WhiteTexture = Texture2D::Create(TextureSpecification());
		uint32_t whiteTextureData = 0xffffffff;
		s_Data.WhiteTexture->SetData(&whiteTextureData, sizeof(uint32_t));

		int32_t samplers[s_Data.MaxTextureSlots];
		for (uint32_t i = 0; i < s_Data.MaxTextureSlots; ++i)
			samplers[i] = i;

		s_Data.QuadShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer2D_Quad.glsl");
		s_Data.QuadShader->Bind();
		s_Data.QuadShader->SetIntArray("u_Texture", samplers, s_Data.MaxTextureSlots);

		s_Data.LightShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer2D_Light.glsl");
		s_Data.LightShader->Bind();

		s_Data.CircleShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer2D_Circle.glsl");
		s_Data.CircleShader->Bind();

		s_Data.LineShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer2D_Line.glsl");
		s_Data.LineShader->Bind();

		s_Data.TextShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer2D_Text.glsl");
		s_Data.TextShader->Bind();

		s_Data.CurrentShader = s_Data.QuadShader;

		// Set texture slots to 0
		s_Data.TextureSlots[0] = s_Data.WhiteTexture;

		s_Data.QuadVertexPositions[0] = { -0.5f, -0.5f, 0.0f, 1.0f };
		s_Data.QuadVertexPositions[1] = { 0.5f, -0.5f, 0.0f, 1.0f };
		s_Data.QuadVertexPositions[2] = { 0.5f,  0.5f, 0.0f, 1.0f };
		s_Data.QuadVertexPositions[3] = { -0.5f,  0.5f, 0.0f, 1.0f };

		s_Data.CameraUniformBuffer = UniformBuffer::Create(sizeof(Renderer2DData::CameraData), 0);
	}

	void Renderer2D::Shutdown()
	{
		R2D_PROFILE_FUNCTION();
	}

	void Renderer2D::BeginScene(const Camera& camera, const glm::mat4& transform)
	{
		R2D_PROFILE_SCOPE("Renderer: BeginScene");

		s_Data.CameraBuffer.ViewProjection = camera.GetProjection() * glm::inverse(transform);
		s_Data.CameraUniformBuffer->SetData(&s_Data.CameraBuffer, sizeof(Renderer2DData::CameraData));

		StartBatch();
	}

	void Renderer2D::BeginScene(const EditorCamera& camera)
	{
		R2D_PROFILE_SCOPE("Renderer: BeginScene");

		s_Data.CameraBuffer.ViewProjection = camera.GetViewProjection();
		s_Data.CameraUniformBuffer->SetData(&s_Data.CameraBuffer, sizeof(Renderer2DData::CameraData));

		StartBatch();
	}

	void Renderer2D::BeginScene(const glm::mat4& viewProj)
	{
		R2D_PROFILE_SCOPE("Renderer: BeginScene");

		s_Data.CameraBuffer.ViewProjection = viewProj;
		s_Data.CameraUniformBuffer->SetData(&s_Data.CameraBuffer, sizeof(Renderer2DData::CameraData));
		StartBatch();
	}

	void Renderer2D::EndScene()
	{
		R2D_PROFILE_SCOPE("Renderer: EndScene");

		Flush();
		if (s_Data.RecordStats) s_Data.Stats.FlushReasons[(int)FlushReason::SceneEnd]++;
	}

	void Renderer2D::StartBatch()
	{
		s_Data.CurrentShader = s_Data.QuadShader;

		s_Data.CurrentPrimitive = Renderer2D::PrimitiveType::None;
		s_Data.QuadIndexCount = 0;
		s_Data.QuadVertexBufferPtr = s_Data.QuadVertexBufferBase;

		s_Data.CircleIndexCount = 0;
		s_Data.CircleVertexBufferPtr = s_Data.CircleVertexBufferBase;

		s_Data.LineVertexCount = 0;
		s_Data.LineVertexBufferPtr = s_Data.LineVertexBufferBase;

		s_Data.TextIndexCount = 0;
		s_Data.TextVertexBufferPtr = s_Data.TextVertexBufferBase;

		s_Data.TextureSlotIndex = 1;
	}

	void Renderer2D::Flush()
	{
		R2D_PROFILE_SCOPE("Renderer: Flush");

		if (s_Data.QuadIndexCount)
		{
			uint32_t dataSize = (uint32_t)((uint8_t*)s_Data.QuadVertexBufferPtr - (uint8_t*)s_Data.QuadVertexBufferBase);
			s_Data.QuadVertexBuffer->SetData(s_Data.QuadVertexBufferBase, dataSize);

			// Bind textures
			for (uint32_t i = 0; i < s_Data.TextureSlotIndex; ++i) {
				s_Data.TextureSlots[i]->Bind(i);
			}

			s_Data.CurrentShader->Bind();

			RenderCommand::DrawIndexed(s_Data.QuadVertexArray, s_Data.QuadIndexCount);

			if (s_Data.RecordStats) ++s_Data.Stats.DrawCalls;
		}

		if (s_Data.CircleIndexCount)
		{
			uint32_t dataSize = (uint32_t)((uint8_t*)s_Data.CircleVertexBufferPtr - (uint8_t*)s_Data.CircleVertexBufferBase);
			s_Data.CircleVertexBuffer->SetData(s_Data.CircleVertexBufferBase, dataSize);

			s_Data.CircleShader->Bind();
			RenderCommand::DrawIndexed(s_Data.CircleVertexArray, s_Data.CircleIndexCount);
			if (s_Data.RecordStats) s_Data.Stats.DrawCalls++;
		}

		if (s_Data.LineVertexCount)
		{
			uint32_t dataSize = (uint32_t)((uint8_t*)s_Data.LineVertexBufferPtr - (uint8_t*)s_Data.LineVertexBufferBase);
			s_Data.LineVertexBuffer->SetData(s_Data.LineVertexBufferBase, dataSize);

			s_Data.LineShader->Bind();
			RenderCommand::SetLineWidth(s_Data.LineWidth);
			RenderCommand::DrawLines(s_Data.LineVertexArray, s_Data.LineVertexCount);
			if (s_Data.RecordStats) s_Data.Stats.DrawCalls++;
		}

		if (s_Data.TextIndexCount)
		{
			uint32_t dataSize = (uint32_t)((uint8_t*)s_Data.TextVertexBufferPtr - (uint8_t*)s_Data.TextVertexBufferBase);
			s_Data.TextVertexBuffer->SetData(s_Data.TextVertexBufferBase, dataSize);

			auto buf = s_Data.TextVertexBufferBase;
			s_Data.FontAtlasTexture->Bind(0);

			s_Data.TextShader->Bind();
			RenderCommand::DrawIndexed(s_Data.TextVertexArray, s_Data.TextIndexCount);
			if (s_Data.RecordStats) s_Data.Stats.DrawCalls++;
		}
	}

	void Renderer2D::ResetTextureSlots()
	{
		for (uint32_t i = 1; i < s_Data.MaxTextureSlots; i++)
		{
			s_Data.TextureSlots[i] = nullptr;
		}
		s_Data.TextureSlotIndex = 1;
	}

	void Renderer2D::CheckPrimitive(Renderer2D::FlushReason reason, PrimitiveType type)
	{
		if (s_Data.CurrentPrimitive != type && s_Data.CurrentPrimitive != Renderer2D::PrimitiveType::None)
		{
			// Només flushem si hi ha alguna cosa en els buffers
			if (s_Data.QuadIndexCount || s_Data.CircleIndexCount || s_Data.LineVertexCount || s_Data.TextIndexCount)
				NextBatch(Renderer2D::FlushReason::PrimitiveChange);
		}
		s_Data.CurrentPrimitive = type;
	}

	void Renderer2D::NextBatch(FlushReason reason)
	{
		Flush();
		if (s_Data.RecordStats) s_Data.Stats.FlushReasons[(int)reason]++;
		StartBatch();
	}

	void Renderer2D::DrawQuad(const glm::vec2& position, const glm::vec2& size, const glm::vec4& color)
	{
		DrawQuad({ position.x, position.y, 0.0f }, size, color);
	}

	void Renderer2D::DrawQuad(const glm::vec3& position, const glm::vec2& size, const glm::vec4& color)
	{
		glm::mat4 transform = glm::translate(glm::mat4(1.0f), position) *
			glm::scale(glm::mat4(1.0f), { size.x, size.y, 1.0f });

		DrawQuad(transform, color);
	}

	void Renderer2D::DrawQuad(const glm::vec2& position, const glm::vec2& size, const Ref<Texture2D>& texture, float tilingFactor, const glm::vec4& tintColor)
	{
		DrawQuad({ position.x, position.y, 0.0f }, size, texture, tilingFactor, tintColor);
	}

	void Renderer2D::DrawQuad(const glm::vec3& position, const glm::vec2& size, const Ref<Texture2D>& texture, float tilingFactor, const glm::vec4& tintColor)
	{
		
		glm::mat4 transform = glm::translate(glm::mat4(1.0f), position) *
			glm::scale(glm::mat4(1.0f), { size.x, size.y, 1.0f });

		DrawQuad(transform, texture, tilingFactor, tintColor);

	}

	void Renderer2D::DrawQuad(const glm::mat4& transform, const glm::vec4& color, int entityID)
	{		

		CheckPrimitive(FlushReason::PrimitiveChange, PrimitiveType::Quad);

		if (s_Data.CurrentShader != s_Data.QuadShader)
		{
			NextBatch(Renderer2D::FlushReason::ShaderChange);
			s_Data.CurrentShader = s_Data.QuadShader;
		}

		if (s_Data.QuadIndexCount >= Renderer2DData::MaxIndices) {
			NextBatch(FlushReason::VertexIndexLimit);
		}

		constexpr size_t quadVertexCount = 4;
		const float textureIndex = 0.0f; // White texture
		const float tilingFactor = 1.0f;
		glm::vec2 texCoords[quadVertexCount] = {
			{ 0.0f, 0.0f },
			{ 1.0f, 0.0f },
			{ 1.0f, 1.0f },
			{ 0.0f, 1.0f }
		};

		for (size_t i = 0; i < quadVertexCount; ++i)
		{
			s_Data.QuadVertexBufferPtr->Position = transform * s_Data.QuadVertexPositions[i];
			s_Data.QuadVertexBufferPtr->Color = color;
			s_Data.QuadVertexBufferPtr->TexCoord = texCoords[i];
			s_Data.QuadVertexBufferPtr->TexIndex = textureIndex;
			s_Data.QuadVertexBufferPtr->TilingFactor = tilingFactor;
			s_Data.QuadVertexBufferPtr->EmissiveTexIndex = 0.0f;
			s_Data.QuadVertexBufferPtr->EmissiveIntensity = 1.0f;
			s_Data.QuadVertexBufferPtr->EntityID = entityID;
			++s_Data.QuadVertexBufferPtr;
		}

		s_Data.QuadIndexCount += 6;

		++s_Data.Stats.QuadCount;
	}

	void Renderer2D::DrawQuad(const glm::mat4& transform, const Ref<Texture2D>& texture, float tilingFactor, const glm::vec4& tintColor, int entityID, bool flipX, bool flipY, const Ref<Texture2D>& emissiveTexture, float emissiveIntensity)
	{
		CheckPrimitive(FlushReason::PrimitiveChange, PrimitiveType::Quad);

		if (s_Data.CurrentShader != s_Data.QuadShader)
		{
			NextBatch(Renderer2D::FlushReason::ShaderChange);
			s_Data.CurrentShader = s_Data.QuadShader;
		}

		if (s_Data.QuadIndexCount >= Renderer2DData::MaxIndices) {
			NextBatch(FlushReason::VertexIndexLimit);
		}

		constexpr size_t quadVertexCount = 4;
		glm::vec2 texCoords[quadVertexCount] = {
			{ 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f }
		};
		if (flipX) {
			std::swap(texCoords[0], texCoords[1]);
			std::swap(texCoords[3], texCoords[2]);
		}
		if (flipY) {
			std::swap(texCoords[0], texCoords[3]);
			std::swap(texCoords[1], texCoords[2]);
		}

		float textureIndex = 0.0f;
		for (uint32_t i = 1; i < s_Data.TextureSlotIndex; ++i) {
			if (*s_Data.TextureSlots[i] == *texture) {
				textureIndex = (float)i;
				break;
			}
		}

		if (textureIndex == 0.0f) {
			if (s_Data.TextureSlotIndex >= Renderer2DData::MaxTextureSlots) NextBatch(FlushReason::TextureLimit);
			textureIndex = (float)s_Data.TextureSlotIndex;
			s_Data.TextureSlots[s_Data.TextureSlotIndex] = texture;
			s_Data.TextureSlotIndex++;
		}

		float emissiveTextureIndex = 0.0f;
		if (emissiveTexture) {
			for (uint32_t i = 1; i < s_Data.TextureSlotIndex; ++i) {
				if (*s_Data.TextureSlots[i] == *emissiveTexture) {
					emissiveTextureIndex = (float)i;
					break;
				}
			}
			if (emissiveTextureIndex == 0.0f) {
				if (s_Data.TextureSlotIndex >= Renderer2DData::MaxTextureSlots) NextBatch(FlushReason::TextureLimit);
				emissiveTextureIndex = (float)s_Data.TextureSlotIndex;
				s_Data.TextureSlots[s_Data.TextureSlotIndex] = emissiveTexture;
				s_Data.TextureSlotIndex++;
			}
		}

		for (size_t i = 0; i < quadVertexCount; ++i)
		{
			s_Data.QuadVertexBufferPtr->Position = transform * s_Data.QuadVertexPositions[i];
			s_Data.QuadVertexBufferPtr->Color = tintColor;
			s_Data.QuadVertexBufferPtr->TexCoord = texCoords[i];
			s_Data.QuadVertexBufferPtr->TexIndex = textureIndex;
			s_Data.QuadVertexBufferPtr->TilingFactor = tilingFactor;
			s_Data.QuadVertexBufferPtr->EmissiveTexIndex = emissiveTextureIndex; 
			s_Data.QuadVertexBufferPtr->EmissiveIntensity = emissiveIntensity;   
			s_Data.QuadVertexBufferPtr->EntityID = entityID;
			++s_Data.QuadVertexBufferPtr;
		}
		s_Data.QuadIndexCount += 6;
		++s_Data.Stats.QuadCount;
	}

	void Renderer2D::DrawQuad(const glm::mat4& transform, const Ref<SubTexture2D>& subtexture, float tilingFactor, const glm::vec4& tintColor, int entityID, bool flipX, bool flipY, const Ref<Texture2D>& emissiveTexture, float emissiveIntensity)
	{
		CheckPrimitive(FlushReason::PrimitiveChange, PrimitiveType::Quad);

		if (s_Data.CurrentShader != s_Data.QuadShader)
		{
			NextBatch(Renderer2D::FlushReason::ShaderChange);
			s_Data.CurrentShader = s_Data.QuadShader;
		}

		if (s_Data.QuadIndexCount >= Renderer2DData::MaxIndices) {
			NextBatch(FlushReason::VertexIndexLimit);
		}

		constexpr size_t quadVertexCount = 4;
		glm::vec2 texCoords[4];
		for (size_t i = 0; i < 4; i++) texCoords[i] = subtexture->GetTexCoords()[i];

		if (flipX) {
			std::swap(texCoords[0], texCoords[1]);
			std::swap(texCoords[3], texCoords[2]);
		}
		if (flipY) {
			std::swap(texCoords[0], texCoords[3]);
			std::swap(texCoords[1], texCoords[2]);
		}
		const Ref<Texture2D>& texture = subtexture->GetTexture();

		float textureIndex = 0.0f;
		for (uint32_t i = 1; i < s_Data.TextureSlotIndex; ++i) {
			if (*s_Data.TextureSlots[i] == *texture) {
				textureIndex = (float)i;
				break;
			}
		}
		if (textureIndex == 0.0f) {
			if (s_Data.TextureSlotIndex >= Renderer2DData::MaxTextureSlots) NextBatch(FlushReason::TextureLimit);
			textureIndex = (float)s_Data.TextureSlotIndex;
			s_Data.TextureSlots[s_Data.TextureSlotIndex] = texture;
			s_Data.TextureSlotIndex++;
		}

		float emissiveTextureIndex = 0.0f;
		if (emissiveTexture) {
			for (uint32_t i = 1; i < s_Data.TextureSlotIndex; ++i) {
				if (*s_Data.TextureSlots[i] == *emissiveTexture) {
					emissiveTextureIndex = (float)i;
					break;
				}
			}
			if (emissiveTextureIndex == 0.0f) {
				if (s_Data.TextureSlotIndex >= Renderer2DData::MaxTextureSlots) NextBatch(FlushReason::TextureLimit);
				emissiveTextureIndex = (float)s_Data.TextureSlotIndex;
				s_Data.TextureSlots[s_Data.TextureSlotIndex] = emissiveTexture;
				s_Data.TextureSlotIndex++;
			}
		}

		for (size_t i = 0; i < quadVertexCount; ++i)
		{
			s_Data.QuadVertexBufferPtr->Position = transform * s_Data.QuadVertexPositions[i];
			s_Data.QuadVertexBufferPtr->Color = tintColor;
			s_Data.QuadVertexBufferPtr->TexCoord = texCoords[i];
			s_Data.QuadVertexBufferPtr->TexIndex = textureIndex;
			s_Data.QuadVertexBufferPtr->TilingFactor = tilingFactor;
			s_Data.QuadVertexBufferPtr->EmissiveTexIndex = emissiveTextureIndex; 
			s_Data.QuadVertexBufferPtr->EmissiveIntensity = emissiveIntensity;   
			s_Data.QuadVertexBufferPtr->EntityID = entityID;
			++s_Data.QuadVertexBufferPtr;
		}
		s_Data.QuadIndexCount += 6;
		++s_Data.Stats.QuadCount;
	}

	void Renderer2D::DrawQuad(const glm::vec2& position, const glm::vec2& size, const Ref<SubTexture2D>& subtexture, float tilingFactor, const glm::vec4& tintColor)
	{
		DrawQuad({ position.x, position.y, 0.0f }, size, subtexture, tilingFactor, tintColor);
	}

	void Renderer2D::DrawQuad(const glm::vec3& position, const glm::vec2& size, const Ref<SubTexture2D>& subtexture, float tilingFactor, const glm::vec4& tintColor)
	{
		
		glm::mat4 transform = glm::translate(glm::mat4(1.0f), position) *
			glm::scale(glm::mat4(1.0f), { size.x, size.y, 1.0f });

		DrawQuad(transform, subtexture, tilingFactor, tintColor);

	}

	void Renderer2D::DrawRotatedQuad(const glm::vec2& position, const glm::vec2& size, float rotation, const glm::vec4& color)
	{
		DrawRotatedQuad({ position.x, position.y, 0.0f }, size, rotation, color);
	}

	void Renderer2D::DrawRotatedQuad(const glm::vec3& position, const glm::vec2& size, float rotation, const glm::vec4& color)
	{
		
		glm::mat4 transform = glm::translate(glm::mat4(1.0f), position)
			* glm::rotate(glm::mat4(1.0f), glm::radians(rotation), { 0.0f, 0.0f, 1.0f })
			* glm::scale(glm::mat4(1.0f), { size.x, size.y, 1.0f });

		DrawQuad(transform, color);

	}

	void Renderer2D::DrawRotatedQuad(const glm::vec2& position, const glm::vec2& size, float rotation, const Ref<Texture2D>& texture, float tilingFactor, const glm::vec4& tintColor)
	{
		DrawRotatedQuad({ position.x, position.y, 0.0f }, size, rotation, texture, tilingFactor, tintColor);
	}

	void Renderer2D::DrawRotatedQuad(const glm::vec3& position, const glm::vec2& size, float rotation, const Ref<Texture2D>& texture, float tilingFactor, const glm::vec4& tintColor)
	{
		
		glm::mat4 transform = glm::translate(glm::mat4(1.0f), position)
			* glm::rotate(glm::mat4(1.0f), glm::radians(rotation), { 0.0f, 0.0f, 1.0f })
			* glm::scale(glm::mat4(1.0f), { size.x, size.y, 1.0f });

		DrawQuad(transform, texture, tilingFactor, tintColor);
	}

	void Renderer2D::DrawRotatedQuad(const glm::vec2& position, const glm::vec2& size, float rotation, const Ref<SubTexture2D>& subtexture, float tilingFactor, const glm::vec4& tintColor)
	{
		DrawRotatedQuad({ position.x, position.y, 0.0f }, size, rotation, subtexture, tilingFactor, tintColor);
	}

	void Renderer2D::DrawRotatedQuad(const glm::vec3& position, const glm::vec2& size, float rotation, const Ref<SubTexture2D>& subtexture, float tilingFactor, const glm::vec4& tintColor)
	{
		
		glm::mat4 transform = glm::translate(glm::mat4(1.0f), position)
			* glm::rotate(glm::mat4(1.0f), glm::radians(rotation), { 0.0f, 0.0f, 1.0f })
			* glm::scale(glm::mat4(1.0f), { size.x, size.y, 1.0f });

		DrawQuad(transform, subtexture, tilingFactor, tintColor);

	}

	void Renderer2D::DrawCircle(const glm::mat4& transform, const glm::vec4& color, float thickness /*= 1.0f*/, float fade /*= 0.005f*/, int entityID /*= -1*/)
	{
		
		CheckPrimitive(FlushReason::PrimitiveChange, PrimitiveType::Circle);

		if (s_Data.QuadIndexCount >= Renderer2DData::MaxIndices)
		 	NextBatch(FlushReason::VertexIndexLimit);

		for (size_t i = 0; i < 4; i++)
		{
			s_Data.CircleVertexBufferPtr->WorldPosition = transform * s_Data.QuadVertexPositions[i];
			s_Data.CircleVertexBufferPtr->LocalPosition = s_Data.QuadVertexPositions[i] * 2.0f;
			s_Data.CircleVertexBufferPtr->Color = color;
			s_Data.CircleVertexBufferPtr->Thickness = thickness;
			s_Data.CircleVertexBufferPtr->Fade = fade;
			s_Data.CircleVertexBufferPtr->EntityID = entityID;
			s_Data.CircleVertexBufferPtr++;
		}

		s_Data.CircleIndexCount += 6;

		if (s_Data.RecordStats) s_Data.Stats.QuadCount++;
	}

	void Renderer2D::DrawLine(const glm::vec3& p0, const glm::vec3& p1, const glm::vec4& color, int entityID)
	{
		CheckPrimitive(FlushReason::PrimitiveChange, PrimitiveType::Line);
		s_Data.LineVertexBufferPtr->Position = p0;
		s_Data.LineVertexBufferPtr->Color = color;
		s_Data.LineVertexBufferPtr->EntityID = entityID;
		s_Data.LineVertexBufferPtr++;

		s_Data.LineVertexBufferPtr->Position = p1;
		s_Data.LineVertexBufferPtr->Color = color;
		s_Data.LineVertexBufferPtr->EntityID = entityID;
		s_Data.LineVertexBufferPtr++;

		s_Data.LineVertexCount += 2;
	}

	void Renderer2D::DrawRect(const glm::vec3& position, const glm::vec2& size, const glm::vec4& color, int entityID)
	{
		glm::vec3 p0 = glm::vec3(position.x - size.x * 0.5f, position.y - size.y * 0.5f, position.z);
		glm::vec3 p1 = glm::vec3(position.x + size.x * 0.5f, position.y - size.y * 0.5f, position.z);
		glm::vec3 p2 = glm::vec3(position.x + size.x * 0.5f, position.y + size.y * 0.5f, position.z);
		glm::vec3 p3 = glm::vec3(position.x - size.x * 0.5f, position.y + size.y * 0.5f, position.z);

		DrawLine(p0, p1, color);
		DrawLine(p1, p2, color);
		DrawLine(p2, p3, color);
		DrawLine(p3, p0, color);
	}

	void Renderer2D::DrawRect(const glm::mat4& transform, const glm::vec4& color, int entityID)
	{
		glm::vec3 lineVertices[4];
		for (size_t i = 0; i < 4; i++)
			lineVertices[i] = transform * s_Data.QuadVertexPositions[i];

		DrawLine(lineVertices[0], lineVertices[1], color);
		DrawLine(lineVertices[1], lineVertices[2], color);
		DrawLine(lineVertices[2], lineVertices[3], color);
		DrawLine(lineVertices[3], lineVertices[0], color);
	}

	void Renderer2D::DrawSprite(const glm::mat4& transform, SpriteRendererComponent& src, int entityID)
	{
		if (src.SubTexture)
		{
			DrawQuad(transform, src.SubTexture, src.TilingFactor, src.Color, entityID, src.FlipX, src.FlipY, src.EmissiveTexture, src.Emission);
		}
		else if (src.Texture)
		{
			DrawQuad(transform, src.Texture, src.TilingFactor, src.Color, entityID, src.FlipX, src.FlipY, src.EmissiveTexture, src.Emission);
		}
		else
		{
			glm::vec4 flatColor = src.Color;
			flatColor.r *= src.Emission;
			flatColor.g *= src.Emission;
			flatColor.b *= src.Emission;

			DrawQuad(transform, flatColor, entityID);
		}
	}

	void Renderer2D::DrawString(const std::string& string, Ref<Font> font, const glm::mat4& transform, const glm::vec4& color, float kerning, float lineSpacing, int entityID, int alignment)
	{
		if (!font || !font->GetAtlasTexture() || !font->GetMSDFData()) { return; } CheckPrimitive(FlushReason::PrimitiveChange, PrimitiveType::Text);
		const auto& fontGeometry = font->GetMSDFData()->FontGeometry;
		const auto& metrics = fontGeometry.getMetrics();
		Ref<Texture2D> fontAtlas = font->GetAtlasTexture();

		s_Data.FontAtlasTexture = fontAtlas;
		double fsScale = 1.0 / (metrics.ascenderY - metrics.descenderY);

		// --- 1. Calcular l'amplada de cada línia individual ---
		std::vector<double> lineWidths;
		double currentLineW = 0.0;
		for (size_t i = 0; i < string.size(); i++)
		{
			char character = string[i];
			if (character == '\r') continue;
			if (character == '\n')
			{
				lineWidths.push_back(currentLineW);
				currentLineW = 0.0;
				continue;
			}

			auto glyph = fontGeometry.getGlyph(character);
			if (!glyph) glyph = fontGeometry.getGlyph('?');
			if (!glyph) continue;

			bool isLastChar = (i == string.size() - 1) || (string[i + 1] == '\n' || string[i + 1] == '\r');

			if (isLastChar && character != ' ' && character != '\t')
			{
				double pl, pb, pr, pt;
				glyph->getQuadPlaneBounds(pl, pb, pr, pt);
				currentLineW += pr * fsScale;
			}
			else
			{
				currentLineW += glyph->getAdvance() * fsScale;
				if (!isLastChar) currentLineW += kerning;
			}
		}
		lineWidths.push_back(currentLineW); // Guardem la darrera línia

		// Busquem l'amplada màxima per tenir-la de referència
		double maxWidth = 0.0;
		for (double w : lineWidths) {
			if (w > maxWidth) maxWidth = w;
		}

		// --- 2. Renderitzat del text amb alineació ---
		double x = 0.0;
		double y = 0.0;
		int lineIndex = 0;

		// Lambda màgica: Calcula on comença la X segons Left (0), Center (1) o Right (2)
		auto setStartingX = [&]() {
			if (alignment == 1) x = (maxWidth - lineWidths[lineIndex]) * 0.5;
			else if (alignment == 2) x = (maxWidth - lineWidths[lineIndex]);
			else x = 0.0;
			};

		setStartingX(); // Col·loquem la X per a la primera línia!

		for (size_t i = 0; i < string.size(); i++)
		{
			char character = string[i];
			if (character == '\r') continue;

			if (character == '\n')
			{
				lineIndex++;
				setStartingX(); // Col·loquem la X cada cop que baixem de línia!
				y -= fsScale * metrics.lineHeight + lineSpacing;
				continue;
			}

			auto glyph = fontGeometry.getGlyph(character);
			if (!glyph) glyph = fontGeometry.getGlyph('?');
			if (!glyph) return;

			if (character == '\t') glyph = fontGeometry.getGlyph(' ');

			double al, ab, ar, at;
			glyph->getQuadAtlasBounds(al, ab, ar, at);
			glm::vec2 texCoordMin((float)al, (float)ab);
			glm::vec2 texCoordMax((float)ar, (float)at);

			double pl, pb, pr, pt;
			glyph->getQuadPlaneBounds(pl, pb, pr, pt);
			glm::vec2 quadMin((float)pl, (float)pb);
			glm::vec2 quadMax((float)pr, (float)pt);

			quadMin *= fsScale; quadMax *= fsScale;
			quadMin += glm::vec2(x, y);
			quadMax += glm::vec2(x, y);

			float texelWidth = 1.0f / fontAtlas->GetWidth();
			float texelHeight = 1.0f / fontAtlas->GetHeight();
			texCoordMin *= glm::vec2(texelWidth, texelHeight);
			texCoordMax *= glm::vec2(texelWidth, texelHeight);

			// Vèrtexs (Dibuix)
			s_Data.TextVertexBufferPtr->Position = transform * glm::vec4(quadMin, 0.0f, 1.0f);
			s_Data.TextVertexBufferPtr->Color = color;
			s_Data.TextVertexBufferPtr->TexCoord = texCoordMin;
			s_Data.TextVertexBufferPtr->EntityID = entityID;
			s_Data.TextVertexBufferPtr++;

			s_Data.TextVertexBufferPtr->Position = transform * glm::vec4(quadMin.x, quadMax.y, 0.0f, 1.0f);
			s_Data.TextVertexBufferPtr->Color = color;
			s_Data.TextVertexBufferPtr->TexCoord = { texCoordMin.x, texCoordMax.y };
			s_Data.TextVertexBufferPtr->EntityID = entityID;
			s_Data.TextVertexBufferPtr++;

			s_Data.TextVertexBufferPtr->Position = transform * glm::vec4(quadMax, 0.0f, 1.0f);
			s_Data.TextVertexBufferPtr->Color = color;
			s_Data.TextVertexBufferPtr->TexCoord = texCoordMax;
			s_Data.TextVertexBufferPtr->EntityID = entityID;
			s_Data.TextVertexBufferPtr++;

			s_Data.TextVertexBufferPtr->Position = transform * glm::vec4(quadMax.x, quadMin.y, 0.0f, 1.0f);
			s_Data.TextVertexBufferPtr->Color = color;
			s_Data.TextVertexBufferPtr->TexCoord = { texCoordMax.x, texCoordMin.y };
			s_Data.TextVertexBufferPtr->EntityID = entityID;
			s_Data.TextVertexBufferPtr++;

			s_Data.TextIndexCount += 6;
			if (s_Data.RecordStats) s_Data.Stats.QuadCount++;

			if (i < string.size() - 1)
			{
				double advance = glyph->getAdvance();
				char nextCharacter = string[i + 1];
				fontGeometry.getAdvance(advance, character, nextCharacter);

				x += fsScale * advance + kerning;
			}
		}
	}

	void Renderer2D::DrawPointLight(const glm::mat4& transform, const PointLight2DComponent& light, int entityID)
	{
		CheckPrimitive(FlushReason::PrimitiveChange, PrimitiveType::Quad);

		if (s_Data.CurrentShader != s_Data.LightShader)
		{
			NextBatch(FlushReason::ShaderChange);
			s_Data.CurrentShader = s_Data.LightShader;
		}

		if (s_Data.QuadIndexCount >= Renderer2DData::MaxIndices)
		{
			NextBatch(FlushReason::VertexIndexLimit);
			s_Data.CurrentShader = s_Data.LightShader;
		}

		constexpr size_t quadVertexCount = 4;
		constexpr glm::vec2 texCoords[quadVertexCount] = {
			{ 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f }
		};

		glm::vec4 shaderColor = { light.Color.r, light.Color.g, light.Color.b, light.Intensity };

		for (size_t i = 0; i < quadVertexCount; ++i)
		{
			s_Data.QuadVertexBufferPtr->Position = transform * s_Data.QuadVertexPositions[i];
			s_Data.QuadVertexBufferPtr->Color = shaderColor;
			s_Data.QuadVertexBufferPtr->TexCoord = texCoords[i];
			s_Data.QuadVertexBufferPtr->TexIndex = 0.0f; 
			s_Data.QuadVertexBufferPtr->TilingFactor = light.Falloff; 
			s_Data.QuadVertexBufferPtr->EmissiveTexIndex = 0.0f;
			s_Data.QuadVertexBufferPtr->EmissiveIntensity = 1.0f;
			s_Data.QuadVertexBufferPtr->EntityID = entityID;
			++s_Data.QuadVertexBufferPtr;
		}

		s_Data.QuadIndexCount += 6;
	}

	void Renderer2D::DrawShadowPolygon(const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, const glm::vec3& p3)
	{
		CheckPrimitive(FlushReason::PrimitiveChange, PrimitiveType::Quad);
		if (s_Data.CurrentShader != s_Data.QuadShader)
		{
			NextBatch(Renderer2D::FlushReason::ShaderChange);
			s_Data.CurrentShader = s_Data.QuadShader;
		}
		if (s_Data.QuadIndexCount >= Renderer2DData::MaxIndices) {
			NextBatch(FlushReason::VertexIndexLimit);
		}
		glm::vec3 positions[4] = { p0, p1, p2, p3 };
		glm::vec2 texCoords[4] = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } };
		for (size_t i = 0; i < 4; ++i)
		{
			s_Data.QuadVertexBufferPtr->Position = positions[i];
			s_Data.QuadVertexBufferPtr->Color = { 0.0f, 0.0f, 0.0f, 1.0f }; 
			s_Data.QuadVertexBufferPtr->TexCoord = texCoords[i];
			s_Data.QuadVertexBufferPtr->TexIndex = 0.0f;
			s_Data.QuadVertexBufferPtr->TilingFactor = 1.0f;
			s_Data.QuadVertexBufferPtr->EmissiveTexIndex = 0.0f;
			s_Data.QuadVertexBufferPtr->EmissiveIntensity = 1.0f;
			s_Data.QuadVertexBufferPtr->EntityID = -1;
			++s_Data.QuadVertexBufferPtr;
		}
		s_Data.QuadIndexCount += 6;
		++s_Data.Stats.QuadCount;
	}
	
	void Renderer2D::SetRecordStats(bool record)
	{
		s_Data.RecordStats = record;
	}

	float Renderer2D::GetLineWidth()
	{
		return s_Data.LineWidth;
	}

	void Renderer2D::SetLineWidth(float width)
	{
		s_Data.LineWidth = width;
	}

	Ref<Texture2D> Renderer2D::GetWhiteTexture()
	{
		return s_Data.WhiteTexture;
	}

	void Renderer2D::ResetStats()
	{
		memset(&s_Data.Stats, 0, sizeof(Statistics));
	}

	Renderer2D::Statistics Renderer2D::GetStats()
	{
		return s_Data.Stats;
	}

}

