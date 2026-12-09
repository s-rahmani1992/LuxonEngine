#pragma once
#include "SwapChainRenderContext.h"
#include "GPURayTracingPipeline.h"

namespace LuxonEngine::Rendering {
	class Material;

	class LUXON_CORE_API RayTracingRenderContext : public RenderContext {
	public:
		RayTracingRenderContext() = default;
		RayTracingRenderContext(const RayTracingRenderContext&) = delete;
		RayTracingRenderContext& operator=(const RayTracingRenderContext&) = delete;
		~RayTracingRenderContext();

		virtual bool Initialize(GPUDeviceManager* deviceManager, Platform::GraphicWindow* window) override;
		virtual bool PrepareScene(const ref<Scene>& scene) override;
		virtual void Render() override;
		virtual void Flush() override;
		virtual void Resize(UInt32 width, UInt32 height) override;
		virtual void Detach() override;

	private:
		bool CreateOutputTexture();
		bool BuildPipeline();
		bool CompilePassSequence();
		void ReleasePasses();

		Ptr<GPUSwapChain> m_swapChain;

		ref<Material> m_rtGlobalMaterial;
		Ptr<GPUTexture> m_outputTexture;
		Ptr<GPURayTracingPipeline> m_rayTracingPipeline;
		Ptr<GPUComputePass> m_computePass;
		Ptr<GPUCopyPass> m_copyPass;
		Ptr<GPUPassSequence> m_passSequence;
	};
}
