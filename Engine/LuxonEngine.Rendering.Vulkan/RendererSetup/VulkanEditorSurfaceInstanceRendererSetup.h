#pragma once
#include "Core/VulkanRendererSetup.h"
#include "Rendering/GPUMeshPipeline.h"
#include <vector>

namespace LuxonEngine::Rendering::Vulkan {
	namespace MeshShading {
		class VulkanMeshPipelineModule;
	}

	class VulkanEditorSurfaceInstanceRendererSetup : public IVulkanRendererSetup
	{
	public:
		virtual void Setup(std::span<VulkanRendererEntity> entities, VulkanPassSetupContext& context) override;
		virtual void Teardown() override;

	private:
		std::vector<Ptr<GPUMeshPipeline>> m_pipelines;
	};
}
