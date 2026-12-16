#pragma once
#include "../../export.h"
#include "../GPURendererSetup.h"
#include "../GPURasterizationPipeline.h"
#include "../GPUComputePipeline.h"
#include "../GPURenderPass.h"
#include "../GPUComputePass.h"

namespace LuxonEngine {
	class PostProcess;
	class DecalPostProcess;
}

namespace LuxonEngine::Rendering {
	class Material;
}

namespace LuxonEngine::Rendering {
	class LUXON_CORE_API DecalPostProcessSetup
	{
	public:
		DecalPostProcessSetup() = default;
		DecalPostProcessSetup(const DecalPostProcessSetup&) = delete;
		DecalPostProcessSetup& operator=(const DecalPostProcessSetup&) = delete;
		~DecalPostProcessSetup();

		void Setup(std::span<PostProcess* const> postProcesses, GPURendererSetupContext& context);
		void Update(std::span<const Ptr<PostProcess>> postProcesses);
		void Teardown();

	private:
		struct DrawnEntity {
			const GPURendererEntity* rendererEntity = nullptr;
			ref<GPUMeshController> meshController;
		};

		struct Decal {
			const DecalPostProcess* source = nullptr;
			ref<Material> heightMaterial;
			Ptr<GPURenderTexture> heightTexture;
			Ptr<GPURasterizationPipeline> heightPipeline;
			Ptr<GPURenderPass> heightPass;
			ref<Material> material;
			Ptr<GPUComputePipeline> pipeline;
			Ptr<GPUComputePass> pass;
		};

		bool SetupGBuffer(std::span<const DrawnEntity> drawn, GPURendererSetupContext& context);
		bool SetupHeightPass(Decal& data, std::span<const DrawnEntity> drawn, GPURendererSetupContext& context);
		void SetupDecal(const DecalPostProcess& decal, std::span<const DrawnEntity> drawn, GPURendererSetupContext& context);
		static void SetDecalValues(Material& material, const DecalPostProcess& decal);

		GPUResourceFactory* m_resourceFactory = nullptr;
		Ptr<GPURenderTexture> m_positionTexture;
		Ptr<GPURenderTexture> m_maskTexture;
		Ptr<GPUDepthTexture> m_depthTexture;
		Ptr<GPUDepthTexture> m_heightDepthTexture;
		ref<Material> m_gBufferMaterial;
		Ptr<GPURasterizationPipeline> m_gBufferPipeline;
		Ptr<GPURenderPass> m_gBufferPass;
		std::vector<Decal> m_decals;
	};
}
