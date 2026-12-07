#pragma once
#include "VulkanPass.h"
#include "Rendering/GPUComputePass.h"
#include <vector>

namespace LuxonEngine::Rendering::Vulkan {
	namespace Compute {
		class VulkanComputePipelineModule;
	}

	namespace RayTracing {
		class VulkanRayTracingPipelineModule;
	}

#pragma warning(push)
#pragma warning(disable : 4250)
	class VulkanComputePass : public VulkanPass, public GPUComputePass
	{
	public:
		void AddPipeline(Compute::VulkanComputePipelineModule* pipeline);
		void AddPipeline(RayTracing::VulkanRayTracingPipelineModule* pipeline);

		void AddPipeline(GPUComputePipeline* pipeline) override;
		void AddPipeline(GPURayTracingPipeline* pipeline) override;

		virtual void Execute(VkCommandBuffer commandBuffer) override;

	private:
		std::vector<Compute::VulkanComputePipelineModule*> m_computeSteps;
		std::vector<RayTracing::VulkanRayTracingPipelineModule*> m_rayTracingSteps;
	};
#pragma warning(pop)
}
