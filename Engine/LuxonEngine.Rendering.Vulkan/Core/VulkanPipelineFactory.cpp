#include "vulkan-pch.h"
#include "VulkanPipelineFactory.h"
#include "Mesh/VulkanMeshPipelineModule.h"
#include "Mesh/SPIRVMeshProgram.h"
#include "Rasterization/VulkanRasterizationPipelineModule.h"
#include "Rasterization/SPIRVRasterizationProgram.h"
#include "Compute/VulkanComputePipelineModule.h"
#include "Compute/SPIRVComputeProgram.h"
#include "RayTracing/VulkanRayTracingPipelineModule.h"
#include "RayTracing/SPIRVRayTracingProgram.h"
#include "Rendering/Material.h"
#include "Core/VulkanResourceTypes.h"
#include "Core/GameEntity.h"
#include <vector>

namespace LuxonEngine::Rendering::Vulkan {
	VulkanPipelineFactory::VulkanPipelineFactory(VkDevice device)
		:m_device(device)
	{

	}

	VulkanPipelineFactory::~VulkanPipelineFactory()
	{
		for (auto& [formats, renderPass] : m_renderPasses)
			vkDestroyRenderPass(m_device, renderPass, nullptr);
	}

	VkRenderPass VulkanPipelineFactory::GetCompatibleRenderPass(const std::vector<VkFormat>& colorFormats, VkFormat depthFormat)
	{
		std::vector<VkFormat> key = colorFormats;
		key.push_back(depthFormat);

		auto it = m_renderPasses.find(key);

		if (it != m_renderPasses.end())
			return it->second;

		std::vector<VkAttachmentDescription> attachments;
		std::vector<VkAttachmentReference> colorRefs;

		for (VkFormat format : colorFormats) {
			colorRefs.push_back(VkAttachmentReference{ .attachment = (UInt32)attachments.size(), .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL });

			attachments.push_back(VkAttachmentDescription{
				.format = format,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
			});
		}

		VkAttachmentReference depthRef{ .attachment = (UInt32)attachments.size(), .layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };

		if (depthFormat != VK_FORMAT_UNDEFINED) {
			attachments.push_back(VkAttachmentDescription{
				.format = depthFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
				.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
			});
		}

		VkSubpassDescription subpass{
			.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
			.colorAttachmentCount = (UInt32)colorRefs.size(),
			.pColorAttachments = colorRefs.data(),
			.pDepthStencilAttachment = depthFormat != VK_FORMAT_UNDEFINED ? &depthRef : nullptr,
		};

		VkSubpassDependency dependency{
			.srcSubpass = VK_SUBPASS_EXTERNAL,
			.dstSubpass = 0,
			.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
			.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
			.srcAccessMask = 0,
			.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
				VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
		};

		VkRenderPassCreateInfo renderPassInfo{
			.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
			.attachmentCount = (UInt32)attachments.size(),
			.pAttachments = attachments.data(),
			.subpassCount = 1,
			.pSubpasses = &subpass,
			.dependencyCount = 1,
			.pDependencies = &dependency,
		};

		VkRenderPass renderPass = VK_NULL_HANDLE;

		if (vkCreateRenderPass(m_device, &renderPassInfo, nullptr, &renderPass) != VK_SUCCESS)
			return VK_NULL_HANDLE;

		m_renderPasses[key] = renderPass;
		return renderPass;
	}

	Ptr<RayTracing::VulkanRayTracingPipelineModule> VulkanPipelineFactory::CreateRayTracingModule(const ref<Material>& globalMaterial, const std::vector<ref<GameEntity>>& entities, std::string& error)
	{
		if (globalMaterial == nullptr) {
			error = "Material is null";
			return nullptr;
		}

		auto globalProgram = std::dynamic_pointer_cast<RayTracing::SPIRVRayTracingProgram>(globalMaterial->GetProgram());

		if (globalProgram == nullptr || globalProgram->IsGlobal() == false) {
			error = "Program is not a global ray tracing shader program";
			return nullptr;
		}

		auto rayTracingPipeline = std::make_unique<RayTracing::VulkanRayTracingPipelineModule>();

		if (rayTracingPipeline->Initialize(entities, globalMaterial) == false) {
			error = "Failed to initialize the ray tracing pipeline";
			return nullptr;
		}

		return rayTracingPipeline;
	}

	Ptr<Compute::VulkanComputePipelineModule> VulkanPipelineFactory::CreateComputeModule(const ShaderProgram* program, Material* material, std::string& error)
	{
		auto computeProgram = dynamic_cast<const Compute::SPIRVComputeProgram*>(program);

		if (computeProgram == nullptr) {
			error = "Program is not a compute shader program";
			return nullptr;
		}

		if (computeProgram->GetPipelineLayout() == VK_NULL_HANDLE) {
			error = "Pipeline layout of the compute program is not created";
			return nullptr;
		}

		VkComputePipelineCreateInfo pipelineCreateInfo{
			.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0,
			.stage = computeProgram->GetStageInfo(),
			.layout = computeProgram->GetPipelineLayout(),
			.basePipelineHandle = VK_NULL_HANDLE,
			.basePipelineIndex = -1,
		};

		VkPipeline pipeline = VK_NULL_HANDLE;

		if (vkCreateComputePipelines(m_device, VK_NULL_HANDLE, 1, &pipelineCreateInfo, nullptr, &pipeline) != VK_SUCCESS) {
			error = "Failed to create compute pipeline";
			return nullptr;
		}

		return std::make_unique<Compute::VulkanComputePipelineModule>(m_device, pipeline, computeProgram, material);
	}

	Ptr<Rasterization::VulkanRasterizationPipelineModule> VulkanPipelineFactory::CreateRasterizationModule(const ShaderProgram* program, Material* material, VkRenderPass renderPass, const Rasterization::RasterizationPipelineProperties& properties, std::string& error)
	{
		auto rasterizationProgram = dynamic_cast<const Rasterization::SPIRVRasterizationProgram*>(program);

		if (rasterizationProgram == nullptr) {
			error = "Program is not a rasterization shader program";
			return nullptr;
		}

		if (rasterizationProgram->GetPipelineLayout() == VK_NULL_HANDLE) {
			error = "Pipeline layout of the rasterization program is not created";
			return nullptr;
		}

		switch (properties.topology) {
		case VK_PRIMITIVE_TOPOLOGY_POINT_LIST:
		case VK_PRIMITIVE_TOPOLOGY_LINE_LIST:
		case VK_PRIMITIVE_TOPOLOGY_LINE_STRIP:
		case VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST:
		case VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP:
			break;
		default:
			error = "Unsupported primitive topology of the rasterization pipeline";
			return nullptr;
		}

		if (properties.renderTargetFormats.size() > 8) {
			error = "Too many render target formats in the rasterization pipeline properties";
			return nullptr;
		}

		auto& inputAssembly = rasterizationProgram->GetInputAssemblyReflection();

		VkVertexInputBindingDescription bindingDescription{
			.binding = 0,
			.stride = inputAssembly.stride,
			.inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
		};

		VkPipelineVertexInputStateCreateInfo vertexInputInfo{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0,
			.vertexBindingDescriptionCount = inputAssembly.attributes.empty() ? 0u : 1u,
			.pVertexBindingDescriptions = &bindingDescription,
			.vertexAttributeDescriptionCount = (UInt32)inputAssembly.attributes.size(),
			.pVertexAttributeDescriptions = inputAssembly.attributes.empty() ? nullptr : inputAssembly.attributes.data(),
		};

		VkPipelineInputAssemblyStateCreateInfo inputAssemblyInfo{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0,
			.topology = properties.topology,
			.primitiveRestartEnable = VK_FALSE,
		};

		GraphicsPipelineState state{
			.stages = &rasterizationProgram->GetStageInfos(),
			.layout = rasterizationProgram->GetPipelineLayout(),
			.renderPass = renderPass,
			.vertexInput = &vertexInputInfo,
			.inputAssembly = &inputAssemblyInfo,
			.enableDepthTest = properties.enableDepthTest,
			.cullMode = properties.cullMode,
			.renderTargetCount = properties.renderTargetFormats.empty() ? (UInt32)rasterizationProgram->GetRenderTargetReflection().formats.size() : (UInt32)properties.renderTargetFormats.size(),
		};

		VkPipeline pipeline = CreateGraphicsPipeline(state, error);

		if (pipeline == VK_NULL_HANDLE)
			return nullptr;

		return std::make_unique<Rasterization::VulkanRasterizationPipelineModule>(m_device, pipeline, rasterizationProgram, material);
	}

	VkPipeline VulkanPipelineFactory::CreateGraphicsPipeline(const GraphicsPipelineState& state, std::string& error)
	{
		VkPipelineViewportStateCreateInfo viewportStateInfo{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0,
			.viewportCount = 1,
			.pViewports = nullptr,
			.scissorCount = 1,
			.pScissors = nullptr,
		};

		VkPipelineRasterizationStateCreateInfo rasterizationStateInfo{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0,
			.depthClampEnable = VK_FALSE,
			.rasterizerDiscardEnable = VK_FALSE,
			.polygonMode = VK_POLYGON_MODE_FILL,
			.cullMode = state.cullMode,
			.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
			.depthBiasEnable = VK_FALSE,
			.lineWidth = 1.0f,
		};

		VkPipelineMultisampleStateCreateInfo multisampleStateInfo{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0,
			.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
			.sampleShadingEnable = VK_FALSE,
			.minSampleShading = 1.0f,
			.pSampleMask = nullptr,
			.alphaToCoverageEnable = VK_FALSE,
			.alphaToOneEnable = VK_FALSE,
		};

		VkPipelineDepthStencilStateCreateInfo depthStencilState{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0,
			.depthTestEnable = state.enableDepthTest ? VK_TRUE : VK_FALSE,
			.depthWriteEnable = state.enableDepthTest ? VK_TRUE : VK_FALSE,
			.depthCompareOp = VK_COMPARE_OP_LESS,
			.depthBoundsTestEnable = VK_FALSE,
			.stencilTestEnable = VK_FALSE,
			.front = {},
			.back = {},
			.minDepthBounds = 0.0f,
			.maxDepthBounds = 1.0f,
		};

		VkPipelineColorBlendAttachmentState colorBlendAttachmentState{
			.blendEnable = VK_FALSE,
			.srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
			.dstColorBlendFactor = VK_BLEND_FACTOR_ZERO,
			.colorBlendOp = VK_BLEND_OP_ADD,
			.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
			.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
			.alphaBlendOp = VK_BLEND_OP_ADD,
			.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
		};

		std::vector<VkPipelineColorBlendAttachmentState> colorBlendAttachments(state.renderTargetCount, colorBlendAttachmentState);

		VkPipelineColorBlendStateCreateInfo colorBlendStateInfo{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0,
			.logicOpEnable = VK_FALSE,
			.logicOp = VK_LOGIC_OP_COPY,
			.attachmentCount = (UInt32)colorBlendAttachments.size(),
			.pAttachments = colorBlendAttachments.empty() ? nullptr : colorBlendAttachments.data(),
			.blendConstants = { 0.0f, 0.0f, 0.0f, 0.0f },
		};

		std::vector<VkDynamicState> dynamicStates = {
			VK_DYNAMIC_STATE_VIEWPORT,
			VK_DYNAMIC_STATE_SCISSOR,
		};

		VkPipelineDynamicStateCreateInfo dynamicStateInfo{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0,
			.dynamicStateCount = (UInt32)dynamicStates.size(),
			.pDynamicStates = dynamicStates.data(),
		};

		VkGraphicsPipelineCreateInfo pipelineCreateInfo{
			.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0,
			.stageCount = (UInt32)state.stages->size(),
			.pStages = state.stages->data(),
			.pVertexInputState = state.vertexInput,
			.pInputAssemblyState = state.inputAssembly,
			.pTessellationState = nullptr,
			.pViewportState = &viewportStateInfo,
			.pRasterizationState = &rasterizationStateInfo,
			.pMultisampleState = &multisampleStateInfo,
			.pDepthStencilState = &depthStencilState,
			.pColorBlendState = &colorBlendStateInfo,
			.pDynamicState = &dynamicStateInfo,
			.layout = state.layout,
			.renderPass = state.renderPass,
			.subpass = 0,
			.basePipelineHandle = VK_NULL_HANDLE,
			.basePipelineIndex = -1,
		};

		VkPipeline pipeline = VK_NULL_HANDLE;

		if (vkCreateGraphicsPipelines(m_device, VK_NULL_HANDLE, 1, &pipelineCreateInfo, nullptr, &pipeline) != VK_SUCCESS) {
			error = "Failed to create graphics pipeline";
			return VK_NULL_HANDLE;
		}

		return pipeline;
	}

	Ptr<MeshShading::VulkanMeshPipelineModule> VulkanPipelineFactory::CreateMeshModule(const ShaderProgram* program, Material* material, VkRenderPass renderPass, const MeshShading::MeshPipelineProperties& properties, std::string& error)
	{
		auto meshProgram = dynamic_cast<const MeshShading::SPIRVMeshProgram*>(program);

		if (meshProgram == nullptr) {
			error = "Program is not a mesh shader program";
			return nullptr;
		}

		if (meshProgram->GetPipelineLayout() == VK_NULL_HANDLE) {
			error = "Pipeline layout of the mesh program is not created";
			return nullptr;
		}

		GraphicsPipelineState state{
			.stages = &meshProgram->GetStageInfos(),
			.layout = meshProgram->GetPipelineLayout(),
			.renderPass = renderPass,
			.vertexInput = nullptr,
			.inputAssembly = nullptr,
			.enableDepthTest = properties.enableDepthTest,
			.cullMode = VK_CULL_MODE_NONE,
			.renderTargetCount = meshProgram->GetRenderTargetCount(),
		};

		VkPipeline pipeline = CreateGraphicsPipeline(state, error);

		if (pipeline == VK_NULL_HANDLE)
			return nullptr;

		return std::make_unique<MeshShading::VulkanMeshPipelineModule>(m_device, pipeline, meshProgram, material);
	}

	namespace {
		VkPrimitiveTopology ToVkTopology(GPUPrimitiveTopology topology, bool strip)
		{
			switch (topology) {
			case GPUPrimitiveTopology::Point: return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
			case GPUPrimitiveTopology::Line: return strip ? VK_PRIMITIVE_TOPOLOGY_LINE_STRIP : VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
			default: return strip ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
			}
		}

		VkCullModeFlags ToVkCullMode(GPUCullMode cullMode)
		{
			switch (cullMode) {
			case GPUCullMode::Front: return VK_CULL_MODE_FRONT_BIT;
			case GPUCullMode::Back: return VK_CULL_MODE_BACK_BIT;
			default: return VK_CULL_MODE_NONE;
			}
		}

		std::vector<VkFormat> ToVkFormats(const std::vector<GPUFormat>& formats)
		{
			std::vector<VkFormat> result;
			for (GPUFormat format : formats)
				result.push_back(ToVkFormat(format));
			return result;
		}
	}

	Ptr<GPURasterizationPipeline> VulkanPipelineFactory::CreateRasterizationPipeline(const ShaderProgram* program, Material* material, const GPURasterizationPipelineProperties& properties, std::string& error)
	{
		auto rasterizationProgram = dynamic_cast<const Rasterization::SPIRVRasterizationProgram*>(program);

		if (rasterizationProgram == nullptr) {
			error = "Program is not a rasterization shader program";
			return nullptr;
		}

		Rasterization::RasterizationPipelineProperties vulkanProperties{
			.enableDepthTest = properties.enableDepthTest,
			.topology = ToVkTopology(properties.topology, properties.stripTopology),
			.cullMode = ToVkCullMode(properties.cullMode),
			.renderTargetFormats = ToVkFormats(properties.renderTargetFormats),
		};

		const std::vector<VkFormat>& colorFormats = vulkanProperties.renderTargetFormats.empty() ? rasterizationProgram->GetRenderTargetReflection().formats : vulkanProperties.renderTargetFormats;
		VkRenderPass renderPass = GetCompatibleRenderPass(colorFormats, ToVkFormat(properties.depthFormat));

		if (renderPass == VK_NULL_HANDLE) {
			error = "Failed to create the render pass of the rasterization pipeline";
			return nullptr;
		}

		return CreateRasterizationModule(program, material, renderPass, vulkanProperties, error);
	}

	Ptr<GPUMeshPipeline> VulkanPipelineFactory::CreateMeshPipeline(const ShaderProgram* program, Material* material, const GPUMeshPipelineProperties& properties, std::string& error)
	{
		if (properties.renderTargetFormats.empty()) {
			error = "The render target formats are required to create a mesh pipeline";
			return nullptr;
		}

		VkRenderPass renderPass = GetCompatibleRenderPass(ToVkFormats(properties.renderTargetFormats), ToVkFormat(properties.depthFormat));

		if (renderPass == VK_NULL_HANDLE) {
			error = "Failed to create the render pass of the mesh pipeline";
			return nullptr;
		}

		return CreateMeshModule(program, material, renderPass, MeshShading::MeshPipelineProperties{ .enableDepthTest = properties.enableDepthTest }, error);
	}

	Ptr<GPURasterizationPipeline> VulkanPipelineFactory::CreateRasterizationPipeline(Material* material, const GPURasterizationPipelineProperties& properties, std::string& error)
	{
		if (material == nullptr) {
			error = "Material is null";
			return nullptr;
		}

		return CreateRasterizationPipeline(material->GetProgram().get(), material, properties, error);
	}

	Ptr<GPURasterizationPipeline> VulkanPipelineFactory::CreateRasterizationPipeline(const ShaderProgram* program, const GPURasterizationPipelineProperties& properties, std::string& error)
	{
		return CreateRasterizationPipeline(program, nullptr, properties, error);
	}

	Ptr<GPUMeshPipeline> VulkanPipelineFactory::CreateMeshPipeline(Material* material, const GPUMeshPipelineProperties& properties, std::string& error)
	{
		if (material == nullptr) {
			error = "Material is null";
			return nullptr;
		}

		return CreateMeshPipeline(material->GetProgram().get(), material, properties, error);
	}

	Ptr<GPUMeshPipeline> VulkanPipelineFactory::CreateMeshPipeline(const ShaderProgram* program, const GPUMeshPipelineProperties& properties, std::string& error)
	{
		return CreateMeshPipeline(program, nullptr, properties, error);
	}

	Ptr<GPUComputePipeline> VulkanPipelineFactory::CreateComputePipeline(Material* material, std::string& error)
	{
		if (material == nullptr) {
			error = "Material is null";
			return nullptr;
		}

		return CreateComputeModule(material->GetProgram().get(), material, error);
	}

	Ptr<GPUComputePipeline> VulkanPipelineFactory::CreateComputePipeline(const ShaderProgram* program, std::string& error)
	{
		return CreateComputeModule(program, nullptr, error);
	}

	Ptr<GPURayTracingPipeline> VulkanPipelineFactory::CreateRayTracingPipeline(const GPURayTracingPipelineProperties& properties, Material* globalMaterial,
		const std::vector<ref<GameEntity>>& entities, std::string& error)
	{
		return CreateRayTracingModule(ref<Material>(globalMaterial, [](Material*) {}), entities, error);
	}
}
