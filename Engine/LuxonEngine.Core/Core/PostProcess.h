#pragma once
#include "../BasicTypes.h"
#include "Vector2.h"
#include <boost/uuid/uuid.hpp>

namespace LuxonEngine {
	class Texture2D;

	class PostProcess {
	public:
		virtual ~PostProcess() = default;

		boost::uuids::uuid guid{};
	};

	class DecalPostProcess : public PostProcess {
	public:
		ref<Texture2D> texture;
		Vector2 position = Vector2(0.0f, 0.0f);
		Vector2 scale = Vector2(1.0f, 1.0f);
		Float angleDeg = 0.0f;
		Float alpha = 0.6f;
	};

	class RainPostProcess : public PostProcess {
	public:
		Vector2 areaPosition = Vector2(0.0f, 0.0f);
		Float areaSize = 40.0f;
		Float dropSize = 0.15f;
		Float waveSize = 0.15f;
		Float density = 0.5f;
		Float refraction = 1.0f;
		Float wetness = 0.25f;
		Float dropLife = 3.0f;
		Float waveLife = 1.0f;
		Float slideSpeed = 0.4f;
	};
}
