#include "pch.h"
#include "DX12SwapChain.h"
#include "DX12RenderTexture.h"
#include "DX12ResourceTypes.h"
#include "DX12CommandExecuter.h"
#include "Platform/GraphicWindow.h"
#include "Rendering/BackBufferCopyShader.h"
#include <Core/Logger.h>
#include <d3dcompiler.h>

#pragma comment(lib, "d3dcompiler.lib")

namespace LuxonEngine::Rendering::DX12 {
	namespace {
		ComPtr<ID3DBlob> CompileCopyStage(const char* entryPoint, const char* target)
		{
			ComPtr<ID3DBlob> byteCode;
			ComPtr<ID3DBlob> errors;

			if (FAILED(D3DCompile(BACK_BUFFER_COPY_SHADER, sizeof(BACK_BUFFER_COPY_SHADER) - 1, "BackBufferCopy", nullptr, nullptr,
				entryPoint, target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &byteCode, &errors))) {
				if (errors != nullptr)
					Logger::LogError(static_cast<const char*>(errors->GetBufferPointer()));

				return nullptr;
			}

			return byteCode;
		}

		D3D12_RESOURCE_BARRIER Transition(ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after)
		{
			return D3D12_RESOURCE_BARRIER{
				.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
				.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE,
				.Transition = D3D12_RESOURCE_TRANSITION_BARRIER{
					.pResource = resource,
					.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
					.StateBefore = before,
					.StateAfter = after,
				},
			};
		}
	}

	DX12SwapChain::DX12SwapChain() = default;

	DX12SwapChain::~DX12SwapChain()
	{
		if (m_copyExecuter != nullptr)
			m_copyExecuter->WaitForIdle();

		ReleaseBackBuffers();
	}

	bool DX12SwapChain::Initialize(IDXGIFactory7* factory, ID3D12Device10* device, const GPUSwapChainDesc& desc)
	{
		if (factory == nullptr || device == nullptr || desc.window == nullptr)
			return false;

		DXGI_FORMAT format = ToDXGIFormat(desc.format);

		if (format == DXGI_FORMAT_UNKNOWN)
			return false;

		m_device = device;
		m_format = desc.format;
		m_bufferCount = desc.bufferCount;
		m_width = desc.window->GetWidth();
		m_height = desc.window->GetHeight();
		m_vsync = desc.vsync;

		BOOL tearingSupported = FALSE;
		if (SUCCEEDED(factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearingSupported, sizeof(tearingSupported))))
			m_tearingSupported = tearingSupported == TRUE;

		m_flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH | (m_tearingSupported ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0);

		D3D12_COMMAND_QUEUE_DESC queueDesc{ .Type = D3D12_COMMAND_LIST_TYPE_DIRECT };

		if (FAILED(device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&m_queue))))
			return false;

		DXGI_SWAP_CHAIN_DESC1 swapChainDesc{
			.Width = m_width,
			.Height = m_height,
			.Format = format,
			.Stereo = false,
			.SampleDesc = DXGI_SAMPLE_DESC{ .Count = 1, .Quality = 0 },
			.BufferUsage = DXGI_USAGE_BACK_BUFFER | DXGI_USAGE_RENDER_TARGET_OUTPUT,
			.BufferCount = m_bufferCount,
			.Scaling = DXGI_SCALING_STRETCH,
			.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
			.AlphaMode = DXGI_ALPHA_MODE_IGNORE,
			.Flags = m_flags,
		};

		DXGI_SWAP_CHAIN_FULLSCREEN_DESC fullScreenDesc{};
		fullScreenDesc.Windowed = true;

		ComPtr<IDXGISwapChain1> swapChain1;

		if (FAILED(factory->CreateSwapChainForHwnd(m_queue.Get(), desc.window->GetHandle(), &swapChainDesc, &fullScreenDesc, nullptr, &swapChain1)))
			return false;

		if (FAILED(swapChain1.As(&m_swapChain)))
			return false;

		D3D12_DESCRIPTOR_HEAP_DESC heapDesc{
			.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
			.NumDescriptors = m_bufferCount,
			.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
		};

		if (FAILED(device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&m_rtvHeap))))
			return false;

		return CreateCopyPipeline() && CreateBackBuffers();
	}

	bool DX12SwapChain::CreateCopyPipeline()
	{
		D3D12_DESCRIPTOR_RANGE sourceRange{
			.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV,
			.NumDescriptors = 1,
			.BaseShaderRegister = 0,
			.RegisterSpace = 0,
			.OffsetInDescriptorsFromTableStart = 0,
		};

		D3D12_ROOT_PARAMETER sourceParameter{
			.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
			.DescriptorTable = D3D12_ROOT_DESCRIPTOR_TABLE{ .NumDescriptorRanges = 1, .pDescriptorRanges = &sourceRange },
			.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL,
		};

		D3D12_STATIC_SAMPLER_DESC sampler{
			.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR,
			.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
			.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
			.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
			.MaxLOD = D3D12_FLOAT32_MAX,
			.ShaderRegister = 0,
			.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL,
		};

		D3D12_ROOT_SIGNATURE_DESC rootDesc{
			.NumParameters = 1,
			.pParameters = &sourceParameter,
			.NumStaticSamplers = 1,
			.pStaticSamplers = &sampler,
			.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE,
		};

		ComPtr<ID3DBlob> signature;
		ComPtr<ID3DBlob> errors;

		if (FAILED(D3D12SerializeRootSignature(&rootDesc, D3D_ROOT_SIGNATURE_VERSION_1, &signature, &errors)))
			return false;

		if (FAILED(m_device->CreateRootSignature(0, signature->GetBufferPointer(), signature->GetBufferSize(), IID_PPV_ARGS(&m_copyRootSignature))))
			return false;

		ComPtr<ID3DBlob> vertexShader = CompileCopyStage("VSMain", "vs_5_1");
		ComPtr<ID3DBlob> pixelShader = CompileCopyStage("PSMain", "ps_5_1");

		if (vertexShader == nullptr || pixelShader == nullptr)
			return false;

		D3D12_GRAPHICS_PIPELINE_STATE_DESC pipelineDesc{};
		pipelineDesc.pRootSignature = m_copyRootSignature.Get();
		pipelineDesc.VS = { vertexShader->GetBufferPointer(), vertexShader->GetBufferSize() };
		pipelineDesc.PS = { pixelShader->GetBufferPointer(), pixelShader->GetBufferSize() };
		pipelineDesc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
		pipelineDesc.SampleMask = UINT_MAX;
		pipelineDesc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
		pipelineDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
		pipelineDesc.RasterizerState.DepthClipEnable = TRUE;
		pipelineDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		pipelineDesc.NumRenderTargets = 1;
		pipelineDesc.RTVFormats[0] = ToDXGIFormat(m_format);
		pipelineDesc.SampleDesc.Count = 1;

		if (FAILED(m_device->CreateGraphicsPipelineState(&pipelineDesc, IID_PPV_ARGS(&m_copyPipeline))))
			return false;

		D3D12_DESCRIPTOR_HEAP_DESC sourceHeapDesc{
			.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
			.NumDescriptors = 1,
			.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,
		};

		if (FAILED(m_device->CreateDescriptorHeap(&sourceHeapDesc, IID_PPV_ARGS(&m_copySourceHeap))))
			return false;

		if (FAILED(m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_copyAllocator))))
			return false;

		if (FAILED(m_device->CreateCommandList1(0, D3D12_COMMAND_LIST_TYPE_DIRECT, D3D12_COMMAND_LIST_FLAG_NONE, IID_PPV_ARGS(&m_copyCommandList))))
			return false;

		ComPtr<ID3D12Fence1> fence;

		if (FAILED(m_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence))))
			return false;

		m_copyExecuter = std::make_unique<DX12CommandExecuter>(m_queue, fence);
		return true;
	}

	void DX12SwapChain::CopyToBackBuffer(GPUTexture* sourceTexture)
	{
		DX12Texture* source = dynamic_cast<DX12Texture*>(sourceTexture);

		if (source == nullptr || m_copyExecuter == nullptr || m_backBuffers.empty())
			return;

		DX12RenderTexture* backBuffer = m_backBuffers[m_swapChain->GetCurrentBackBufferIndex()].get();

		m_device->CopyDescriptorsSimple(1, m_copySourceHeap->GetCPUDescriptorHandleForHeapStart(), source->GetSrvHandle(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

		m_copyAllocator->Reset();
		m_copyCommandList->Reset(m_copyAllocator.Get(), m_copyPipeline.Get());

		const D3D12_RESOURCE_STATES sourceState = source->GetState();
		const bool transitionSource = sourceState != D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

		D3D12_RESOURCE_BARRIER barriers[2] = {
			Transition(backBuffer->GetResource(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET),
			Transition(source->GetResource(), sourceState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE),
		};
		m_copyCommandList->ResourceBarrier(transitionSource ? 2 : 1, barriers);

		const D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = backBuffer->GetRtvHandle();
		m_copyCommandList->OMSetRenderTargets(1, &rtvHandle, FALSE, nullptr);

		D3D12_VIEWPORT viewport{ 0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height), 0.0f, 1.0f };
		D3D12_RECT scissor{ 0, 0, static_cast<LONG>(m_width), static_cast<LONG>(m_height) };
		m_copyCommandList->RSSetViewports(1, &viewport);
		m_copyCommandList->RSSetScissorRects(1, &scissor);

		ID3D12DescriptorHeap* heaps[] = { m_copySourceHeap.Get() };
		m_copyCommandList->SetDescriptorHeaps(1, heaps);
		m_copyCommandList->SetGraphicsRootSignature(m_copyRootSignature.Get());
		m_copyCommandList->SetGraphicsRootDescriptorTable(0, m_copySourceHeap->GetGPUDescriptorHandleForHeapStart());
		m_copyCommandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		m_copyCommandList->DrawInstanced(3, 1, 0, 0);

		barriers[0] = Transition(backBuffer->GetResource(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
		barriers[1] = Transition(source->GetResource(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, sourceState);
		m_copyCommandList->ResourceBarrier(transitionSource ? 2 : 1, barriers);

		m_copyExecuter->ExecuteAndWait(m_copyCommandList.Get());
	}

	bool DX12SwapChain::AcquireNextImage()
	{
		return m_swapChain != nullptr;
	}

	bool DX12SwapChain::Present()
	{
		UINT syncInterval = m_vsync ? 1 : 0;
		UINT presentFlags = (m_vsync == false && m_tearingSupported) ? DXGI_PRESENT_ALLOW_TEARING : 0;

		return SUCCEEDED(m_swapChain->Present(syncInterval, presentFlags));
	}

	bool DX12SwapChain::Resize(UInt32 width, UInt32 height)
	{
		m_copyExecuter->WaitForIdle();
		ReleaseBackBuffers();

		if (FAILED(m_swapChain->ResizeBuffers(m_bufferCount, width, height, DXGI_FORMAT_UNKNOWN, m_flags)))
			return false;

		DXGI_SWAP_CHAIN_DESC1 desc{};
		if (SUCCEEDED(m_swapChain->GetDesc1(&desc))) {
			m_width = desc.Width;
			m_height = desc.Height;
		}

		return CreateBackBuffers();
	}

	bool DX12SwapChain::CreateBackBuffers()
	{
		UInt32 incrementSize = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
		D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = m_rtvHeap->GetCPUDescriptorHandleForHeapStart();
		DXGI_FORMAT format = ToDXGIFormat(m_format);

		for (UInt32 i = 0; i < m_bufferCount; i++) {
			ComPtr<ID3D12Resource2> resource;

			if (FAILED(m_swapChain->GetBuffer(i, IID_PPV_ARGS(&resource)))) {
				ReleaseBackBuffers();
				return false;
			}

			D3D12_RENDER_TARGET_VIEW_DESC rtvDesc{
				.Format = format,
				.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D,
				.Texture2D = D3D12_TEX2D_RTV{ .MipSlice = 0, .PlaneSlice = 0 },
			};
			m_device->CreateRenderTargetView(resource.Get(), &rtvDesc, rtvHandle);

			m_backBuffers.push_back(std::make_unique<DX12RenderTexture>(resource, m_width, m_height, format,
				D3D12_CPU_DESCRIPTOR_HANDLE{}, D3D12_CPU_DESCRIPTOR_HANDLE{}, rtvHandle));

			rtvHandle.ptr += incrementSize;
		}

		return true;
	}

	void DX12SwapChain::ReleaseBackBuffers()
	{
		m_backBuffers.clear();
	}
}
