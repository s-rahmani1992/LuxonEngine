#include "pch.h"
#include "DX12LightManager.h"
#include <BasicTypes.h>

bool LuxonEngine::Rendering::DX12::DX12LightManager::Initialize(const SceneLightData& lights, GPUResourceFactory& resourceFactory)
{
	Ptr<GPUBuffer> buffer = resourceFactory.CreateConstantBuffer<LightGPU>(GPUBufferDesc{ .memoryType = GPUMemoryType::Upload });

	if (buffer == nullptr)
		return false;

	m_lightBuffer.reset(static_cast<DX12Buffer*>(buffer.release()));

	const LightGPU lightData = MakeLightGPU(lights);
	void* data = m_lightBuffer->Map();
	std::memcpy(data, &lightData, sizeof(LightGPU));
	m_lightBuffer->Unmap();
	return true;
}
