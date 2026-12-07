#pragma once
#include "DX12Texture.h"

namespace LuxonEngine::Rendering::DX12 {
#pragma warning(push)
#pragma warning(disable: 4250)
	class DX12DepthTexture : public DX12Texture, public GPUDepthTexture
	{
	public:
		DX12DepthTexture(ComPtr<ID3D12Resource2> resource, UInt32 width, UInt32 height, DXGI_FORMAT format,
			D3D12_CPU_DESCRIPTOR_HANDLE cpuSrvHandle, D3D12_CPU_DESCRIPTOR_HANDLE cpuDsvHandle)
			: DX12Texture(resource, width, height, format, cpuSrvHandle, {}), m_cpuDsvHandle(cpuDsvHandle) {}

		virtual void Release() override
		{
			DX12Texture::Release();
			m_cpuDsvHandle = {};
		}

		inline D3D12_CPU_DESCRIPTOR_HANDLE GetDsvHandle() const { return m_cpuDsvHandle; }

	private:
		D3D12_CPU_DESCRIPTOR_HANDLE m_cpuDsvHandle = {};
	};
#pragma warning(pop)
}
