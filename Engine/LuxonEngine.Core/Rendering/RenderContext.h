#pragma once
#include "../BasicTypes.h"
#include "../export.h"
#include "GraphicContext.h"
#include "GPUAssetManager.h"
#include "GPUBuffer.h"
#include "GPUResourceFactory.h"
#include "GPUDeviceManager.h"
#include <string>
#include <vector>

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

	class LUXON_CORE_API RenderContext : public GraphicContext {
	public:
		virtual bool Initialize(GPUDeviceManager* deviceManager, Platform::GraphicWindow* window) override;

	protected:
		Ptr<GPUBuffer> CreateTransformBuffer();

		bool InitializeCameraBuffer(const ref<Camera>& camera);
		bool InitializeLightBuffer(const SceneLightData& lights);
		bool CreateEntityGPUData(const std::vector<ref<GameEntity>>& entities);
		void UploadTexturesAndMeshes(const std::vector<ref<GameEntity>>& entities);
		void UpdateCameraBuffer();
		void UpdateEntityTransforms();

		static ref<ShaderProgram> FindInternalProgram(const ShaderRegistery* registery, const std::string& identifier);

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
		TransformGPU m_transformData;
	};
}
