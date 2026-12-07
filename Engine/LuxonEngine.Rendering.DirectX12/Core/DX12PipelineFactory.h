#pragma once
#include "pch.h"
#include "BasicTypes.h"
#include "Rendering/GPUPipelineFactory.h"
#include <string>
#include <vector>

namespace LuxonEngine {
	class GameEntity;
}

namespace LuxonEngine::Rendering {
	class Material;
	class ShaderProgram;
	class RayTracingComponent;
}

namespace LuxonEngine::Rendering::DX12 {
	namespace MeshShading {
		class DX12MeshPipelineModule;
		class HLSLMeshProgram;

		struct MeshPipelineProperties {
			bool enableDepthTest = true;
			std::vector<DXGI_FORMAT> renderTargetFormats; // overrides the formats of the pixel shader reflection when it is not empty. at most 8 render targets
			DXGI_FORMAT depthFormat = DXGI_FORMAT_D32_FLOAT;
		};
	}

	namespace Rasterization {
		class DX12RasterizationPipelineModule;
		class HLSLRasterizationProgram;
		
		struct RasterizationPipelineProperties {
			bool enableDepthTest = true;
			bool indexBufferEnabled = true;
			D3D12_PRIMITIVE_TOPOLOGY_TYPE topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; // point, line or triangle. patches are not supported
			bool stripTopology = false; // draws line or triangle strips instead of lists. points have no strip
			D3D12_CULL_MODE cullMode = D3D12_CULL_MODE_FRONT;
			std::vector<DXGI_FORMAT> renderTargetFormats; // overrides the formats of the pixel shader reflection when it is not empty. at most 8 render targets
			DXGI_FORMAT depthFormat = DXGI_FORMAT_D32_FLOAT;
		};
	}

	namespace Compute {
		class DX12ComputePipelineModule;
		class HLSLComputeProgram;
	}

	namespace RayTracing {
		class DX12RayTracingPipelineModule;

		struct RayTracingEntityDesc {
			RayTracingComponent* component;
			GameEntity* entity;
		};

		struct RayTracingPipelineProperties {
			UInt32 maxPayloadSize = 6 * sizeof(Float); // size of the payload of the shaders in bytes. the default, used when the sizes cannot be read from the shader libraries
			UInt32 maxAttributeSize = 2 * sizeof(Float); // size of the hit attributes in bytes. the default, used when the sizes cannot be read from the shader libraries. 8 for the built in triangle attributes
			UInt32 maxRecursionDepth = 7;
		};
	}

	class DX12PipelineFactory : public GPUPipelineFactory {
	public:
		DX12PipelineFactory(ID3D12Device10* device);

		Ptr<GPURasterizationPipeline> CreateRasterizationPipeline(Material* material, const GPURasterizationPipelineProperties& properties, std::string& error) override;
		Ptr<GPURasterizationPipeline> CreateRasterizationPipeline(const ShaderProgram* program, const GPURasterizationPipelineProperties& properties, std::string& error) override;

		Ptr<GPUMeshPipeline> CreateMeshPipeline(Material* material, const GPUMeshPipelineProperties& properties, std::string& error) override;
		Ptr<GPUMeshPipeline> CreateMeshPipeline(const ShaderProgram* program, const GPUMeshPipelineProperties& properties, std::string& error) override;

		Ptr<GPUComputePipeline> CreateComputePipeline(Material* material, std::string& error) override;
		Ptr<GPUComputePipeline> CreateComputePipeline(const ShaderProgram* program, std::string& error) override;

		Ptr<GPURayTracingPipeline> CreateRayTracingPipeline(const GPURayTracingPipelineProperties& properties, Material* globalMaterial,
			const std::vector<ref<GameEntity>>& entities, std::string& error) override;

	private:
		Ptr<Compute::DX12ComputePipelineModule> CreateComputeModule(const ShaderProgram* program, Material* material, std::string& error);

		Ptr<MeshShading::DX12MeshPipelineModule> CreateMeshModule(const ShaderProgram* program, Material* material, const MeshShading::MeshPipelineProperties& properties, std::string& error);

		Ptr<Rasterization::DX12RasterizationPipelineModule> CreateRasterizationModule(const ShaderProgram* program, Material* material, const Rasterization::RasterizationPipelineProperties& properties, std::string& error);

		Ptr<RayTracing::DX12RayTracingPipelineModule> CreateRayTracingModule(const RayTracing::RayTracingPipelineProperties& properties, Material* globalMaterial,
			const std::vector<RayTracing::RayTracingEntityDesc>& entities, std::string& error);

		template <D3D12_PIPELINE_STATE_SUBOBJECT_TYPE Type, typename T>
		struct alignas(void*) PsoSubobject
		{
			D3D12_PIPELINE_STATE_SUBOBJECT_TYPE type = Type;
			T value{};
		};

		struct MeshPsoStream
		{
			PsoSubobject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_ROOT_SIGNATURE, ID3D12RootSignature*>     RootSignature;
			PsoSubobject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_AS, D3D12_SHADER_BYTECODE>    AS;
			PsoSubobject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_MS, D3D12_SHADER_BYTECODE>    MS;
			PsoSubobject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PS, D3D12_SHADER_BYTECODE>    PS;
			PsoSubobject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_BLEND, D3D12_BLEND_DESC>         Blend;
			PsoSubobject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_MASK, UINT>                     SampleMask;
			PsoSubobject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RASTERIZER, D3D12_RASTERIZER_DESC>    Rasterizer;
			PsoSubobject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL, D3D12_DEPTH_STENCIL_DESC> DepthStencil;
			PsoSubobject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RENDER_TARGET_FORMATS, D3D12_RT_FORMAT_ARRAY>    RTFormats;
			PsoSubobject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL_FORMAT, DXGI_FORMAT>              DSFormat;
			PsoSubobject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_DESC, DXGI_SAMPLE_DESC>         SampleDesc;
		};

	private:
		ID3D12Device10* m_device;
	};
}
