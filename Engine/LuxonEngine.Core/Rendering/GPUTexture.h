#pragma once
#include "../BasicTypes.h"
#include <string>
#include <array>
#include <optional>

namespace LuxonEngine::Rendering {
	enum class GPUFormat
	{
		Unknown,
		R8_UINT,
		R32_UINT,
		R8G8B8A8_UNORM,
		R10G10B10A2_UNORM,
		R16G16B16A16_FLOAT,
		R16G16B16A16_UNORM,
		R32G32B32A32_FLOAT,
		B8G8R8A8_UNORM,
		D16_UNORM,
		D24_UNORM_S8_UINT,
		D32_FLOAT,
		D32_FLOAT_S8X24_UINT,
	};

	enum class GPUTextureUsage : UInt32
	{
		None = 0,
		ShaderResource = 1 << 0,
		UnorderedAccess = 1 << 1,
		TransferSource = 1 << 2,
		TransferDestination = 1 << 3,
	};

	inline constexpr GPUTextureUsage operator|(GPUTextureUsage a, GPUTextureUsage b) { return static_cast<GPUTextureUsage>(static_cast<UInt32>(a) | static_cast<UInt32>(b)); }
	inline constexpr bool HasFlag(GPUTextureUsage value, GPUTextureUsage flag) { return (static_cast<UInt32>(value) & static_cast<UInt32>(flag)) != 0; }

	struct GPUTextureDesc
	{
		UInt32 width = 1;
		UInt32 height = 1;
		UInt32 mipLevels = 1;
		GPUFormat format = GPUFormat::Unknown;
		GPUTextureUsage usage = GPUTextureUsage::None;
		std::optional<std::array<float, 4>> clearColor;
		std::wstring name;
	};

	class GPUTexture
	{
	public:
		virtual ~GPUTexture() = default;

		virtual UInt32 GetWidth() const = 0;
		virtual UInt32 GetHeight() const = 0;
		virtual GPUFormat GetGPUFormat() const = 0;
	};

	class GPURenderTexture : public virtual GPUTexture
	{
	};

	class GPUDepthTexture : public virtual GPUTexture
	{
	};
}
