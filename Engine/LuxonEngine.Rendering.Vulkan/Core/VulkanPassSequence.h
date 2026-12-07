#pragma once
#include "VulkanPass.h"
#include "Rendering/GPUPassSequence.h"
#include <vector>

namespace LuxonEngine::Rendering::Vulkan {
	class VulkanTexture;
	class VulkanSwapChain;

	class VulkanPassSequence : public GPUPassSequence
	{
	public:
		~VulkanPassSequence() override;

		bool Initialize(VkDevice device, VkQueue queue, UInt32 queueFamilyIndex);

		void AddPass(VulkanPass* pass);

		void AddPass(GPUPass* pass) override;
		void SetSwapChain(GPUSwapChain* swapChain) override;
		void Clear() override;
		bool Compile() override;
		void Execute() override;
		void WaitForIdle() override;
	private:
		void Record(VkCommandBuffer commandBuffer, UInt32 backBufferIndex);

		VkDevice m_device = VK_NULL_HANDLE;
		VkQueue m_queue = VK_NULL_HANDLE;
		VkCommandPool m_commandPool = VK_NULL_HANDLE;
		VkCommandBuffer m_commandBuffer = VK_NULL_HANDLE;
		VkFence m_fence = VK_NULL_HANDLE;
		VulkanSwapChain* m_swapChain = nullptr;

		struct BarrierBatch
		{
			VkPipelineStageFlags srcStages = 0;
			VkPipelineStageFlags dstStages = 0;
			std::vector<VkImageMemoryBarrier> imageBarriers;
			std::vector<VkBufferMemoryBarrier> bufferBarriers;
		};

		struct EntryState
		{
			VulkanTexture* texture = nullptr;
			VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
		};

		std::vector<VulkanPass*> m_passes;
		std::vector<VkImage> m_backBuffers;

		std::vector<std::vector<BarrierBatch>> m_passBarriers;
		std::vector<BarrierBatch> m_endBarriers;
		BarrierBatch m_prologueBarriers;
		std::vector<EntryState> m_entryStates;

		bool m_compiled = false;
		bool m_prologueDone = false;
	};
}
