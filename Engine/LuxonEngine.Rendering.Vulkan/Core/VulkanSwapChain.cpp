#include "vulkan-pch.h"
#include "VulkanSwapChain.h"
#include "VulkanRenderTexture.h"
#include "VulkanResourceTypes.h"
#include "Platform/GraphicWindow.h"
#include "Rendering/BackBufferCopyShader.h"
#include <Core/Logger.h>
#include <dxcapi.h>
#include "DXCCompiler.h"
#include <algorithm>

namespace LuxonEngine::Rendering::Vulkan {
	VulkanSwapChain::VulkanSwapChain(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device, UInt32 graphicsQueueFamilyIndex, UInt32 presentQueueFamilyIndex)
		:m_instance(instance), m_physicalDevice(physicalDevice), m_device(device), m_graphicsQueueFamilyIndex(graphicsQueueFamilyIndex)
	{
		vkGetDeviceQueue(m_device, graphicsQueueFamilyIndex, 0, &m_graphicsQueue);
		vkGetDeviceQueue(m_device, presentQueueFamilyIndex, 0, &m_presentQueue);
	}

	VulkanSwapChain::~VulkanSwapChain()
	{
		vkQueueWaitIdle(m_presentQueue);

		ReleaseBackBuffers();

		vkDestroyPipeline(m_device, m_copyPipeline, nullptr);
		vkDestroyRenderPass(m_device, m_copyRenderPass, nullptr);
		vkDestroyPipelineLayout(m_device, m_copyPipelineLayout, nullptr);
		vkDestroyDescriptorPool(m_device, m_copyDescriptorPool, nullptr);
		vkDestroyDescriptorSetLayout(m_device, m_copySetLayout, nullptr);
		vkDestroySampler(m_device, m_copySampler, nullptr);
		vkDestroyFence(m_device, m_copyFence, nullptr);
		vkDestroyCommandPool(m_device, m_copyCommandPool, nullptr);

		if (m_swapChain != VK_NULL_HANDLE)
			vkDestroySwapchainKHR(m_device, m_swapChain, nullptr);

		if (m_imageAvailableSemaphore != VK_NULL_HANDLE)
			vkDestroySemaphore(m_device, m_imageAvailableSemaphore, nullptr);

		if (m_renderFinishedSemaphore != VK_NULL_HANDLE)
			vkDestroySemaphore(m_device, m_renderFinishedSemaphore, nullptr);

		if (m_surface != VK_NULL_HANDLE)
			vkDestroySurfaceKHR(m_instance, m_surface, nullptr);
	}

	bool VulkanSwapChain::Initialize(const GPUSwapChainDesc& desc)
	{
		if (desc.window == nullptr)
			return false;

		VkWin32SurfaceCreateInfoKHR surfaceInfo{
			.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR,
			.hinstance = GetModuleHandle(nullptr),
			.hwnd = desc.window->GetHandle(),
		};

		if (vkCreateWin32SurfaceKHR(m_instance, &surfaceInfo, nullptr, &m_surface) != VK_SUCCESS)
			return false;

		UInt32 formatCount = 0;
		vkGetPhysicalDeviceSurfaceFormatsKHR(m_physicalDevice, m_surface, &formatCount, nullptr);
		std::vector<VkSurfaceFormatKHR> formats(formatCount);
		vkGetPhysicalDeviceSurfaceFormatsKHR(m_physicalDevice, m_surface, &formatCount, formats.data());

		if (formats.empty())
			return false;

		VkFormat requestedFormat = ToVkFormat(desc.format);
		m_surfaceFormat = formats[0];

		for (const auto& availableFormat : formats) {
			if (availableFormat.format == requestedFormat && availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
				m_surfaceFormat = availableFormat;
				break;
			}
		}

		UInt32 presentModeCount = 0;
		vkGetPhysicalDeviceSurfacePresentModesKHR(m_physicalDevice, m_surface, &presentModeCount, nullptr);
		std::vector<VkPresentModeKHR> presentModes(presentModeCount);
		vkGetPhysicalDeviceSurfacePresentModesKHR(m_physicalDevice, m_surface, &presentModeCount, presentModes.data());

		m_presentMode = VK_PRESENT_MODE_FIFO_KHR;

		if (desc.vsync == false) {
			for (VkPresentModeKHR presentMode : { VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR }) {
				if (std::find(presentModes.begin(), presentModes.end(), presentMode) != presentModes.end()) {
					m_presentMode = presentMode;
					break;
				}
			}
		}

		m_bufferCount = desc.bufferCount;

		VkSemaphoreCreateInfo semaphoreInfo{ .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };

		if (vkCreateSemaphore(m_device, &semaphoreInfo, nullptr, &m_imageAvailableSemaphore) != VK_SUCCESS ||
			vkCreateSemaphore(m_device, &semaphoreInfo, nullptr, &m_renderFinishedSemaphore) != VK_SUCCESS)
			return false;

		if (CreateCopyResources(m_graphicsQueueFamilyIndex) == false || CreateCopyRenderPass() == false || CreateCopyPipeline() == false) {
			Logger::LogError("Failed to create the back buffer copy pipeline");
			return false;
		}

		return CreateSwapChain(VK_NULL_HANDLE, desc.window->GetWidth(), desc.window->GetHeight());
	}

	bool VulkanSwapChain::AcquireNextImage()
	{
		VkResult result = vkAcquireNextImageKHR(m_device, m_swapChain, UINT64_MAX, m_imageAvailableSemaphore, VK_NULL_HANDLE, &m_currentIndex);

		return result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR;
	}

	bool VulkanSwapChain::Present()
	{
		VkPresentInfoKHR presentInfo{
			.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
			.waitSemaphoreCount = 1,
			.pWaitSemaphores = &m_renderFinishedSemaphore,
			.swapchainCount = 1,
			.pSwapchains = &m_swapChain,
			.pImageIndices = &m_currentIndex,
		};

		VkResult result = vkQueuePresentKHR(m_presentQueue, &presentInfo);
		vkQueueWaitIdle(m_presentQueue);

		return result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR;
	}

	bool VulkanSwapChain::Resize(UInt32 width, UInt32 height)
	{
		vkDeviceWaitIdle(m_device);

		ReleaseBackBuffers();

		VkSwapchainKHR oldSwapChain = m_swapChain;
		m_swapChain = VK_NULL_HANDLE;

		bool result = CreateSwapChain(oldSwapChain, width, height);

		if (oldSwapChain != VK_NULL_HANDLE)
			vkDestroySwapchainKHR(m_device, oldSwapChain, nullptr);

		return result;
	}

	bool VulkanSwapChain::CreateSwapChain(VkSwapchainKHR oldSwapChain, UInt32 fallbackWidth, UInt32 fallbackHeight)
	{
		VkSurfaceCapabilitiesKHR capabilities;
		vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_physicalDevice, m_surface, &capabilities);

		m_extent = capabilities.currentExtent;

		if (m_extent.width == 0xFFFFFFFF) {
			m_extent.width = std::clamp(fallbackWidth, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
			m_extent.height = std::clamp(fallbackHeight, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
		}

		UInt32 imageCount = (std::max)(m_bufferCount, capabilities.minImageCount);

		if (capabilities.maxImageCount > 0)
			imageCount = (std::min)(imageCount, capabilities.maxImageCount);

		VkSwapchainCreateInfoKHR swapChainInfo{
			.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
			.surface = m_surface,
			.minImageCount = imageCount,
			.imageFormat = m_surfaceFormat.format,
			.imageColorSpace = m_surfaceFormat.colorSpace,
			.imageExtent = m_extent,
			.imageArrayLayers = 1,
			.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
			.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
			.preTransform = capabilities.currentTransform,
			.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
			.presentMode = m_presentMode,
			.clipped = VK_TRUE,
			.oldSwapchain = oldSwapChain,
		};

		if (vkCreateSwapchainKHR(m_device, &swapChainInfo, nullptr, &m_swapChain) != VK_SUCCESS)
			return false;

		UInt32 actualCount = 0;
		vkGetSwapchainImagesKHR(m_device, m_swapChain, &actualCount, nullptr);
		std::vector<VkImage> images(actualCount);
		vkGetSwapchainImagesKHR(m_device, m_swapChain, &actualCount, images.data());

		auto createView = [&](VkImage image) {
			VkImageViewCreateInfo viewInfo{
				.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
				.image = image,
				.viewType = VK_IMAGE_VIEW_TYPE_2D,
				.format = m_surfaceFormat.format,
				.subresourceRange = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1 },
			};

			VkImageView view = VK_NULL_HANDLE;
			vkCreateImageView(m_device, &viewInfo, nullptr, &view);
			return view;
		};

		for (VkImage image : images) {
			m_backBuffers.push_back(std::make_unique<VulkanRenderTexture>(m_device, image, VK_NULL_HANDLE, createView(image),
				m_extent.width, m_extent.height, m_surfaceFormat.format, createView(image), false));
		}

		for (auto& backBuffer : m_backBuffers) {
			VkImageView attachmentView = backBuffer->GetAttachmentView();
			VkFramebufferCreateInfo framebufferInfo{
				.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
				.renderPass = m_copyRenderPass,
				.attachmentCount = 1,
				.pAttachments = &attachmentView,
				.width = m_extent.width,
				.height = m_extent.height,
				.layers = 1,
			};

			VkFramebuffer framebuffer = VK_NULL_HANDLE;

			if (vkCreateFramebuffer(m_device, &framebufferInfo, nullptr, &framebuffer) != VK_SUCCESS)
				return false;

			m_copyFramebuffers.push_back(framebuffer);
		}

		m_currentIndex = 0;
		return true;
	}

	void VulkanSwapChain::ReleaseBackBuffers()
	{
		for (VkFramebuffer framebuffer : m_copyFramebuffers)
			vkDestroyFramebuffer(m_device, framebuffer, nullptr);

		m_copyFramebuffers.clear();
		m_backBuffers.clear();
	}

	bool VulkanSwapChain::CreateCopyResources(UInt32 graphicsQueueFamilyIndex)
	{
		VkCommandPoolCreateInfo poolInfo{
			.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
			.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
			.queueFamilyIndex = graphicsQueueFamilyIndex,
		};

		if (vkCreateCommandPool(m_device, &poolInfo, nullptr, &m_copyCommandPool) != VK_SUCCESS)
			return false;

		VkCommandBufferAllocateInfo commandBufferInfo{
			.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
			.commandPool = m_copyCommandPool,
			.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
			.commandBufferCount = 1,
		};

		if (vkAllocateCommandBuffers(m_device, &commandBufferInfo, &m_copyCommandBuffer) != VK_SUCCESS)
			return false;

		VkFenceCreateInfo fenceInfo{ .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };

		if (vkCreateFence(m_device, &fenceInfo, nullptr, &m_copyFence) != VK_SUCCESS)
			return false;

		VkSamplerCreateInfo samplerInfo{
			.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
			.magFilter = VK_FILTER_LINEAR,
			.minFilter = VK_FILTER_LINEAR,
			.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
			.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
			.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
			.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
		};

		if (vkCreateSampler(m_device, &samplerInfo, nullptr, &m_copySampler) != VK_SUCCESS)
			return false;

		VkDescriptorSetLayoutBinding bindings[] = {
			{ .binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT },
			{ .binding = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT, .pImmutableSamplers = &m_copySampler },
		};

		VkDescriptorSetLayoutCreateInfo setLayoutInfo{
			.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
			.bindingCount = 2,
			.pBindings = bindings,
		};

		if (vkCreateDescriptorSetLayout(m_device, &setLayoutInfo, nullptr, &m_copySetLayout) != VK_SUCCESS)
			return false;

		VkDescriptorPoolSize poolSizes[] = {
			{ VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1 },
			{ VK_DESCRIPTOR_TYPE_SAMPLER, 1 },
		};

		VkDescriptorPoolCreateInfo descriptorPoolInfo{
			.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
			.maxSets = 1,
			.poolSizeCount = 2,
			.pPoolSizes = poolSizes,
		};

		if (vkCreateDescriptorPool(m_device, &descriptorPoolInfo, nullptr, &m_copyDescriptorPool) != VK_SUCCESS)
			return false;

		VkDescriptorSetAllocateInfo setInfo{
			.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
			.descriptorPool = m_copyDescriptorPool,
			.descriptorSetCount = 1,
			.pSetLayouts = &m_copySetLayout,
		};

		if (vkAllocateDescriptorSets(m_device, &setInfo, &m_copyDescriptorSet) != VK_SUCCESS)
			return false;

		VkPipelineLayoutCreateInfo pipelineLayoutInfo{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
			.setLayoutCount = 1,
			.pSetLayouts = &m_copySetLayout,
		};

		return vkCreatePipelineLayout(m_device, &pipelineLayoutInfo, nullptr, &m_copyPipelineLayout) == VK_SUCCESS;
	}

	bool VulkanSwapChain::CreateCopyRenderPass()
	{
		VkAttachmentDescription attachment{
			.format = m_surfaceFormat.format,
			.samples = VK_SAMPLE_COUNT_1_BIT,
			.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
			.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
			.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
			.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
			.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
			.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
		};

		VkAttachmentReference colorReference{ .attachment = 0, .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };

		VkSubpassDescription subpass{
			.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
			.colorAttachmentCount = 1,
			.pColorAttachments = &colorReference,
		};

		VkSubpassDependency dependency{
			.srcSubpass = VK_SUBPASS_EXTERNAL,
			.dstSubpass = 0,
			.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			.srcAccessMask = 0,
			.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
		};

		VkRenderPassCreateInfo renderPassInfo{
			.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
			.attachmentCount = 1,
			.pAttachments = &attachment,
			.subpassCount = 1,
			.pSubpasses = &subpass,
			.dependencyCount = 1,
			.pDependencies = &dependency,
		};

		return vkCreateRenderPass(m_device, &renderPassInfo, nullptr, &m_copyRenderPass) == VK_SUCCESS;
	}

	bool VulkanSwapChain::CreateCopyPipeline()
	{
		DXC::DXCCompiler compiler;
		std::string error;

		if (compiler.Initialize(error) == false) {
			Logger::LogError(error);
			return false;
		}

		auto createModule = [&](const wchar_t* entryPoint, const wchar_t* target) {
			DXC::DXCCompileOptions options;
			options.entryPoint = entryPoint;
			options.targetProfile = target;
			options.defines = { L"_VULKAN" };
			options.arguments = { L"-spirv", L"-fspv-target-env=vulkan1.3", L"-O3" };

			VkShaderModule shaderModule = VK_NULL_HANDLE;
			Microsoft::WRL::ComPtr<IDxcBlob> byteCode;

			if (compiler.Compile(BACK_BUFFER_COPY_SHADER, sizeof(BACK_BUFFER_COPY_SHADER) - 1, options, byteCode, error) == false) {
				Logger::LogError(error);
				return shaderModule;
			}

			VkShaderModuleCreateInfo moduleInfo{
				.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
				.codeSize = byteCode->GetBufferSize(),
				.pCode = static_cast<const uint32_t*>(byteCode->GetBufferPointer()),
			};

			vkCreateShaderModule(m_device, &moduleInfo, nullptr, &shaderModule);
			return shaderModule;
		};

		VkShaderModule vertexModule = createModule(L"VSMain", L"vs_6_0");
		VkShaderModule fragmentModule = createModule(L"PSMain", L"ps_6_0");

		VkPipelineShaderStageCreateInfo stages[] = {
			{ .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vertexModule, .pName = "VSMain" },
			{ .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fragmentModule, .pName = "PSMain" },
		};

		VkPipelineVertexInputStateCreateInfo vertexInput{ .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
		VkPipelineInputAssemblyStateCreateInfo inputAssembly{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
			.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
		};
		VkPipelineViewportStateCreateInfo viewportState{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
			.viewportCount = 1,
			.scissorCount = 1,
		};
		VkPipelineRasterizationStateCreateInfo rasterization{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
			.polygonMode = VK_POLYGON_MODE_FILL,
			.cullMode = VK_CULL_MODE_NONE,
			.lineWidth = 1.0f,
		};
		VkPipelineMultisampleStateCreateInfo multisample{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
			.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
		};
		VkPipelineColorBlendAttachmentState blendAttachment{
			.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
		};
		VkPipelineColorBlendStateCreateInfo colorBlend{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
			.attachmentCount = 1,
			.pAttachments = &blendAttachment,
		};
		VkDynamicState dynamicStates[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
		VkPipelineDynamicStateCreateInfo dynamicState{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
			.dynamicStateCount = 2,
			.pDynamicStates = dynamicStates,
		};

		VkGraphicsPipelineCreateInfo pipelineInfo{
			.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
			.stageCount = 2,
			.pStages = stages,
			.pVertexInputState = &vertexInput,
			.pInputAssemblyState = &inputAssembly,
			.pViewportState = &viewportState,
			.pRasterizationState = &rasterization,
			.pMultisampleState = &multisample,
			.pColorBlendState = &colorBlend,
			.pDynamicState = &dynamicState,
			.layout = m_copyPipelineLayout,
			.renderPass = m_copyRenderPass,
		};

		const bool created = vertexModule != VK_NULL_HANDLE && fragmentModule != VK_NULL_HANDLE &&
			vkCreateGraphicsPipelines(m_device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &m_copyPipeline) == VK_SUCCESS;

		vkDestroyShaderModule(m_device, vertexModule, nullptr);
		vkDestroyShaderModule(m_device, fragmentModule, nullptr);
		return created;
	}

	void VulkanSwapChain::CopyToBackBuffer(GPUTexture* sourceTexture)
	{
		VulkanTexture* source = dynamic_cast<VulkanTexture*>(sourceTexture);

		if (source == nullptr || m_currentIndex >= m_copyFramebuffers.size())
			return;

		VkDescriptorImageInfo imageInfo{ .imageView = source->GetView(), .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
		VkWriteDescriptorSet write{
			.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
			.dstSet = m_copyDescriptorSet,
			.dstBinding = 0,
			.descriptorCount = 1,
			.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
			.pImageInfo = &imageInfo,
		};
		vkUpdateDescriptorSets(m_device, 1, &write, 0, nullptr);

		vkResetFences(m_device, 1, &m_copyFence);
		vkResetCommandBuffer(m_copyCommandBuffer, 0);

		VkCommandBufferBeginInfo beginInfo{ .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
		vkBeginCommandBuffer(m_copyCommandBuffer, &beginInfo);

		VkImageMemoryBarrier barrier{
			.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
			.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_SHADER_READ_BIT,
			.oldLayout = source->GetLayout(),
			.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
			.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
			.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
			.image = source->GetImage(),
			.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS },
		};
		vkCmdPipelineBarrier(m_copyCommandBuffer, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

		VkRenderPassBeginInfo renderPassBegin{
			.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
			.renderPass = m_copyRenderPass,
			.framebuffer = m_copyFramebuffers[m_currentIndex],
			.renderArea = { { 0, 0 }, m_extent },
		};
		vkCmdBeginRenderPass(m_copyCommandBuffer, &renderPassBegin, VK_SUBPASS_CONTENTS_INLINE);

		VkViewport viewport{ 0.0f, 0.0f, static_cast<float>(m_extent.width), static_cast<float>(m_extent.height), 0.0f, 1.0f };
		VkRect2D scissor{ { 0, 0 }, m_extent };
		vkCmdBindPipeline(m_copyCommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, m_copyPipeline);
		vkCmdBindDescriptorSets(m_copyCommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, m_copyPipelineLayout, 0, 1, &m_copyDescriptorSet, 0, nullptr);
		vkCmdSetViewport(m_copyCommandBuffer, 0, 1, &viewport);
		vkCmdSetScissor(m_copyCommandBuffer, 0, 1, &scissor);
		vkCmdDraw(m_copyCommandBuffer, 3, 1, 0, 0);
		vkCmdEndRenderPass(m_copyCommandBuffer);

		barrier.srcAccessMask = 0;
		barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
		barrier.oldLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		barrier.newLayout = source->GetLayout();
		vkCmdPipelineBarrier(m_copyCommandBuffer, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

		vkEndCommandBuffer(m_copyCommandBuffer);

		VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		VkSubmitInfo submitInfo{
			.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
			.waitSemaphoreCount = 1,
			.pWaitSemaphores = &m_imageAvailableSemaphore,
			.pWaitDstStageMask = &waitStage,
			.commandBufferCount = 1,
			.pCommandBuffers = &m_copyCommandBuffer,
			.signalSemaphoreCount = 1,
			.pSignalSemaphores = &m_renderFinishedSemaphore,
		};

		vkQueueSubmit(m_graphicsQueue, 1, &submitInfo, m_copyFence);
		vkWaitForFences(m_device, 1, &m_copyFence, VK_TRUE, 20000000000ull);
	}
}
