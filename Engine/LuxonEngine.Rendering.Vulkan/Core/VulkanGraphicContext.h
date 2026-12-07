#pragma once

#include "vulkan-pch.h"
#include "Rendering/GraphicContext.h"
#include "Rendering/GPUBuffer.h"

namespace LuxonEngine {
	namespace Platform {
		class GraphicWindow;
	}
}

namespace LuxonEngine {
	class GameEntity;
}

namespace LuxonEngine::Rendering::Vulkan {
	namespace RayTracing {
		class VulkanRayTracingPipelineModule;
	}

	class VulkanBufferFactory;
	class VulkanAssetManager;
	class VulkanShaderCompiler;

	struct TransformGPU {
	public:
		Matrix4 modelMatrix;
		Matrix4 rotationMatrix;
		Matrix4 modelViewMatrix;
	};

	class VulkanGraphicContext : public GraphicContext
	{
	public:
		VulkanGraphicContext(UInt32 surfaceQueueFamilyIndex);
		~VulkanGraphicContext();
		virtual void RegisterAssetManager(const ref<GPUAssetManager>& assetManager) override;
		virtual void RegisterShaderRegistery(const ref<ShaderCompiler>& shaderRegistery) override;
		virtual void Flush() override;
		virtual bool PrepareScene(const ref<Scene>& scene) = 0;
		virtual void Render() = 0;
		virtual void Detach() override;

	protected:
		bool InitializeCommandObjects();
		bool InitializeFencesAndSemaphores();
		bool InitializeCameraBuffer(const ref<Camera>& camera);
		bool InitializeLightBuffer(const SceneLightData& lightData);
		void UpdateCameraBuffer();
		bool CreateEntityTransformBuffers(UInt32 count, std::vector<Ptr<GPUBuffer>>& transformBuffers);
		static VkBuffer GetVkBuffer(const Ptr<GPUBuffer>& buffer);
		void BindRayTracingBuffers(RayTracing::VulkanRayTracingPipelineModule& rayTracingModule, const std::vector<ref<GameEntity>>& entities,
			const std::vector<Ptr<GPUBuffer>>& transformBuffers, std::vector<VkBuffer>& meshStorageBuffers);

		VkDevice m_logicDevice;

		VkQueue m_graphicsQueue;
		VkQueue m_presentQueue;

		VkCommandPool m_commandPool;
		VkCommandBuffer m_commandBuffer;

		VkFence m_fence;

		UInt32 m_graphicsQueueFamilyIndex;

		ref<VulkanAssetManager> m_assetManager;
		ref<VulkanShaderCompiler> m_shaderRegistery;
		ref<VulkanBufferFactory> m_bufferFactory;

		ref<Camera> m_camera;
		Ptr<GPUBuffer> m_cameraBuffer;
		UInt32 m_cameraStride;
		CameraGPU m_cameraGPU;

		Ptr<GPUBuffer> m_lightBuffer;
		UInt32 m_lightStride;
	};
}