#pragma once
#include <Core/Light/Lights.h>
#include "Core/DX12Buffer.h"
#include "Rendering/GPUResourceFactory.h"

namespace LuxonEngine::Rendering::DX12 {
	class DX12LightManager
	{
	public:
		bool Initialize(const SceneLightData& lights, GPUResourceFactory& resourceFactory);
		inline D3D12_CPU_DESCRIPTOR_HANDLE GetDescriptor() const { return m_lightBuffer->GetReadHandle(); }
	private:
		Ptr<DX12Buffer> m_lightBuffer;
	};
}