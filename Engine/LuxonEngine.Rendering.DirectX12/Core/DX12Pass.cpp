#include "pch.h"
#include "DX12Pass.h"
#include "DX12Buffer.h"
#include "DX12Texture.h"
#include "DX12ResourceState.h"
#include <Core/Logger.h>

namespace LuxonEngine::Rendering::DX12 {
	namespace {
		D3D12_RESOURCE_STATES ToResourceState(GPUResourceUsage usage, GPUShaderStage stages)
		{
			switch (usage) {
			case GPUResourceUsage::RenderTarget: return D3D12_RESOURCE_STATE_RENDER_TARGET;
			case GPUResourceUsage::DepthTarget: return D3D12_RESOURCE_STATE_DEPTH_WRITE;
			case GPUResourceUsage::ShaderResource: {
				const bool fragment = HasFlag(stages, GPUShaderStage::Fragment) || stages == GPUShaderStage::None;
				const bool nonFragment = HasFlag(stages, GPUShaderStage::Compute | GPUShaderStage::RayTracing) || stages == GPUShaderStage::None;
				return (fragment ? D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE : D3D12_RESOURCE_STATE_COMMON) | (nonFragment ? D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE : D3D12_RESOURCE_STATE_COMMON);
			}
			case GPUResourceUsage::UnorderedAccess: return D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
			case GPUResourceUsage::VertexBuffer: return D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER;
			case GPUResourceUsage::CopySource: return D3D12_RESOURCE_STATE_COPY_SOURCE;
			case GPUResourceUsage::CopyDestination: return D3D12_RESOURCE_STATE_COPY_DEST;
			default: return D3D12_RESOURCE_STATE_PRESENT;
			}
		}
	}

	void DX12Pass::Use(GPUTexture* texture, GPUResourceUsage usage, GPUShaderStage stages)
	{
		Use(dynamic_cast<DX12Texture*>(texture), ToResourceState(usage, stages));
	}

	void DX12Pass::Use(GPUBuffer* buffer, GPUResourceUsage usage, GPUShaderStage stages)
	{
		Use(static_cast<DX12Buffer*>(buffer), ToResourceState(usage, stages));
	}

	void DX12Pass::UseBackBuffer(GPUResourceUsage usage, GPUShaderStage stages)
	{
		UseBackBuffer(ToResourceState(usage, stages));
	}

	void DX12Pass::Use(DX12Texture* texture, D3D12_RESOURCE_STATES state)
	{
		if (texture == nullptr || texture->GetResource() == nullptr)
			return;

		AddUsage(DX12ResourceUsage{ .resource = texture->GetResource(), .texture = texture, .state = state });
	}

	void DX12Pass::Use(DX12Buffer* buffer, D3D12_RESOURCE_STATES state)
	{
		if (buffer == nullptr || buffer->GetResource() == nullptr)
			return;

		AddUsage(DX12ResourceUsage{ .resource = buffer->GetResource(), .buffer = buffer, .state = state });
	}

	void DX12Pass::UseBackBuffer(D3D12_RESOURCE_STATES state)
	{
		if (m_usesBackBuffer && m_backBufferState != state) {
			Logger::LogError("A pass declares two different states for the back buffer, the first one is used");
			return;
		}

		m_usesBackBuffer = true;
		m_backBufferState = state;
	}

	void DX12Pass::AddUsage(const DX12ResourceUsage& usage)
	{
		for (auto& existing : m_usages) {
			if (existing.resource != usage.resource)
				continue;

			if (existing.state == usage.state)
				return;

			if (IsReadOnlyState(existing.state) && IsReadOnlyState(usage.state))
				existing.state |= usage.state;
			else
				Logger::LogError("A pass declares two states that cannot be combined for the same resource, the first one is used");

			return;
		}

		m_usages.push_back(usage);
	}

	void DX12Pass::ClearUsages()
	{
		m_usages.clear();
		m_usesBackBuffer = false;
		m_backBufferState = D3D12_RESOURCE_STATE_COMMON;
	}
}
