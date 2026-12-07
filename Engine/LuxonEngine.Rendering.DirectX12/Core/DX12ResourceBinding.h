#pragma once
#include "DX12Buffer.h"
#include "DX12Texture.h"
#include "Rendering/ShaderReflection.h"

namespace LuxonEngine::Rendering::DX12 {
	inline D3D12_CPU_DESCRIPTOR_HANDLE GetBindingHandle(const DX12Buffer& buffer, ShaderResourceKind kind)
	{
		return kind == ShaderResourceKind::RWStructuredBuffer ? buffer.GetWriteHandle() : buffer.GetReadHandle();
	}

	inline D3D12_CPU_DESCRIPTOR_HANDLE GetBindingHandle(const DX12Texture& texture, ShaderResourceKind kind)
	{
		return kind == ShaderResourceKind::RWTexture ? texture.GetUavHandle() : texture.GetSrvHandle();
	}
}
