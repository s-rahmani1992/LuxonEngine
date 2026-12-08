#pragma once
#include "GPUBuffer.h"
#include "GPUTexture.h"

namespace LuxonEngine::Rendering {
	class GPUResourceFactory
	{
	public:
		virtual ~GPUResourceFactory() = default;

		template<typename T>
		Ptr<GPUBuffer> CreateStructuredBuffer(const GPUBufferDesc& desc, UInt32 count)
		{
			return CreateStructuredBuffer(desc, static_cast<UInt32>(sizeof(T)), count);
		}

		template<typename T>
		Ptr<GPUBuffer> CreateConstantBuffer(const GPUBufferDesc& desc)
		{
			return CreateConstantBuffer(desc, static_cast<UInt32>(sizeof(T)));
		}

		virtual Ptr<GPUTexture> CreateTexture(const GPUTextureDesc& desc) = 0;
		virtual Ptr<GPURenderTexture> CreateRenderTexture(const GPUTextureDesc& desc) = 0;
		virtual Ptr<GPUDepthTexture> CreateDepthTexture(const GPUTextureDesc& desc) = 0;

		virtual void DestroyBuffer(Ptr<GPUBuffer>& buffer) = 0;
		virtual void DestroyTexture(Ptr<GPUTexture>& texture) = 0;

		virtual void BeginFrame() {}

	protected:
		virtual Ptr<GPUBuffer> CreateStructuredBuffer(const GPUBufferDesc& desc, UInt32 stride, UInt32 count) = 0;
		virtual Ptr<GPUBuffer> CreateConstantBuffer(const GPUBufferDesc& desc, UInt32 size) = 0;
	};
}
