#pragma once
#include "Core/VulkanRendererSetup.h"
#include "Rendering/GPURasterizationPipeline.h"
#include <vector>

namespace LuxonEngine::Rendering {
	class Material;
}

namespace LuxonEngine::Rendering::Vulkan {
	namespace Rasterization {
		class VulkanRasterizationPipelineModule;
	}

	class VulkanEditorOverrideRendererSetup : public IVulkanRendererSetup
	{
	public:
		void SetOverrideMaterial(Material* material) { m_overrideMaterial = material; }

		virtual void Setup(std::span<VulkanRendererEntity> entities, VulkanPassSetupContext& context) override;
		virtual void Teardown() override;

	private:
		Material* m_overrideMaterial = nullptr;
		std::vector<Ptr<GPURasterizationPipeline>> m_pipelines;
	};
}
