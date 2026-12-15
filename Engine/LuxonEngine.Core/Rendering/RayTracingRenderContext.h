#pragma once
#include "RenderContext.h"
#include "GPUPassFactory.h"
#include "GPUPipelineFactory.h"
#include "GPURayTracingPipeline.h"

namespace LuxonEngine::Rendering {
	class Material;

	class LUXON_CORE_API RayTracingRenderContext : public RenderContext {
	public:
		RayTracingRenderContext() = default;
		RayTracingRenderContext(const RayTracingRenderContext&) = delete;
		RayTracingRenderContext& operator=(const RayTracingRenderContext&) = delete;
		~RayTracingRenderContext();

		virtual bool PrepareScene(const ref<Scene>& scene) override;
		virtual void Flush() override;

	protected:
		virtual bool InitializeCompoents() override;
		virtual bool RenderToTarget() override;
		virtual void ReleaseTargetResources() override;
		virtual bool CreateTargetResources() override;
		virtual void AdjustTargetDesc(GPUTextureDesc& textureDesc) const override;

	private:
		bool BuildPipeline();
		bool CompilePassSequence();
		void ReleasePasses();

		ref<Material> m_rtGlobalMaterial;
		Ptr<GPURayTracingPipeline> m_rayTracingPipeline;
		Ptr<GPUComputePass> m_computePass;
		Ptr<GPUPassSequence> m_passSequence;
	};
}
