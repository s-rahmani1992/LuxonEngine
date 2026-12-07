#pragma once
#include "GPUPipelineTypes.h"
#include "GPURasterizationPipeline.h"
#include "GPUMeshPipeline.h"
#include "GPUComputePipeline.h"
#include "GPURayTracingPipeline.h"
#include <string>
#include <vector>

namespace LuxonEngine::Rendering {
	class Material;
	class ShaderProgram;

	class GPUPipelineFactory
	{
	public:
		virtual ~GPUPipelineFactory() = default;

		virtual Ptr<GPURasterizationPipeline> CreateRasterizationPipeline(Material* material, const GPURasterizationPipelineProperties& properties, std::string& error) = 0;
		virtual Ptr<GPURasterizationPipeline> CreateRasterizationPipeline(const ShaderProgram* program, const GPURasterizationPipelineProperties& properties, std::string& error) = 0;

		virtual Ptr<GPUMeshPipeline> CreateMeshPipeline(Material* material, const GPUMeshPipelineProperties& properties, std::string& error) = 0;
		virtual Ptr<GPUMeshPipeline> CreateMeshPipeline(const ShaderProgram* program, const GPUMeshPipelineProperties& properties, std::string& error) = 0;

		virtual Ptr<GPUComputePipeline> CreateComputePipeline(Material* material, std::string& error) = 0;
		virtual Ptr<GPUComputePipeline> CreateComputePipeline(const ShaderProgram* program, std::string& error) = 0;

		virtual Ptr<GPURayTracingPipeline> CreateRayTracingPipeline(const GPURayTracingPipelineProperties& properties, Material* globalMaterial,
			const std::vector<ref<GameEntity>>& entities, std::string& error) = 0;
	};
}
