#pragma once
#include <Core/Light/Lights.h>
#include "Core/DX12Buffer.h"
#include "Rendering/GPUResourceFactory.h"

namespace LuxonEngine::Rendering::DX12 {
	class DX12LightManager
	{
	public:
		bool Initialize(const SceneLightData& lights, GPUResourceFactory& resourceFactory);
		inline GPUBuffer* GetBuffer() const { return m_lightBuffer.get(); }
	private:
		Ptr<DX12Buffer> m_lightBuffer;
	};
}