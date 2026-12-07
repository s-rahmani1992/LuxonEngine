#pragma once
#include "vulkan-pch.h"
#include "Rendering/GPUTexture.h"

namespace LuxonEngine::Rendering::Vulkan {
	inline VkFormat ToVkFormat(GPUFormat format)
	{
		switch (format) {
		case GPUFormat::R8_UINT: return VK_FORMAT_R8_UINT;
		case GPUFormat::R32_UINT: return VK_FORMAT_R32_UINT;
		case GPUFormat::R8G8B8A8_UNORM: return VK_FORMAT_R8G8B8A8_UNORM;
		case GPUFormat::B8G8R8A8_UNORM: return VK_FORMAT_B8G8R8A8_UNORM;
		case GPUFormat::R10G10B10A2_UNORM: return VK_FORMAT_A2B10G10R10_UNORM_PACK32;
		case GPUFormat::R16G16B16A16_FLOAT: return VK_FORMAT_R16G16B16A16_SFLOAT;
		case GPUFormat::R16G16B16A16_UNORM: return VK_FORMAT_R16G16B16A16_UNORM;
		case GPUFormat::R32G32B32A32_FLOAT: return VK_FORMAT_R32G32B32A32_SFLOAT;
		case GPUFormat::D16_UNORM: return VK_FORMAT_D16_UNORM;
		case GPUFormat::D24_UNORM_S8_UINT: return VK_FORMAT_D24_UNORM_S8_UINT;
		case GPUFormat::D32_FLOAT: return VK_FORMAT_D32_SFLOAT;
		case GPUFormat::D32_FLOAT_S8X24_UINT: return VK_FORMAT_D32_SFLOAT_S8_UINT;
		default: return VK_FORMAT_UNDEFINED;
		}
	}

	inline GPUFormat ToGPUFormat(VkFormat format)
	{
		switch (format) {
		case VK_FORMAT_R8_UINT: return GPUFormat::R8_UINT;
		case VK_FORMAT_R32_UINT: return GPUFormat::R32_UINT;
		case VK_FORMAT_R8G8B8A8_UNORM: return GPUFormat::R8G8B8A8_UNORM;
		case VK_FORMAT_B8G8R8A8_UNORM: return GPUFormat::B8G8R8A8_UNORM;
		case VK_FORMAT_A2B10G10R10_UNORM_PACK32: return GPUFormat::R10G10B10A2_UNORM;
		case VK_FORMAT_R16G16B16A16_SFLOAT: return GPUFormat::R16G16B16A16_FLOAT;
		case VK_FORMAT_R16G16B16A16_UNORM: return GPUFormat::R16G16B16A16_UNORM;
		case VK_FORMAT_R32G32B32A32_SFLOAT: return GPUFormat::R32G32B32A32_FLOAT;
		case VK_FORMAT_D16_UNORM: return GPUFormat::D16_UNORM;
		case VK_FORMAT_D24_UNORM_S8_UINT: return GPUFormat::D24_UNORM_S8_UINT;
		case VK_FORMAT_D32_SFLOAT: return GPUFormat::D32_FLOAT;
		case VK_FORMAT_D32_SFLOAT_S8_UINT: return GPUFormat::D32_FLOAT_S8X24_UINT;
		default: return GPUFormat::Unknown;
		}
	}
}
