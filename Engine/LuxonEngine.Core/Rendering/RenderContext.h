#pragma once
#include "../BasicTypes.h"
#include "../export.h"
#include "GraphicContext.h"
#include "GPUAssetManager.h"
#include "GPUBuffer.h"
#include "GPUResourceFactory.h"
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
		virtual void RegisterAssetManager(const ref<GPUAssetManager>& assetManager) override;

	protected:
		explicit RenderContext(bool flipProjectionY);

		virtual Ptr<GPUBuffer> CreateTransformBuffer() = 0;

		bool InitializeCameraBuffer(const ref<Camera>& camera);
		bool InitializeLightBuffer(const SceneLightData& lights);
		bool CreateEntityGPUData(const std::vector<ref<GameEntity>>& entities);
		void UploadTexturesAndMeshes(const std::vector<ref<GameEntity>>& entities);
		void UpdateCameraBuffer();
		void UpdateEntityTransforms();

		static ref<ShaderProgram> FindInternalProgram(const ShaderRegistery* registery, const std::string& identifier);

		GPUResourceFactory* m_resourceFactory = nullptr;
		ref<GPUAssetManager> m_assetManager;

		ref<Camera> m_camera;
		CameraGPU m_cameraGPU;
		Ptr<GPUBuffer> m_cameraBuffer;
		Ptr<GPUBuffer> m_lightBuffer;

		std::vector<GPUEntityData> m_entityGPUData;

	private:
		bool m_flipProjectionY;
		TransformGPU m_transformData;
	};
}
