#pragma once
#include "SwapChainRenderContext.h"
#include "GPURayTracingPipeline.h"

namespace LuxonEngine::Rendering {
	class Material;

	class LUXON_CORE_API RayTracingRenderContext : public RenderContext {
	public:
		explicit RayTracingRenderContext(SwapChainRenderContextDesc&& desc);
		RayTracingRenderContext(const RayTracingRenderContext&) = delete;
		RayTracingRenderContext& operator=(const RayTracingRenderContext&) = delete;
		~RayTracingRenderContext();

		bool Initialize();
		virtual bool PrepareScene(const ref<Scene>& scene) override;
		virtual void Render() override;
		virtual void Flush() override;
		virtual void Resize(UInt32 width, UInt32 height) override;
		virtual void Detach() override;

	protected:
		virtual Ptr<GPUBuffer> CreateTransformBuffer() override;

	private:
		bool CreateOutputTexture();
		bool BuildPipeline();
		bool CompilePassSequence();
		void ReleasePasses();

		GPUPipelineFactory* m_pipelineFactory;
		GPUPassFactory* m_passFactory;
		GPUFormat m_outputFormat;
		GPUTextureUsage m_outputUsage;
		GPUTransformBufferKind m_transformBufferKind;

		Ptr<GPUSwapChain> m_swapChain;

		ref<Material> m_rtGlobalMaterial;
		Ptr<GPUTexture> m_outputTexture;
		Ptr<GPURayTracingPipeline> m_rayTracingPipeline;
		Ptr<GPUComputePass> m_computePass;
		Ptr<GPUCopyPass> m_copyPass;
		Ptr<GPUPassSequence> m_passSequence;
	};
}
