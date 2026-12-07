#pragma once
#include "GPUBuffer.h"
#include "GPUTexture.h"

namespace LuxonEngine {
	class GameEntity;
}

namespace LuxonEngine::Rendering {
	class GPUPipelineModule
	{
	public:
		virtual ~GPUPipelineModule() = default;

		virtual bool SetBuffer(const char* name, GPUBuffer* buffer) = 0;
		virtual bool SetTexture(const char* name, GPUTexture* texture) = 0;
		virtual bool SetEntityBuffer(GameEntity* entity, const char* name, GPUBuffer* buffer) = 0;
		virtual bool SetEntityTexture(GameEntity* entity, const char* name, GPUTexture* texture) = 0;
	};

	class GPUMaterialPipelineModule : public GPUPipelineModule
	{
	public:
		virtual bool Initialize(UInt32 entityCount = 0) = 0;
		virtual void UpdateModifiedTextures() = 0;

		template<typename T>
		bool SetEntityConstant(GameEntity* entity, const char* name, const T& value)
		{
			return SetEntityConstantData(entity, name, &value, static_cast<UInt32>(sizeof(T)));
		}

	protected:
		virtual bool SetEntityConstantData(GameEntity* entity, const char* name, const void* data, UInt32 size) = 0;
	};
}
