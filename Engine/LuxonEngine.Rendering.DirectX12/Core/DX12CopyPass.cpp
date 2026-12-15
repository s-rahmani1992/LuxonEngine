#include "pch.h"
#include "DX12CopyPass.h"
#include "DX12Buffer.h"
#include "DX12Texture.h"

namespace LuxonEngine::Rendering::DX12 {
	void DX12CopyPass::CopyTexture(GPUTexture* source, GPUTexture* destination)
	{
		CopyTexture(dynamic_cast<DX12Texture*>(source), dynamic_cast<DX12Texture*>(destination));
	}

	void DX12CopyPass::CopyBuffer(GPUBuffer* source, GPUBuffer* destination)
	{
		CopyBuffer(static_cast<DX12Buffer*>(source), static_cast<DX12Buffer*>(destination));
	}

	void DX12CopyPass::CopyTexture(DX12Texture* source, DX12Texture* destination)
	{
		if (source == nullptr || destination == nullptr || source->GetResource() == nullptr || destination->GetResource() == nullptr)
			return;

		Use(source, D3D12_RESOURCE_STATE_COPY_SOURCE);
		Use(destination, D3D12_RESOURCE_STATE_COPY_DEST);

		m_steps.push_back(CopyStep{ .source = source->GetResource(), .destination = destination->GetResource() });
	}

	void DX12CopyPass::CopyBuffer(DX12Buffer* source, DX12Buffer* destination)
	{
		if (source == nullptr || destination == nullptr || source->GetResource() == nullptr || destination->GetResource() == nullptr)
			return;

		Use(source, D3D12_RESOURCE_STATE_COPY_SOURCE);
		Use(destination, D3D12_RESOURCE_STATE_COPY_DEST);

		m_steps.push_back(CopyStep{ .source = source->GetResource(), .destination = destination->GetResource() });
	}

	void DX12CopyPass::Execute(ID3D12GraphicsCommandList7* commandList)
	{
		for (auto& step : m_steps)
			commandList->CopyResource(step.destination, step.source);
	}
}
