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
}
