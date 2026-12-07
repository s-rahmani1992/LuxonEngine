#include "pch.h"
#include "DX12SplineRendererSetup.h"
#include "Core/DX12PipelineFactory.h"
#include "Core/DX12GPUResourceManager.h"
#include "Core/DX12RenderPass.h"
#include "Core/DX12ComputePass.h"
#include "Compute/DX12ComputePipelineModule.h"
#include "Rasterization/DX12RasterizationPipelineModule.h"
#include "DX12SplineVertex.h"
#include <Core/GameEntity.h>
#include <Core/Logger.h>
#include <Rendering/Material.h>
#include <Rendering/SplineRenderer.h>
#include <Rendering/ShaderInternalNames.h>
#include <map>

namespace LuxonEngine::Rendering::DX12 {
	void DX12SplineRendererSetup::Setup(std::span<DX12RendererEntity> entities, DX12PassSetupContext& context)
	{
		Teardown();
		m_resourceManager = context.resourceManager;

		struct SplineEntry {
			GameEntity* entity;
			D3D12_CPU_DESCRIPTOR_HANDLE transformHandle;
			ref<SplineRenderer> renderer;
		};

		std::vector<SplineEntry> splineEntries;

		for (auto& rendererEntity : entities) {
			auto splineRenderer = RendererCast<SplineRenderer>(rendererEntity.renderer);

			if (splineRenderer == nullptr || splineRenderer->GetSegments() <= 0)
				continue;

			if (splineRenderer->GetMaterial() == nullptr) {
				Logger::LogWarning("The spline renderer of " + rendererEntity.entity->GetName() + " has no material and is not drawn");
				continue;
			}

			// the setup keeps the renderer for the updates, so it takes a shared reference from the entity
			splineEntries.push_back(SplineEntry{
				.entity = rendererEntity.entity,
				.transformHandle = rendererEntity.gpuData->transformBuffer->GetReadHandle(),
				.renderer = std::static_pointer_cast<SplineRenderer>(rendererEntity.entity->GetRenderer()),
				});
		}

		if (splineEntries.empty())
			return;

		auto computeProgram = context.getInternalProgram ? context.getInternalProgram("Bezier_Curve_Compute_Program") : nullptr;

		if (computeProgram == nullptr) {
			Logger::LogError("The spline compute program is not registered, the splines are not drawn");
			return;
		}

		std::string error;
		GPUPipelineFactory* pipelineFactory = context.pipelineFactory;
		auto abstractCompute = pipelineFactory->CreateComputePipeline(computeProgram.get(), error);
		m_computeModule.reset(static_cast<Compute::DX12ComputePipelineModule*>(abstractCompute.release()));

		if (m_computeModule == nullptr) {
			Logger::LogError("Failed to create the spline compute pipeline: " + error);
			return;
		}

		if (m_computeModule->Initialize((UInt32)splineEntries.size()) == false) {
			m_computeModule = nullptr;
			return;
		}

		// the thread group size of the compute shader
		constexpr UInt32 threadsPerGroup = 32;
		std::map<ref<Material>, std::vector<size_t>> materialMap; // material of the spline renderer -> indices in m_splines
		std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> transformHandles; // by index in m_splines

		for (auto& entry : splineEntries) {
			UInt32 vertexCount = (UInt32)entry.renderer->GetSegments() + 1;

			SplineGPUData spline;
			spline.renderer = entry.renderer;
			spline.entity = entry.entity;

			GPUResourceFactory* resourceFactory = context.resourceManager;
			Ptr<GPUBuffer> vertexBuffer = resourceFactory->CreateStructuredBuffer<SplineVertex>(GPUBufferDesc{
				.usage = GPUBufferUsage::UnorderedAccess | GPUBufferUsage::VertexBuffer,
				}, vertexCount);

			if (vertexBuffer == nullptr) {
				Logger::LogError("Failed to create the vertex buffer of " + entry.entity->GetName());
				continue;
			}

			spline.vertexBuffer.reset(static_cast<DX12Buffer*>(vertexBuffer.release()));

			m_computeModule->SetEntityDescriptor(spline.entity, INTERNAL_VERTEX_BUFFER_NAME, spline.vertexBuffer->GetWriteHandle());
			m_computeModule->SetEntityThreadGroupCount(spline.entity, (vertexCount + threadsPerGroup - 1) / threadsPerGroup);

			// the vertices are generated every frame: written as a UAV, then read as a vertex buffer by the main render pass
			context.computePass->Use(spline.vertexBuffer.get(), GPUResourceUsage::UnorderedAccess, GPUShaderStage::Compute);
			context.mainRenderPass->Use(spline.vertexBuffer.get(), GPUResourceUsage::VertexBuffer);

			// the curve parameters are copied to the compute module on the first update
			spline.renderer->SetDirty();

			materialMap[spline.renderer->GetMaterial()].push_back(m_splines.size());
			transformHandles.push_back(entry.transformHandle);
			m_splines.push_back(std::move(spline));
		}

		if (m_splines.empty()) {
			m_computeModule = nullptr;
			return;
		}

		context.computePass->AddPipeline(m_computeModule.get());

		// the geometry shader turns every line of the strip into a quad, so the quads do not have a fixed winding
		GPURasterizationPipelineProperties properties;
		properties.topology = GPUPrimitiveTopology::Line;
		properties.stripTopology = true;
		properties.cullMode = GPUCullMode::None;

		for (auto& [material, splineIndices] : materialMap) {
			auto abstractPipeline = pipelineFactory->CreateRasterizationPipeline(material.get(), properties, error);

			if (abstractPipeline == nullptr) {
				Logger::LogError("Failed to create the spline rasterization pipeline: " + error);
				continue;
			}

			auto* pipeline = static_cast<Rasterization::DX12RasterizationPipelineModule*>(abstractPipeline.get());

			if (pipeline->Initialize((UInt32)splineIndices.size()) == false)
				continue;

			pipeline->SetDescriptor(INTERNAL_CAMERA_DATA_NAME, context.cameraDescriptor);
			pipeline->SetDescriptor(INTERNAL_LIGHT_DATA_NAME, context.lightDescriptor);

			for (auto splineIndex : splineIndices) {
				auto& spline = m_splines[splineIndex];
				float width = spline.renderer->GetWidth();

				pipeline->SetEntityDescriptor(spline.entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, transformHandles[splineIndex]);
				pipeline->SetEntityGeometry(spline.entity, spline.vertexBuffer->GetVertexBufferView(), (UInt32)spline.renderer->GetSegments() + 1);
				pipeline->SetEntityConstant(spline.entity, INTERNAL_SPLINE_WIDTH_NAME, width);
				spline.rasterModule = pipeline;
			}

			context.mainRenderPass->AddPipeline(pipeline);
			m_pipelines.push_back(std::move(abstractPipeline));
		}
	}

	void DX12SplineRendererSetup::Update()
	{
		for (auto& spline : m_splines) {
			if (spline.renderer->IsDirty() == false)
				continue;

			auto& curve = spline.renderer->GetCurve();

			float tileFactor = spline.renderer->GetTileFactor();
			float length = curve.InterpolateLength(1.0f);

			m_computeModule->SetEntityConstant(spline.entity, "_startPoint", curve.m_point1);
			m_computeModule->SetEntityConstant(spline.entity, "_midPoint", curve.m_point2);
			m_computeModule->SetEntityConstant(spline.entity, "_endPoint", curve.m_point3);
			m_computeModule->SetEntityConstant(spline.entity, "_tileFactor", tileFactor);
			m_computeModule->SetEntityConstant(spline.entity, "_length", length);

			if (spline.rasterModule != nullptr) {
				float width = spline.renderer->GetWidth();
				spline.rasterModule->SetEntityConstant(spline.entity, INTERNAL_SPLINE_WIDTH_NAME, width);
			}
		}
	}

	void DX12SplineRendererSetup::Teardown()
	{
		if (m_resourceManager != nullptr) {
			for (auto& spline : m_splines)
				m_resourceManager->Destroy(spline.vertexBuffer);
		}

		m_splines.clear();
		m_pipelines.clear();
		m_computeModule = nullptr;
	}
}
