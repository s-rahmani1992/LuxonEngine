#include "pch.h"
#include "DX12PipelineFactory.h"

#include "Core/GameEntity.h"
#include "Rendering/Material.h"

#include "../Mesh/DX12MeshPipelineModule.h"
#include "../Mesh/HLSLMeshProgram.h"

#include "../Rasterization/DX12RasterizationPipelineModule.h"
#include "../Rasterization/HLSLRasterizationProgram.h"

#include "../Compute/DX12ComputePipelineModule.h"
#include "../Compute/HLSLComputeProgram.h"

#include "../RayTracing/DX12RayTracingPipelineModule.h"
#include "../RayTracing/HLSLRayTracingProgram.h"
#include "Rendering/RayTracingComponent.h"

namespace {
	using namespace LuxonEngine::Rendering;
	using namespace LuxonEngine::Rendering::DX12;

	D3D12_PRIMITIVE_TOPOLOGY_TYPE ToTopologyType(GPUPrimitiveTopology topology)
	{
		switch (topology) {
		case GPUPrimitiveTopology::Point: return D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;
		case GPUPrimitiveTopology::Line: return D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE;
		default: return D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		}
	}

	D3D12_CULL_MODE ToCullMode(GPUCullMode cullMode)
	{
		switch (cullMode) {
		case GPUCullMode::Front: return D3D12_CULL_MODE_FRONT;
		case GPUCullMode::Back: return D3D12_CULL_MODE_BACK;
		default: return D3D12_CULL_MODE_NONE;
		}
	}

	std::vector<DXGI_FORMAT> ToDXGIFormats(const std::vector<GPUFormat>& formats)
	{
		std::vector<DXGI_FORMAT> result;
		for (GPUFormat format : formats)
			result.push_back(ToDXGIFormat(format));
		return result;
	}

	Rasterization::RasterizationPipelineProperties ToDX12Properties(const GPURasterizationPipelineProperties& properties)
	{
		return Rasterization::RasterizationPipelineProperties{
			.enableDepthTest = properties.enableDepthTest,
			.indexBufferEnabled = properties.indexBufferEnabled,
			.topologyType = ToTopologyType(properties.topology),
			.stripTopology = properties.stripTopology,
			.cullMode = ToCullMode(properties.cullMode),
			.renderTargetFormats = ToDXGIFormats(properties.renderTargetFormats),
			.depthFormat = ToDXGIFormat(properties.depthFormat),
		};
	}

	MeshShading::MeshPipelineProperties ToDX12Properties(const GPUMeshPipelineProperties& properties)
	{
		return MeshShading::MeshPipelineProperties{
			.enableDepthTest = properties.enableDepthTest,
			.renderTargetFormats = ToDXGIFormats(properties.renderTargetFormats),
			.depthFormat = ToDXGIFormat(properties.depthFormat),
		};
	}

	RayTracing::RayTracingPipelineProperties ToDX12Properties(const GPURayTracingPipelineProperties& properties)
	{
		return RayTracing::RayTracingPipelineProperties{
			.maxPayloadSize = properties.maxPayloadSize,
			.maxAttributeSize = properties.maxAttributeSize,
			.maxRecursionDepth = properties.maxRecursionDepth,
		};
	}
}

namespace LuxonEngine::Rendering::DX12 {
	DX12PipelineFactory::DX12PipelineFactory(ID3D12Device10* device)
		:m_device(device)
	{

	}

	Ptr<MeshShading::DX12MeshPipelineModule> DX12PipelineFactory::CreateMeshModule(const ShaderProgram* program, Material* material, const MeshShading::MeshPipelineProperties& properties, std::string& error)
	{
		auto meshProgram = dynamic_cast<const MeshShading::HLSLMeshProgram*>(program);

		if (meshProgram == nullptr) {
			error = "Program is not a mesh shader program";
			return nullptr;
		}

		D3D12_FEATURE_DATA_D3D12_OPTIONS7 options7 = {};
		if (FAILED(m_device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS7, &options7, sizeof(options7)))
			|| options7.MeshShaderTier == D3D12_MESH_SHADER_TIER_NOT_SUPPORTED) {
			error = "Mesh shaders are not supported by the device";
			return nullptr;
		}

		MeshPsoStream stream;

		stream.RootSignature.value = meshProgram->GetRootSignature().Get();
		stream.AS.value = meshProgram->GetAmplificationShaderBytecode(); // empty bytecode if the program has no amplification stage
		stream.MS.value = meshProgram->GetMeshShaderBytecode();
		stream.PS.value = meshProgram->GetPixelShaderBytecode();

		//Blend
		stream.Blend.value.AlphaToCoverageEnable = FALSE;
		stream.Blend.value.IndependentBlendEnable = FALSE;

		for (auto& renderTarget : stream.Blend.value.RenderTarget) {
			renderTarget.BlendEnable = FALSE;
			renderTarget.LogicOpEnable = FALSE;
			renderTarget.SrcBlend = D3D12_BLEND_ONE;
			renderTarget.DestBlend = D3D12_BLEND_ZERO;
			renderTarget.BlendOp = D3D12_BLEND_OP_ADD;
			renderTarget.SrcBlendAlpha = D3D12_BLEND_ONE;
			renderTarget.DestBlendAlpha = D3D12_BLEND_ZERO;
			renderTarget.BlendOpAlpha = D3D12_BLEND_OP_ADD;
			renderTarget.LogicOp = D3D12_LOGIC_OP_NOOP;
			renderTarget.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
		}

		stream.SampleMask.value = 0xFFFFFFFF;

		//Rasterizer, same as the other rasterization pipelines of the engine
		stream.Rasterizer.value = D3D12_RASTERIZER_DESC{
			.FillMode = D3D12_FILL_MODE_SOLID,
			.CullMode = D3D12_CULL_MODE_FRONT,
			.FrontCounterClockwise = FALSE,
			.DepthBias = 0,
			.DepthBiasClamp = 0.0f,
			.SlopeScaledDepthBias = 0.0f,
			.DepthClipEnable = FALSE,
			.MultisampleEnable = FALSE,
			.AntialiasedLineEnable = FALSE,
			.ForcedSampleCount = 0,
			.ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF,
		};

		//Depth buffer
		D3D12_DEPTH_STENCILOP_DESC stencilOp{
			.StencilFailOp = D3D12_STENCIL_OP_KEEP,
			.StencilDepthFailOp = D3D12_STENCIL_OP_KEEP,
			.StencilPassOp = D3D12_STENCIL_OP_KEEP,
			.StencilFunc = D3D12_COMPARISON_FUNC_ALWAYS,
		};

		stream.DepthStencil.value = D3D12_DEPTH_STENCIL_DESC{
			.DepthEnable = properties.enableDepthTest ? TRUE : FALSE,
			.DepthWriteMask = properties.enableDepthTest ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO,
			.DepthFunc = D3D12_COMPARISON_FUNC_LESS,
			.StencilEnable = FALSE,
			.StencilReadMask = 0,
			.StencilWriteMask = 0,
			.FrontFace = stencilOp,
			.BackFace = stencilOp,
		};

		//RTVs, from the render target reflection of the pixel shader
		if (properties.renderTargetFormats.empty() == false) {
			stream.RTFormats.value = D3D12_RT_FORMAT_ARRAY{};
			stream.RTFormats.value.NumRenderTargets = (UINT)properties.renderTargetFormats.size();

			for (UINT i = 0; i < stream.RTFormats.value.NumRenderTargets; i++)
				stream.RTFormats.value.RTFormats[i] = properties.renderTargetFormats[i];
		}
		else {
			stream.RTFormats.value = meshProgram->GetRenderTargetFormats();
		}

		//DSV
		stream.DSFormat.value = properties.enableDepthTest ? properties.depthFormat : DXGI_FORMAT_UNKNOWN;

		//Sampling
		stream.SampleDesc.value = DXGI_SAMPLE_DESC{
			.Count = 1,
			.Quality = 0,
		};

		D3D12_PIPELINE_STATE_STREAM_DESC streamDesc{
			.SizeInBytes = sizeof(stream),
			.pPipelineStateSubobjectStream = &stream,
		};

		ComPtr<ID3D12PipelineState> pipelineState;

		if (FAILED(m_device->CreatePipelineState(&streamDesc, IID_PPV_ARGS(&pipelineState)))) {
			error = "Failed to create mesh pipeline state";
			return nullptr;
		}

		return std::make_unique<MeshShading::DX12MeshPipelineModule>(m_device, pipelineState, meshProgram->GetRootSignature().Get(), meshProgram, material);
	}

	Ptr<Rasterization::DX12RasterizationPipelineModule> DX12PipelineFactory::CreateRasterizationModule(const ShaderProgram* program, Material* material, const Rasterization::RasterizationPipelineProperties& properties, std::string& error)
	{
		auto rasterizationProgram = dynamic_cast<const Rasterization::HLSLRasterizationProgram*>(program);

		if (rasterizationProgram == nullptr) {
			error = "Program is not a rasterization shader program";
			return nullptr;
		}

		if (properties.topologyType != D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT
			&& properties.topologyType != D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE
			&& properties.topologyType != D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE) {
			error = "Unsupported primitive topology type of the rasterization pipeline";
			return nullptr;
		}

		if (properties.renderTargetFormats.size() > D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT) {
			error = "Too many render target formats in the rasterization pipeline properties";
			return nullptr;
		}

		if (properties.stripTopology && properties.topologyType == D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT) {
			error = "A point topology can not be a strip";
			return nullptr;
		}

		IDxcBlob* vertexShader = rasterizationProgram->GetVertexShader();
		IDxcBlob* pixelShader = rasterizationProgram->GetPixelShader();
		IDxcBlob* geometryShader = rasterizationProgram->GetGeometryShader();

		if (vertexShader == nullptr) {
			error = "Rasterization program has no vertex shader";
			return nullptr;
		}

		ID3D12RootSignature* rootSignature = rasterizationProgram->GetRootSignature().Get();

		if (rootSignature == nullptr) {
			error = "Rasterization program has no root signature";
			return nullptr;
		}

		D3D12_GRAPHICS_PIPELINE_STATE_DESC pipelineStateDesc = {};

		//Input part, from the input signature of the vertex shader
		auto& inputElements = rasterizationProgram->GetInputAssemblyReflection().inputElements;

		pipelineStateDesc.InputLayout = D3D12_INPUT_LAYOUT_DESC{
			.pInputElementDescs = inputElements.empty() ? nullptr : inputElements.data(),
			.NumElements = (UINT)inputElements.size(),
		};
		pipelineStateDesc.IBStripCutValue = D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_DISABLED;
		pipelineStateDesc.PrimitiveTopologyType = properties.topologyType;

		//Shader part
		pipelineStateDesc.pRootSignature = rootSignature;
		pipelineStateDesc.VS = D3D12_SHADER_BYTECODE{ vertexShader->GetBufferPointer(), vertexShader->GetBufferSize() };

		if (pixelShader != nullptr)
			pipelineStateDesc.PS = D3D12_SHADER_BYTECODE{ pixelShader->GetBufferPointer(), pixelShader->GetBufferSize() };

		if (geometryShader != nullptr)
			pipelineStateDesc.GS = D3D12_SHADER_BYTECODE{ geometryShader->GetBufferPointer(), geometryShader->GetBufferSize() };

		//Rasterizer, same as the other rasterization pipelines of the engine
		pipelineStateDesc.RasterizerState = D3D12_RASTERIZER_DESC{
			.FillMode = D3D12_FILL_MODE_SOLID,
			.CullMode = properties.cullMode,
			.FrontCounterClockwise = FALSE,
			.DepthBias = 0,
			.DepthBiasClamp = 0.0f,
			.SlopeScaledDepthBias = 0.0f,
			.DepthClipEnable = FALSE,
			.MultisampleEnable = FALSE,
			.AntialiasedLineEnable = FALSE,
			.ForcedSampleCount = 0,
			.ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF,
		};

		//Blend
		pipelineStateDesc.BlendState.AlphaToCoverageEnable = FALSE;
		pipelineStateDesc.BlendState.IndependentBlendEnable = FALSE;

		for (auto& renderTarget : pipelineStateDesc.BlendState.RenderTarget) {
			renderTarget.BlendEnable = FALSE;
			renderTarget.LogicOpEnable = FALSE;
			renderTarget.SrcBlend = D3D12_BLEND_ONE;
			renderTarget.DestBlend = D3D12_BLEND_ZERO;
			renderTarget.BlendOp = D3D12_BLEND_OP_ADD;
			renderTarget.SrcBlendAlpha = D3D12_BLEND_ONE;
			renderTarget.DestBlendAlpha = D3D12_BLEND_ZERO;
			renderTarget.BlendOpAlpha = D3D12_BLEND_OP_ADD;
			renderTarget.LogicOp = D3D12_LOGIC_OP_NOOP;
			renderTarget.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
		}

		pipelineStateDesc.SampleMask = 0xFFFFFFFF;

		//Depth buffer
		D3D12_DEPTH_STENCILOP_DESC stencilOp{
			.StencilFailOp = D3D12_STENCIL_OP_KEEP,
			.StencilDepthFailOp = D3D12_STENCIL_OP_KEEP,
			.StencilPassOp = D3D12_STENCIL_OP_KEEP,
			.StencilFunc = D3D12_COMPARISON_FUNC_ALWAYS,
		};

		pipelineStateDesc.DepthStencilState = D3D12_DEPTH_STENCIL_DESC{
			.DepthEnable = properties.enableDepthTest ? TRUE : FALSE,
			.DepthWriteMask = properties.enableDepthTest ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO,
			.DepthFunc = D3D12_COMPARISON_FUNC_LESS,
			.StencilEnable = FALSE,
			.StencilReadMask = 0,
			.StencilWriteMask = 0,
			.FrontFace = stencilOp,
			.BackFace = stencilOp,
		};

		//RTVs, from the render target reflection of the pixel shader unless the properties override them
		if (properties.renderTargetFormats.empty() == false) {
			pipelineStateDesc.NumRenderTargets = (UINT)properties.renderTargetFormats.size();

			for (UINT i = 0; i < pipelineStateDesc.NumRenderTargets; i++)
				pipelineStateDesc.RTVFormats[i] = properties.renderTargetFormats[i];
		}
		else {
			D3D12_RT_FORMAT_ARRAY renderTargetFormats = rasterizationProgram->GetRenderTargetFormats();
			pipelineStateDesc.NumRenderTargets = renderTargetFormats.NumRenderTargets;

			for (UINT i = 0; i < renderTargetFormats.NumRenderTargets; i++)
				pipelineStateDesc.RTVFormats[i] = renderTargetFormats.RTFormats[i];
		}

		//DSV
		pipelineStateDesc.DSVFormat = properties.enableDepthTest ? properties.depthFormat : DXGI_FORMAT_UNKNOWN;

		//Sampling
		pipelineStateDesc.SampleDesc = DXGI_SAMPLE_DESC{
			.Count = 1,
			.Quality = 0,
		};

		pipelineStateDesc.NodeMask = 0;
		pipelineStateDesc.Flags = D3D12_PIPELINE_STATE_FLAG_NONE;

		ComPtr<ID3D12PipelineState> pipelineState;

		if (FAILED(m_device->CreateGraphicsPipelineState(&pipelineStateDesc, IID_PPV_ARGS(&pipelineState)))) {
			error = "Failed to create rasterization pipeline state";
			return nullptr;
		}

		return std::make_unique<Rasterization::DX12RasterizationPipelineModule>(m_device, pipelineState, rootSignature, rasterizationProgram, material, properties.topologyType, properties.stripTopology);
	}

	Ptr<Compute::DX12ComputePipelineModule> DX12PipelineFactory::CreateComputeModule(const ShaderProgram* program, Material* material, std::string& error)
	{
		auto computeProgram = dynamic_cast<const Compute::HLSLComputeProgram*>(program);

		if (computeProgram == nullptr) {
			error = "Program is not a compute shader program";
			return nullptr;
		}

		IDxcBlob* computeShader = computeProgram->GetShader();

		if (computeShader == nullptr) {
			error = "Compute program has no compute shader";
			return nullptr;
		}

		ID3D12RootSignature* rootSignature = computeProgram->GetRootSignature().Get();

		if (rootSignature == nullptr) {
			error = "Compute program has no root signature";
			return nullptr;
		}

		D3D12_COMPUTE_PIPELINE_STATE_DESC pipelineStateDesc{
			.pRootSignature = rootSignature,
			.CS = D3D12_SHADER_BYTECODE{ computeShader->GetBufferPointer(), computeShader->GetBufferSize() },
			.NodeMask = 0,
			.Flags = D3D12_PIPELINE_STATE_FLAG_NONE,
		};

		ComPtr<ID3D12PipelineState> pipelineState;

		if (FAILED(m_device->CreateComputePipelineState(&pipelineStateDesc, IID_PPV_ARGS(&pipelineState)))) {
			error = "Failed to create compute pipeline state";
			return nullptr;
		}

		return std::make_unique<Compute::DX12ComputePipelineModule>(m_device, pipelineState, rootSignature, computeProgram, material);
	}

	Ptr<RayTracing::DX12RayTracingPipelineModule> DX12PipelineFactory::CreateRayTracingModule(const RayTracing::RayTracingPipelineProperties& properties, Material* globalMaterial,
		const std::vector<RayTracing::RayTracingEntityDesc>& entities, std::string& error)
	{
		if (globalMaterial == nullptr) {
			error = "Material is null";
			return nullptr;
		}

		auto rayTracingProgram = std::dynamic_pointer_cast<RayTracing::HLSLRayTracingProgram>(globalMaterial->GetProgram());

		if (rayTracingProgram == nullptr) {
			error = "Program is not a ray tracing shader program";
			return nullptr;
		}

		if (rayTracingProgram->GetRayGenExportName().empty()) {
			error = "The global ray tracing program has no ray generation shader";
			return nullptr;
		}

		if (rayTracingProgram->GetRootSignature() == nullptr) {
			error = "Ray tracing program has no root signature";
			return nullptr;
		}

		if (properties.maxRecursionDepth == 0 || properties.maxRecursionDepth > D3D12_RAYTRACING_MAX_DECLARABLE_TRACE_RECURSION_DEPTH) {
			error = "Unsupported trace recursion depth of the ray tracing pipeline";
			return nullptr;
		}

		auto rtPipeline = std::make_unique<RayTracing::DX12RayTracingPipelineModule>(m_device, properties);
		
		if(rtPipeline->Initialize(globalMaterial, entities) == false) {
			error = "Failed to initialize the ray tracing pipeline";
			return nullptr;
		}
		
		return rtPipeline;
	}

	Ptr<GPURasterizationPipeline> DX12PipelineFactory::CreateRasterizationPipeline(Material* material, const GPURasterizationPipelineProperties& properties, std::string& error)
	{
		if (material == nullptr) {
			error = "Material is null";
			return nullptr;
		}

		return CreateRasterizationModule(material->GetProgram().get(), material, ToDX12Properties(properties), error);
	}

	Ptr<GPURasterizationPipeline> DX12PipelineFactory::CreateRasterizationPipeline(const ShaderProgram* program, const GPURasterizationPipelineProperties& properties, std::string& error)
	{
		return CreateRasterizationModule(program, nullptr, ToDX12Properties(properties), error);
	}

	Ptr<GPUMeshPipeline> DX12PipelineFactory::CreateMeshPipeline(Material* material, const GPUMeshPipelineProperties& properties, std::string& error)
	{
		if (material == nullptr) {
			error = "Material is null";
			return nullptr;
		}

		return CreateMeshModule(material->GetProgram().get(), material, ToDX12Properties(properties), error);
	}

	Ptr<GPUMeshPipeline> DX12PipelineFactory::CreateMeshPipeline(const ShaderProgram* program, const GPUMeshPipelineProperties& properties, std::string& error)
	{
		return CreateMeshModule(program, nullptr, ToDX12Properties(properties), error);
	}

	Ptr<GPUComputePipeline> DX12PipelineFactory::CreateComputePipeline(Material* material, std::string& error)
	{
		if (material == nullptr) {
			error = "Material is null";
			return nullptr;
		}

		return CreateComputeModule(material->GetProgram().get(), material, error);
	}

	Ptr<GPUComputePipeline> DX12PipelineFactory::CreateComputePipeline(const ShaderProgram* program, std::string& error)
	{
		return CreateComputeModule(program, nullptr, error);
	}

	Ptr<GPURayTracingPipeline> DX12PipelineFactory::CreateRayTracingPipeline(const GPURayTracingPipelineProperties& properties, Material* globalMaterial,
		const std::vector<ref<GameEntity>>& entities, std::string& error)
	{
		std::vector<RayTracing::RayTracingEntityDesc> entityDescs;

		for (auto& entity : entities) {
			auto rtComponent = entity->GetRayTracingComponent();

			if (rtComponent != nullptr)
				entityDescs.push_back(RayTracing::RayTracingEntityDesc{ rtComponent.get(), entity.get() });
		}

		return CreateRayTracingModule(ToDX12Properties(properties), globalMaterial, entityDescs, error);
	}
}
