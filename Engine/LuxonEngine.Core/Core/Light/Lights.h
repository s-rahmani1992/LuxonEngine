#pragma once
#include <vector>
#include <algorithm>
#include <cstddef>
#include "../../BasicTypes.h"
#include "../Vector3.h"
#include "../Color.h"
#include "../Vector2.h"

namespace LuxonEngine {
	struct Attenuation {
		Float c0 = 0.0f;
		Float c1 = 0.0f;
		Float c2 = 1.0f;
	};

	struct DirectionalLight {
		Color color = Color(1.0f, 1.0f, 1.0f, 1.0f);
		Vector3 direction = Vector3(1.0f, 0.0f, 0.0f);
		float intensity = 1.0f;
	};

	struct PointLight {
		Color color = Color(1.0f, 1.0f, 1.0f, 1.0f);
		Vector3 position = Vector3(0.0f, 0.0f, 0.0f);
		float intensity = 1.0f;
		Attenuation attenuation;
		float radius = 1.0f;
	};

	struct SceneLightData {
		std::vector<DirectionalLight> directionalLights;
		std::vector<PointLight> pointLights;
	};

	struct LightGPU {
		static constexpr UInt32 MaxLights = 10;

		DirectionalLight directionalLights[MaxLights];
		PointLight pointLights[MaxLights];
		UInt32 directionalLightCount = 0;
		UInt32 pointLightCount = 0;
	};

	static_assert(offsetof(LightGPU, pointLights) == LightGPU::MaxLights * sizeof(DirectionalLight));
	static_assert(offsetof(LightGPU, directionalLightCount) == LightGPU::MaxLights * (sizeof(DirectionalLight) + sizeof(PointLight)));

	inline LightGPU MakeLightGPU(const SceneLightData& lights)
	{
		LightGPU result;
		result.directionalLightCount = static_cast<UInt32>((std::min)(lights.directionalLights.size(), static_cast<size_t>(LightGPU::MaxLights)));
		result.pointLightCount = static_cast<UInt32>((std::min)(lights.pointLights.size(), static_cast<size_t>(LightGPU::MaxLights)));
		std::copy_n(lights.directionalLights.begin(), result.directionalLightCount, result.directionalLights);
		std::copy_n(lights.pointLights.begin(), result.pointLightCount, result.pointLights);
		return result;
	}
}