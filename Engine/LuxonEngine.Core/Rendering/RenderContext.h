#pragma once
#include "../BasicTypes.h"
#include "../export.h"
#include "../Core/Matrix4.h"
#include "../Core/Vector3.h"
#include "../Core/Camera/Camera.h"
#include "GPUAssetManager.h"
#include "GPUBuffer.h"
#include "GPUResourceFactory.h"
#include "GPUDeviceManager.h"
#include <string>
#include <vector>

namespace LuxonEngine {
	class Mesh;
	class GameEntity;
	struct SceneLightData;
	class Scene;
}

namespace LuxonEngine::Rendering {
	class ShaderProgram;
	class ShaderRegistery;

	struct TransformGPU {
	public:
		Matrix4 modelMatrix;
		Matrix4 rotationMatrix;
		Matrix4 modelViewMatrix;
	};

	struct GPUEntityData {
	public:
		ref<GameEntity> gameEntity;
		Ptr<GPUBuffer> transformBuffer;
	};

	class LUXON_CORE_API RenderContext {
	public:
		RenderContext(const RenderContext&) = delete;
		RenderContext& operator=(const RenderContext&) = delete;
		virtual ~RenderContext();

		bool InitializeInternal(GPUDeviceManager* deviceManager, const GPUTextureDesc& textureDesc, GPUSwapChain* swapChain);
		void Render();
		void Resize(UInt32 width, UInt32 height);

		virtual void Flush() = 0;
		virtual bool PrepareScene(const ref<Scene>& scene) = 0;

	protected:
		RenderContext() = default;

		virtual bool InitializeCompoents() = 0;
		virtual bool RenderToTarget() = 0;
		virtual void ReleaseTargetResources() = 0;
		virtual bool CreateTargetResources() = 0;
		virtual void AdjustTargetDesc(GPUTextureDesc& textureDesc) const {}

		struct CameraGPU {
		public:
			Matrix4 projectionMatrix;
			Matrix4 inverseProjectionMatrix;
			Matrix4 viewMatrix;
			Vector3 position;
		};

		Ptr<GPUBuffer> CreateTransformBuffer();

		bool InitializeCameraBuffer(const ref<Camera>& camera);
		bool InitializeLightBuffer(const SceneLightData& lights);
		bool CreateEntityGPUData(const std::vector<ref<GameEntity>>& entities);
		void UploadTexturesAndMeshes(const std::vector<ref<GameEntity>>& entities);
		void UpdateCameraBuffer();
		void UpdateEntityTransforms();

		static ref<ShaderProgram> FindInternalProgram(const ShaderRegistery* registery, const std::string& identifier);

		Ptr<GPURenderTexture> m_mainRenderTexture;

		GPUApiTraits m_apiTraits;
		GPUResourceFactory* m_resourceFactory = nullptr;
		GPUPipelineFactory* m_pipelineFactory = nullptr;
		GPUPassFactory* m_passFactory = nullptr;
		ShaderRegistery* m_shaderRegistery = nullptr;
		GPUAssetManager* m_assetManager = nullptr;

		ref<Camera> m_camera;
		CameraGPU m_cameraGPU;
		Ptr<GPUBuffer> m_cameraBuffer;
		Ptr<GPUBuffer> m_lightBuffer;

		std::vector<GPUEntityData> m_entityGPUData;

	private:
		bool CreateMainRenderTexture();
		void DestroyMainRenderTexture();
		void PresentTarget();

		GPUSwapChain* m_swapChain = nullptr;
		GPUTextureDesc m_targetDesc;
		TransformGPU m_transformData;
	};
}
