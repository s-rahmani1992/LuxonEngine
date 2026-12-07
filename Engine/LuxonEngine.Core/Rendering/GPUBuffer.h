#pragma once
#include "../BasicTypes.h"
#include <string>

namespace LuxonEngine::Rendering {
	enum class GPUMemoryType
	{
		GPUOnly,
		Upload,
	};

	enum class GPUBufferUsage : UInt32
	{
		None = 0,
		UnorderedAccess = 1 << 0,
		VertexBuffer = 1 << 1,
		TransferSource = 1 << 2,
		TransferDestination = 1 << 3,
	};

	inline constexpr GPUBufferUsage operator|(GPUBufferUsage a, GPUBufferUsage b) { return static_cast<GPUBufferUsage>(static_cast<UInt32>(a) | static_cast<UInt32>(b)); }
	inline constexpr bool HasFlag(GPUBufferUsage value, GPUBufferUsage flag) { return (static_cast<UInt32>(value) & static_cast<UInt32>(flag)) != 0; }

	struct GPUBufferDesc
	{
		GPUMemoryType memoryType = GPUMemoryType::GPUOnly;
		GPUBufferUsage usage = GPUBufferUsage::None;
		std::wstring name;
	};

	class GPUBuffer
	{
	public:
		virtual ~GPUBuffer() = default;

		virtual UInt64 GetSize() const = 0;
		virtual void* Map() = 0;
		virtual void Unmap() = 0;
	};
}
