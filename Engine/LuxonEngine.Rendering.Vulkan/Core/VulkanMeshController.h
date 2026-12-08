#pragma once
#include "vulkan-pch.h"
#include "Rendering/GPUMeshController.h"
#include "VulkanBuffer.h"

namespace LuxonEngine {
	class Mesh;
}

namespace LuxonEngine::Rendering::Vulkan {
	namespace RayTracing {
		struct VulkanBLASBuildInfo;
	}

	class VulkanBufferFactory;

	class VulkanMeshController : public GPUMeshController
	{
	public: 		
		VulkanMeshController(const ref<Mesh>& mesh, const VkDevice device);
		bool Initialize(const ref<VulkanBufferFactory>& bufferFactory);
		inline VkBuffer GetVertexBuffer() { return m_vertexBuffer; }
		inline VkBuffer GetIndexBuffer() { return m_indexBuffer; }
		inline ref<Mesh> GetMesh() { return m_mesh; }
		void CopyCommand(VkCommandBuffer commandBuffer, VkBuffer stageBuffer, UInt32 offset);
		void GetBLASBuildInfo(RayTracing::VulkanBLASBuildInfo* blasBuildInfo);
		GPUBuffer* GetVertexGPUBuffer() override;
		GPUBuffer* GetIndexGPUBuffer() override;
		void Release();
	private:
		Ptr<VulkanBuffer> CreateStorageBuffer(VkDeviceMemory memory, VkDeviceSize size);

		ref<Mesh> m_mesh;
		VkDevice m_device;

		VkBuffer m_vertexBuffer;
		VkDeviceMemory m_vertexBufferMemory;

		VkBuffer m_indexBuffer;
		VkDeviceMemory m_indexBufferMemory;

		Ptr<VulkanBuffer> m_vertexStorageBuffer;
		Ptr<VulkanBuffer> m_indexStorageBuffer;
	};
}
