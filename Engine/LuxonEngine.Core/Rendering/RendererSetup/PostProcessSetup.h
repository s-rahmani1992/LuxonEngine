#pragma once
#include "../../export.h"
#include "../GPURendererSetup.h"
#include "../GPURasterizationPipeline.h"
#include "../GPUComputePipeline.h"
#include "../GPURenderPass.h"
#include "../GPUComputePass.h"
#include <Core/Vector2.h>
#include <chrono>

namespace LuxonEngine {
	class PostProcess;
	class DecalPostProcess;
	class RainPostProcess;
}

namespace LuxonEngine::Rendering {
	class Material;
}

namespace LuxonEngine::Rendering {
	class LUXON_CORE_API PostProcessSetup
	{
	public:
		PostProcessSetup() = default;
		PostProcessSetup(const PostProcessSetup&) = delete;
		PostProcessSetup& operator=(const PostProcessSetup&) = delete;
		~PostProcessSetup();

		void Setup(std::span<PostProcess* const> postProcesses, GPURendererSetupContext& context);
		void Update(std::span<const Ptr<PostProcess>> postProcesses);
		void Teardown();

	private:
		struct DrawnEntity {
			const GPURendererEntity* rendererEntity = nullptr;
			ref<GPUMeshController> meshController;
			UInt32 receiverMask = 0;
		};

		struct HeightMap {
			ref<Material> material;
			Ptr<GPURenderTexture> texture;
			Ptr<GPUDepthTexture> depth;
			Ptr<GPURasterizationPipeline> pipeline;
			Ptr<GPURenderPass> pass;
		};

		struct ComputeStep {
			ref<Material> material;
			Ptr<GPUComputePipeline> pipeline;
			Ptr<GPUComputePass> pass;
		};

		struct Effect {
			const PostProcess* source = nullptr;
			bool isRain = false;
			HeightMap heightMap;
			Ptr<GPURenderTexture> sceneColor;
			ComputeStep copy;
			ComputeStep apply;
		};

		bool SetupGBuffer(std::span<const DrawnEntity> drawn, GPURendererSetupContext& context);
		bool SetupHeightMap(HeightMap& heightMap, UInt32 size, std::span<const DrawnEntity> drawn, GPURendererSetupContext& context);
		bool SetupStep(ComputeStep& step, const std::string& programName, GPURendererSetupContext& context);
		bool SetupDecal(Effect& effect, const DecalPostProcess& decal, std::span<const DrawnEntity> drawn, GPURendererSetupContext& context);
		bool SetupRain(Effect& effect, const RainPostProcess& rain, std::span<const DrawnEntity> drawn, GPURendererSetupContext& context);
		void ReleaseEffect(Effect& effect);
		static void SetDecalValues(Effect& effect, const DecalPostProcess& decal);
		static void SetRainValues(Effect& effect, const RainPostProcess& rain);
		static void SetArea(Material& material, const Vector2& position, const Vector2& scale, Float angle);

		GPUResourceFactory* m_resourceFactory = nullptr;
		Ptr<GPURenderTexture> m_positionTexture;
		Ptr<GPURenderTexture> m_maskTexture;
		Ptr<GPURenderTexture> m_normalTexture;
		Ptr<GPURenderTexture> m_localPositionTexture;
		Ptr<GPUDepthTexture> m_depthTexture;
		ref<Material> m_gBufferMaterial;
		Ptr<GPURasterizationPipeline> m_gBufferPipeline;
		Ptr<GPURenderPass> m_gBufferPass;
		std::vector<Effect> m_effects;
		std::chrono::steady_clock::time_point m_startTime;
	};
}
