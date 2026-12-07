#pragma once
#include "vulkan-pch.h"
#include "BasicTypes.h"
#include "Rendering/GPUPipelineFactory.h"
#include <string>
#include <map>
#include <vector>

namespace LuxonEngine {
	class GameEntity;
}

namespace LuxonEngine::Rendering {
	class Material;
	class ShaderProgram;
}

namespace LuxonEngine::Rendering::Vulkan {
	namespace MeshShading {
		class VulkanMeshPipelineModule;
		class SPIRVMeshProgram;

		struct MeshPipelineProperties {
			bool enableDepthTest = true;
		};
	}

	namespace Rasterization {
		class VulkanRasterizationPipelineModule;
		class SPIRVRasterizationProgram;

		struct RasterizationPipelineProperties {
			bool enableDepthTest = true;
			VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
			VkCullModeFlags cullMode = VK_CULL_MODE_NONE;
			std::vector<VkFormat> renderTargetFormats;
		};
	}

	namespace Compute {
		class VulkanComputePipelineModule;
		class SPIRVComputeProgram;
	}

	namespace RayTracing {
		class VulkanRayTracingPipelineModule;
	}

	class VulkanPipelineFactory : public GPUPipelineFactory {
	public:
		VulkanPipelineFactory(VkDevice device);
		~VulkanPipelineFactory();

		VulkanPipelineFactory(const VulkanPipelineFactory&) = delete;
		VulkanPipelineFactory& operator=(const VulkanPipelineFactory&) = delete;

		Ptr<GPURasterizationPipeline> CreateRasterizationPipeline(Material* material, const GPURasterizationPipelineProperties& properties, std::string& error) override;
		Ptr<GPURasterizationPipeline> CreateRasterizationPipeline(const ShaderProgram* program, const GPURasterizationPipelineProperties& properties, std::string& error) override;

		Ptr<GPUMeshPipeline> CreateMeshPipeline(Material* material, const GPUMeshPipelineProperties& properties, std::string& error) override;
		Ptr<GPUMeshPipeline> CreateMeshPipeline(const ShaderProgram* program, const GPUMeshPipelineProperties& properties, std::string& error) override;

		Ptr<GPUComputePipeline> CreateComputePipeline(Material* material, std::string& error) override;
		Ptr<GPUComputePipeline> CreateComputePipeline(const ShaderProgram* program, std::string& error) override;

		Ptr<GPURayTracingPipeline> CreateRayTracingPipeline(const GPURayTracingPipelineProperties& properties, Material* globalMaterial,
			const std::vector<ref<GameEntity>>& entities, std::string& error) override;

	private:
		Ptr<Compute::VulkanComputePipelineModule> CreateComputeModule(const ShaderProgram* program, Material* material, std::string& error);

		Ptr<GPURasterizationPipeline> CreateRasterizationPipeline(const ShaderProgram* program, Material* material, const GPURasterizationPipelineProperties& properties, std::string& error);

		Ptr<GPUMeshPipeline> CreateMeshPipeline(const ShaderProgram* program, Material* material, const GPUMeshPipelineProperties& properties, std::string& error);

		Ptr<RayTracing::VulkanRayTracingPipelineModule> CreateRayTracingModule(const ref<Material>& globalMaterial, const std::vector<ref<GameEntity>>& entities, std::string& error);

		VkRenderPass GetCompatibleRenderPass(const std::vector<VkFormat>& colorFormats, VkFormat depthFormat);

		struct GraphicsPipelineState {
			const std::vector<VkPipelineShaderStageCreateInfo>* stages = nullptr;
			VkPipelineLayout layout = VK_NULL_HANDLE;
			VkRenderPass renderPass = VK_NULL_HANDLE;
			const VkPipelineVertexInputStateCreateInfo* vertexInput = nullptr;
			const VkPipelineInputAssemblyStateCreateInfo* inputAssembly = nullptr;
			bool enableDepthTest = true;
			VkCullModeFlags cullMode = VK_CULL_MODE_NONE;
			UInt32 renderTargetCount = 0;
		};

		VkPipeline CreateGraphicsPipeline(const GraphicsPipelineState& state, std::string& error);

		Ptr<MeshShading::VulkanMeshPipelineModule> CreateMeshModule(const ShaderProgram* program, Material* material, VkRenderPass renderPass, const MeshShading::MeshPipelineProperties& properties, std::string& error);

		Ptr<Rasterization::VulkanRasterizationPipelineModule> CreateRasterizationModule(const ShaderProgram* program, Material* material, VkRenderPass renderPass, const Rasterization::RasterizationPipelineProperties& properties, std::string& error);

	private:
		VkDevice m_device;
		std::map<std::vector<VkFormat>, VkRenderPass> m_renderPasses;
	};
}
