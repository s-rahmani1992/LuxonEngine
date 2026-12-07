#pragma once
#include "BasicTypes.h"
#include "GPUTexture.h"

namespace LuxonEngine::Platform {
	class GraphicWindow;
}

namespace LuxonEngine::Rendering {
	struct GPUSwapChainDesc
	{
		Platform::GraphicWindow* window = nullptr;
		UInt32 bufferCount = 2;
		GPUFormat format = GPUFormat::R8G8B8A8_UNORM;
		GPUTextureUsage usage = GPUTextureUsage::None;
		bool vsync = true;
	};

	class GPUSwapChain
	{
	public:
		virtual ~GPUSwapChain() = default;

		virtual bool AcquireNextImage() = 0;
		virtual bool Present() = 0;
		virtual bool Resize(UInt32 width, UInt32 height) = 0;

		virtual GPURenderTexture* GetCurrentBackBuffer() = 0;
		virtual UInt32 GetCurrentBackBufferIndex() const = 0;
		virtual UInt32 GetBackBufferCount() const = 0;

		virtual UInt32 GetWidth() const = 0;
		virtual UInt32 GetHeight() const = 0;
		virtual GPUFormat GetFormat() const = 0;
	};
}
