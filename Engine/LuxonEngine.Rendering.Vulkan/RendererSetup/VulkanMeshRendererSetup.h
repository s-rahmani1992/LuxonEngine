#pragma once
#include "Core/VulkanRendererSetup.h"
#include "Rendering/GPURasterizationPipeline.h"
#include <vector>

namespace LuxonEngine::Rendering::Vulkan {
	namespace Rasterization {
		class VulkanRasterizationPipelineModule;
	}

	class VulkanMeshRendererSetup : public IVulkanRendererSetup
	{
	public:
		virtual void Setup(std::span<VulkanRendererEntity> entities, VulkanPassSetupContext& context) override;
		virtual void Teardown() override;

	private:
		std::vector<Ptr<GPURasterizationPipeline>> m_pipelines;
	};
}
