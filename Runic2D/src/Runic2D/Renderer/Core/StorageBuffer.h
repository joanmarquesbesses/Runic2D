#pragma once

#include "Runic2D/Core/Base/Core.h"
#include <cstdint>

namespace Runic2D {

	class RUNIC_API StorageBuffer
	{
	public:
		virtual ~StorageBuffer() = default;

		virtual void SetData(const void* data, uint32_t size, uint32_t offset = 0) = 0;
		virtual void Bind(uint32_t binding) const = 0;
		virtual uint32_t GetSize() const = 0;

		static Ref<StorageBuffer> Create(uint32_t size, uint32_t binding);
	};

}