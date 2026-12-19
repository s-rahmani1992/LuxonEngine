#pragma once
#include "../../export.h"
#include "../GPURendererSetup.h"
#include "../GPURasterizationPipeline.h"
#include "../GPURayTracingPipeline.h"
#include "../GPURenderPass.h"
#include <chrono>

namespace LuxonEngine::Rendering {
	class Material;
}

namespace LuxonEngine::Rendering {
	// The reflection renderer, drawn in three phases:
	//  1. the renderers are drawn into the g buffer (position, normal, mask) by a render pass of their own
	//  2. the reflections are traced from the g buffer into the ray tracing output, by the compute pass
	//  3. the renderers are drawn into the main render pass, with the g buffer and the ray tracing output bound by name
	// The g buffer textures and the ray tracing output are added to the global descriptors of the context, so this setup has to be
	// registered before the setups whose programs read them.
	class LUXON_CORE_API GBufferRendererSetup : public GPURendererSetup
	{
	public:
		GBufferRendererSetup() = default;
		GBufferRendererSetup(const GBufferRendererSetup&) = delete;
		GBufferRendererSetup& operator=(const GBufferRendererSetup&) = delete;

		virtual void Setup(std::span<GPURendererEntity> entities, GPURendererSetupContext& context) override;
		virtual void Update() override;
		virtual void Teardown() override;

	private:
		static constexpr UInt32 TargetCount = 3;
		static constexpr UInt32 Position = 0;
		static constexpr UInt32 Normal = 1;
		static constexpr UInt32 Mask = 2;

		template<typename TextureType>
		void DestroyTexture(Ptr<TextureType>& texture);

		struct WaterGBuffer {
			ref<Material> source;
			ref<Material> gBufferMaterial;
			Ptr<GPURasterizationPipeline> pipeline;
		};

		bool SetupGBuffer(std::span<GPURendererEntity> entities, GPURendererSetupContext& context);
		void SetupRayTracing(GPURendererSetupContext& context);
		void SetupShading(std::span<GPURendererEntity> entities, GPURendererSetupContext& context);

		GPUResourceFactory* m_resourceFactory = nullptr;

		// The clear colors are also the optimized clear values of the textures. Clearing to another color makes D3D12 warn
		// (CLEARRENDERTARGETVIEW_MISMATCHINGCLEARVALUE) and is slower.
		float m_clearColors[TargetCount][4] = { { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } };
		GPUFormat m_formats[TargetCount] = { GPUFormat::R16G16B16A16_FLOAT, GPUFormat::R16G16B16A16_UNORM, GPUFormat::R32_UINT };

		Ptr<GPURenderTexture> m_renderTextures[TargetCount] = {};
		Ptr<GPUDepthTexture> m_depthTexture;
		ref<Material> m_gBufferMaterial;
		Ptr<GPURasterizationPipeline> m_gBufferRasterization; // draws the renderers into the g buffer
		Ptr<GPURenderPass> m_gBufferRenderPass;
		std::vector<WaterGBuffer> m_waterGBuffers;
		std::chrono::steady_clock::time_point m_startTime;
		std::vector<Ptr<GPURasterizationPipeline>> m_shadingPipelines; // it points to the textures above

		ref<Material> m_rayTracingMaterial; // the global material of the ray tracing pipeline, that points to it
		Ptr<GPUTexture> m_rayTracingOutput; // written by the ray tracing phase, sampled by the third phase
		Ptr<GPURayTracingPipeline> m_rayTracingPipeline;
	};
}
