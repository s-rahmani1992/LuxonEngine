#pragma once
#include "vulkan-pch.h"
#include "VulkanResourceState.h"
#include "Rendering/GPUPass.h"
#include <vector>

namespace LuxonEngine::Rendering::Vulkan {
	class VulkanBuffer;
	class VulkanTexture;

	struct VulkanResourceUsage
	{
		VkImage image = VK_NULL_HANDLE;
		VkBuffer buffer = VK_NULL_HANDLE;
		VulkanTexture* texture = nullptr;
		VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;
		VulkanResourceState state;
	};

	class VulkanPass : public virtual GPUPass
	{
	public:
		virtual ~VulkanPass() = default;

		void Use(VulkanTexture* texture, const VulkanResourceState& state);
		void Use(VulkanBuffer* buffer, const VulkanResourceState& state);

		void Use(GPUTexture* texture, GPUResourceUsage usage, GPUShaderStage stages) override;
		void Use(GPUBuffer* buffer, GPUResourceUsage usage, GPUShaderStage stages) override;

		inline const std::vector<VulkanResourceUsage>& GetUsages() const { return m_usages; }

		virtual void Execute(VkCommandBuffer commandBuffer) = 0;

	protected:
		void ClearUsages();

	private:
		void AddUsage(const VulkanResourceUsage& usage);

		std::vector<VulkanResourceUsage> m_usages;
	};
}
