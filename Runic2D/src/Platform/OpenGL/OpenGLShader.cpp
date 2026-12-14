#include "R2Dpch.h"
#include "OpenGLShader.h"
#include "Runic2D/Project/Project.h"

#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace Runic2D
{
	namespace
	{
		constexpr uint32_t SHADER_CACHE_MAGIC = 0x43533252; // "R2SC"
		constexpr uint32_t SHADER_CACHE_VERSION = 1;
		constexpr uint32_t MAX_CACHED_BINARY_BYTES = 64u * 1024u * 1024u;

		struct ShaderBinaryCacheHeader
		{
			uint32_t Magic = SHADER_CACHE_MAGIC;
			uint32_t Version = SHADER_CACHE_VERSION;
			uint64_t SourceAndDriverHash = 0;
			GLenum BinaryFormat = 0;
			uint32_t BinarySize = 0;
		};

		void HashBytes(uint64_t& hash, const void* data, size_t size)
		{
			const auto* bytes = static_cast<const uint8_t*>(data);
			for (size_t i = 0; i < size; ++i)
			{
				hash ^= bytes[i];
				hash *= 1099511628211ULL;
			}
		}

		void HashString(uint64_t& hash, const std::string& str)
		{
			uint64_t len = static_cast<uint64_t>(str.size());
			HashBytes(hash, &len, sizeof(len));
			if (len > 0)
				HashBytes(hash, str.data(), str.size());
		}

		void HashGLString(uint64_t& hash, GLenum name)
		{
			const GLubyte* raw = glGetString(name);
			std::string value = raw ? reinterpret_cast<const char*>(raw) : "";
			HashString(hash, value);
		}

		std::string SanitizeCacheName(const std::string& name)
		{
			std::string clean;
			clean.reserve(name.size());
			for (unsigned char c : name)
			{
				if (std::isalnum(c) || c == '_' || c == '-')
					clean.push_back(static_cast<char>(c));
				else
					clean.push_back('_');
			}
			return clean.empty() ? "Shader" : clean;
		}

		uint64_t ComputeShaderHash(const std::unordered_map<GLenum, std::string>& shaderSources)
		{
			// Ordenem per etapa perquè unordered_map no garanteix ordre entre execucions
			std::vector<std::pair<GLenum, const std::string*>> sortedStages;
			sortedStages.reserve(shaderSources.size());
			for (const auto& [stage, src] : shaderSources)
				sortedStages.emplace_back(stage, &src);

			std::sort(sortedStages.begin(), sortedStages.end(),
				[](const auto& a, const auto& b) { return a.first < b.first; });

			uint64_t hash = 14695981039346656037ULL;
			for (const auto& [stage, src] : sortedStages)
			{
				uint32_t stageVal = static_cast<uint32_t>(stage);
				HashBytes(hash, &stageVal, sizeof(stageVal));
				HashString(hash, *src);
			}

			HashGLString(hash, GL_VENDOR);
			HashGLString(hash, GL_RENDERER);
			HashGLString(hash, GL_VERSION);
			return hash;
		}

		std::filesystem::path GetShaderCachePath(const std::string& shaderName, uint64_t hash)
		{
			std::ostringstream ss;
			ss << SanitizeCacheName(shaderName) << "_"
				<< std::hex << std::setw(16) << std::setfill('0') << hash << ".bin";

			return Project::GetEngineResourcesDirectory().parent_path() / "Cache" / "Shaders" / ss.str();
		}

		bool HasProgramBinarySupport()
		{
			GLint numFormats = 0;
			glGetIntegerv(GL_NUM_PROGRAM_BINARY_FORMATS, &numFormats);
			return numFormats > 0;
		}

		GLuint TryLoadCachedProgram(const std::filesystem::path& cachePath, uint64_t expectedHash)
		{
			std::ifstream in(cachePath, std::ios::binary);
			if (!in)
				return 0;

			ShaderBinaryCacheHeader header;
			in.read(reinterpret_cast<char*>(&header), sizeof(header));
			if (!in || header.Magic != SHADER_CACHE_MAGIC || header.Version != SHADER_CACHE_VERSION ||
				header.SourceAndDriverHash != expectedHash ||
				header.BinarySize == 0 || header.BinarySize > MAX_CACHED_BINARY_BYTES)
			{
				return 0;
			}

			std::vector<uint8_t> binaryData(header.BinarySize);
			in.read(reinterpret_cast<char*>(binaryData.data()), static_cast<std::streamsize>(header.BinarySize));
			if (!in)
				return 0;

			GLuint program = glCreateProgram();
			glProgramBinary(program, header.BinaryFormat, binaryData.data(), static_cast<GLsizei>(header.BinarySize));

			GLint isLinked = 0;
			glGetProgramiv(program, GL_LINK_STATUS, &isLinked);
			if (isLinked == GL_FALSE)
			{
				glDeleteProgram(program);
				return 0;
			}

			return program;
		}

		void SaveCachedProgram(const std::filesystem::path& cachePath, uint64_t hash, GLuint program)
		{
			GLint binaryLength = 0;
			glGetProgramiv(program, GL_PROGRAM_BINARY_LENGTH, &binaryLength);
			if (binaryLength <= 0 || static_cast<uint32_t>(binaryLength) > MAX_CACHED_BINARY_BYTES)
				return;

			std::vector<uint8_t> binaryData(static_cast<size_t>(binaryLength));
			GLenum binaryFormat = 0;
			GLsizei actualLength = 0;
			glGetProgramBinary(program, binaryLength, &actualLength, &binaryFormat, binaryData.data());
			if (actualLength <= 0)
				return;

			std::error_code ec;
			std::filesystem::create_directories(cachePath.parent_path(), ec);
			if (ec)
				return;

			std::ofstream out(cachePath, std::ios::binary | std::ios::trunc);
			if (!out)
				return;

			ShaderBinaryCacheHeader header;
			header.SourceAndDriverHash = hash;
			header.BinaryFormat = binaryFormat;
			header.BinarySize = static_cast<uint32_t>(actualLength);

			out.write(reinterpret_cast<const char*>(&header), sizeof(header));
			out.write(reinterpret_cast<const char*>(binaryData.data()), static_cast<std::streamsize>(actualLength));
		}
	}

	static GLenum ShaderTypeFromString(const std::string& type)
	{
		if (type == "vertex")
			return GL_VERTEX_SHADER;
		else if (type == "fragment" || type == "pixel")
			return GL_FRAGMENT_SHADER;
		else if (type == "compute")
			return GL_COMPUTE_SHADER;

		R2D_CORE_ASSERT(false, "Unknown shader type!");
		return 0;
	}

	OpenGLShader::OpenGLShader(const std::string& filepath)
	{
		R2D_PROFILE_FUNCTION();

		m_Name = filepath.substr(filepath.find_last_of("/\\") + 1);
		size_t dotPos = m_Name.find_last_of('.');
		if (dotPos != std::string::npos)
			m_Name = m_Name.substr(0, dotPos);

		std::string shaderSource = ReadFile(filepath);
		auto shaderSources = PreProcess(shaderSource);
		Compile(shaderSources);
	}

	OpenGLShader::OpenGLShader(const std::string& name, const std::string& vertexSrc, const std::string& fragmntSrc)
	{
		R2D_PROFILE_FUNCTION();

		m_Name = name;
		std::unordered_map<GLenum, std::string> shaderSources;
		shaderSources[GL_VERTEX_SHADER] = vertexSrc;
		shaderSources[GL_FRAGMENT_SHADER] = fragmntSrc;
		Compile(shaderSources);
	}

	OpenGLShader::~OpenGLShader() {
		R2D_PROFILE_FUNCTION();

		if (m_RendererID != 0)
			glDeleteProgram(m_RendererID);
	}

	std::string OpenGLShader::ReadFile(const std::string& filepath)
	{
		R2D_PROFILE_FUNCTION();

		std::string result;
		std::ifstream in(filepath, std::ios::in | std::ios::binary);
		if (in) {
			in.seekg(0, std::ios::end);
			result.resize(in.tellg());
			in.seekg(0, std::ios::beg);
			in.read(&result[0], result.size());
			in.close();
		}
		else {
			R2D_CORE_ERROR("Could not open shader file: {0}", filepath);
		}
		return result;
	}

	std::unordered_map<GLenum, std::string> OpenGLShader::PreProcess(const std::string& source)
	{
		R2D_PROFILE_FUNCTION();

		std::unordered_map<GLenum, std::string> shaderSources;

		const char* typeToken = "#type";
		size_t typeTokenLength = strlen(typeToken);
		size_t pos = source.find(typeToken, 0);
		while (pos != std::string::npos) {
			size_t eol = source.find_first_of("\r\n", pos);
			R2D_CORE_ASSERT(eol != std::string::npos, "Syntax error in shader source code!");
			size_t begin = pos + typeTokenLength + 1; // Skip the space after #type
			std::string type = source.substr(begin, eol - begin);
			while (!type.empty() && (type.back() == ' ' || type.back() == '\t'))
				type.pop_back();
			R2D_CORE_ASSERT(ShaderTypeFromString(type), "Invalid shader type specified!");

			size_t nextLinePos = source.find_first_not_of("\r\n", eol);
			pos = source.find(typeToken, nextLinePos);
			shaderSources[ShaderTypeFromString(type)] =
				source.substr(nextLinePos, pos - nextLinePos);
		}

		return shaderSources;
	}

	void OpenGLShader::Compile(const std::unordered_map<GLenum, std::string>& shaderSources)
	{
		R2D_PROFILE_FUNCTION();

		const bool cacheSupported = HasProgramBinarySupport();
		uint64_t cacheHash = 0;
		std::filesystem::path cachePath;

		if (cacheSupported)
		{
			cacheHash = ComputeShaderHash(shaderSources);
			cachePath = GetShaderCachePath(m_Name, cacheHash);
			if (GLuint cachedProgram = TryLoadCachedProgram(cachePath, cacheHash))
			{
				m_RendererID = cachedProgram;
				R2D_CORE_TRACE("Shader '{0}' carregat de caché binària.", m_Name);
				return;
			}
		}

		GLuint program = glCreateProgram();
		R2D_CORE_ASSERT(shaderSources.size() <= 3, "Only support up to 3 shaders for now!");
		std::array<GLuint, 3> glShaderIDs{};
		int glShaderIDIndex = 0;
		for (auto& kv : shaderSources) {
			GLenum type = kv.first;
			const std::string& source = kv.second;

			GLuint shader = glCreateShader(type);

			const GLchar* src = source.c_str();
			glShaderSource(shader, 1, &src, 0);

			glCompileShader(shader);

			GLint isCompiled = 0;
			glGetShaderiv(shader, GL_COMPILE_STATUS, &isCompiled);
			if (isCompiled == GL_FALSE)
			{
				GLint maxLength = 0;
				glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &maxLength);

				std::vector<GLchar> infoLog(maxLength);
				glGetShaderInfoLog(shader, maxLength, &maxLength, &infoLog[0]);

				glDeleteShader(shader);
				for (int i = 0; i < glShaderIDIndex; ++i)
				{
					glDetachShader(program, glShaderIDs[i]);
					glDeleteShader(glShaderIDs[i]);
				}
				glDeleteProgram(program);

				R2D_CORE_ERROR("{0}", infoLog.data());
				R2D_CORE_ASSERT(false, "Shader compilation failed! Check the logs for details.");

				return;
			}

			glAttachShader(program, shader);
			glShaderIDs[glShaderIDIndex++] = shader;
		}

		if (cacheSupported)
			glProgramParameteri(program, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE);

		glLinkProgram(program);

		GLint isLinked = 0;
		glGetProgramiv(program, GL_LINK_STATUS, &isLinked);
		if (isLinked == GL_FALSE)
		{
			GLint maxLength = 0;
			glGetProgramiv(program, GL_INFO_LOG_LENGTH, &maxLength);

			std::vector<GLchar> infoLog(maxLength);
			glGetProgramInfoLog(program, maxLength, &maxLength, &infoLog[0]);

			glDeleteProgram(program);

			for (int i = 0; i < glShaderIDIndex; ++i)
				glDeleteShader(glShaderIDs[i]);

			R2D_CORE_ERROR("{0}", infoLog.data());
			R2D_CORE_ASSERT(false, "Shader linking failed! Check the logs for details.");

			return;
		}

		for (int i = 0; i < glShaderIDIndex; ++i)
		{
			glDetachShader(program, glShaderIDs[i]);
			glDeleteShader(glShaderIDs[i]);
		}

		m_RendererID = program;

		if (cacheSupported)
		{
			SaveCachedProgram(cachePath, cacheHash, m_RendererID);
			R2D_CORE_TRACE("Shader '{0}' compilat i desat a caché binària.", m_Name);
		}
	}

	void OpenGLShader::Bind() const {
		glUseProgram(m_RendererID);
	}

	void OpenGLShader::Unbind() const {
		glUseProgram(0);
	}

	void OpenGLShader::SetInt(const std::string& name, int value)
	{
		UploadUniformInt(name, value);
	}

	void OpenGLShader::SetIntArray(const std::string& name, int* values, uint32_t count)
	{
		UploadUniformIntArray(name, values, count);
	}

	void OpenGLShader::SetFloat(const std::string& name, float value)
	{
		UploadUniformFloat(name, value);
	}

	void OpenGLShader::SetFloat2(const std::string& name, const glm::vec2& value)
	{
		UploadUniformFloat2(name, value);
	}

	void OpenGLShader::SetFloat3(const std::string& name, const glm::vec3& value)
	{
		UploadUniformFloat3(name, value);
	}

	void OpenGLShader::SetFloat4(const std::string& name, const glm::vec4& value)
	{
		UploadUniformFloat4(name, value);
	}

	void OpenGLShader::SetMat4(const std::string& name, const glm::mat4& value)
	{
		UploadUniformMat4(name, value);
	}

	void OpenGLShader::UploadUniformInt(const std::string& name, int value)
	{
		GLint location = glGetUniformLocation(m_RendererID, name.c_str());
		glUniform1i(location, value);
	}

	void OpenGLShader::UploadUniformIntArray(const std::string& name, int* values, uint32_t count)
	{
		GLint location = glGetUniformLocation(m_RendererID, name.c_str());
		glUniform1iv(location, count, values);
	}

	void OpenGLShader::UploadUniformFloat(const std::string& name, float value)
	{
		GLint location = glGetUniformLocation(m_RendererID, name.c_str());
		glUniform1f(location, value);
	}

	void OpenGLShader::UploadUniformFloat2(const std::string& name, const glm::vec2& vector)
	{
		GLint location = glGetUniformLocation(m_RendererID, name.c_str());
		glUniform2f(location, vector.x, vector.y);
	}

	void OpenGLShader::UploadUniformFloat3(const std::string& name, const glm::vec3& vector)
	{
		GLint location = glGetUniformLocation(m_RendererID, name.c_str());
		glUniform3f(location, vector.x, vector.y, vector.z);
	}

	void OpenGLShader::UploadUniformFloat4(const std::string& name, const glm::vec4& vector)
	{
		GLint location = glGetUniformLocation(m_RendererID, name.c_str());
		glUniform4f(location, vector.x, vector.y, vector.z, vector.w);
	}

	void OpenGLShader::UploadUniformMat3(const std::string& name, const glm::mat3& matrix)
	{
		GLint location = glGetUniformLocation(m_RendererID, name.c_str());
		glUniformMatrix3fv(location, 1, GL_FALSE, glm::value_ptr(matrix));
	}

	void OpenGLShader::UploadUniformMat4(const std::string& name, const glm::mat4& matrix)
	{
		GLint location = glGetUniformLocation(m_RendererID, name.c_str());
		glUniformMatrix4fv(location, 1, GL_FALSE, glm::value_ptr(matrix));
	}

} // namespace Runic2D

