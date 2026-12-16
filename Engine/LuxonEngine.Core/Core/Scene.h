#pragma once
#include "../BasicTypes.h"
#include "GameEntity.h"
#include "Camera/Camera.h"
#include "Light/Lights.h"
#include "Texture2D.h"
#include "../Rendering/Material.h"
#include "Behaviour.h"
#include "PostProcess.h"
#include <vector>

namespace LuxonEngine {
	namespace Rendering {
		class Material;
	}

	class Scene {
	public:
		ref<Camera> mainCamera;
		SceneLightData lightData;
		std::vector<ref<GameEntity>> entities;
		ref<Rendering::Material> rtGlobalMaterial;
		std::vector<ref<Behaviour>> behaviours;
		std::vector<Ptr<PostProcess>> postProcesses;
		Color hybridBackgroundColor = Color(0.0f, 0.0f, 0.0f, 1.0f);
		bool canSupportRayTracing = false;
		bool canSupportHybridRendering = false;
	};
}