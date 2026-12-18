#include "HybridRenderContext.h"
#include "GBufferRTReflectionRenderer.h"
#include "MeshRenderer.h"
#include "SplineRenderer.h"
#include "SpikeMeshRenderer.h"
#include "SurfaceInstanceRenderer.h"
#include "RendererSetup/GBufferRendererSetup.h"
#include "RendererSetup/MeshRendererSetup.h"
#include "RendererSetup/SplineRendererSetup.h"
#include "RendererSetup/SpikeMeshRendererSetup.h"
#include "RendererSetup/SurfaceInstanceRendererSetup.h"
#include <Core/GameEntity.h>
#include <Core/Scene.h>

namespace LuxonEngine::Rendering {
	HybridRenderContext::HybridRenderContext()
	{
		m_backgroundColor[0] = 0.1f;
		m_backgroundColor[1] = 0.1f;
		m_backgroundColor[2] = 0.1f;
	}

	bool HybridRenderContext::PrepareScene(const ref<Scene>& scene)
	{
		if (InitializeCameraBuffer(scene->mainCamera) == false)
			return false;

		if (InitializeLightBuffer(scene->lightData) == false)
			return false;

		auto colorArray = scene->hybridBackgroundColor.GetColorArray();
		m_backgroundColor[0] = colorArray[0];
		m_backgroundColor[1] = colorArray[1];
		m_backgroundColor[2] = colorArray[2];
		m_backgroundColor[3] = colorArray[3];

		m_sceneEntities = scene->entities;

		m_scene = scene.get();

		m_entityGPUData.clear();

		UploadTexturesAndMeshes(m_sceneEntities);

		if (CreateEntityGPUData(m_sceneEntities) == false)
			return false;

		return InitializePasses();
	}

	void HybridRenderContext::RegisterSetups()
	{
		m_setupRegistry.Register<GBufferRTReflectionRenderer, GBufferRendererSetup>();
		m_setupRegistry.Register<MeshRenderer, MeshRendererSetup>();
		m_setupRegistry.Register<SplineRenderer, SplineRendererSetup>();
		m_setupRegistry.Register<SpikeMeshRenderer, SpikeMeshRendererSetup>();
		m_setupRegistry.Register<SurfaceInstanceRenderer, SurfaceInstanceRendererSetup>();
	}

	void HybridRenderContext::RunRendererSetups()
	{
		FillSetupContext();

		std::vector<GPURendererEntity> rendererEntities;
		m_allEntities.clear();

		for (auto& entityData : m_entityGPUData) {
			GPURendererEntity rendererEntity = MakeRendererEntity(entityData);

			m_allEntities.push_back(rendererEntity);

			if (rendererEntity.renderer != nullptr)
				rendererEntities.push_back(rendererEntity);
		}

		m_setupContext.sceneEntities = &m_sceneEntities;
		m_setupContext.allEntities = std::span<const GPURendererEntity>(m_allEntities);

		m_setupRegistry.Setup(rendererEntities, m_setupContext);

		std::vector<PostProcess*> postProcesses;

		for (auto& postProcess : m_scene->postProcesses)
			postProcesses.push_back(postProcess.get());

		m_postProcessSetup.Setup(postProcesses, m_setupContext);
	}

	bool HybridRenderContext::RenderToTarget()
	{
		if (m_scene != nullptr)
			m_postProcessSetup.Update(m_scene->postProcesses);

		return SwapChainRenderContext::RenderToTarget();
	}

	void HybridRenderContext::TeardownSetups()
	{
		m_postProcessSetup.Teardown();
		SwapChainRenderContext::TeardownSetups();
	}

	void HybridRenderContext::AdjustTargetDesc(GPUTextureDesc& textureDesc) const
	{
		textureDesc.usage = textureDesc.usage | GPUTextureUsage::UnorderedAccess;
	}
}
