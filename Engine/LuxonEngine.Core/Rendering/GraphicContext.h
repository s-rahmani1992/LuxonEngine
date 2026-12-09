#pragma once
#include "../BasicTypes.h"
#include "../Core/Matrix4.h"
#include "../Core/Vector3.h"
#include "../Core/Camera/Camera.h"
#include <vector>

namespace LuxonEngine::Platform {
	class GraphicWindow;
}

namespace LuxonEngine {
	class Mesh;
	class GameEntity;
	struct SceneLightData;
	class Scene;
}

namespace LuxonEngine::Rendering {
	class GPUAssetManager;
	class GPUDeviceManager;
	class ShaderProgram;

	class GraphicContext {
	public:
		virtual ~GraphicContext() = default;
		virtual bool Initialize(GPUDeviceManager* deviceManager, Platform::GraphicWindow* window) = 0;
		virtual void Render() = 0;
		virtual void Flush() = 0;
		virtual bool PrepareScene(const ref<Scene>& scene) = 0;
		virtual void Resize(UInt32 width, UInt32 height) {}
		virtual void Detach() {}
	protected:
		struct CameraGPU {
		public:
			Matrix4 projectionMatrix;
			Matrix4 inverseProjectionMatrix;
			Matrix4 viewMatrix;
			Vector3 position;
		};

	};
}