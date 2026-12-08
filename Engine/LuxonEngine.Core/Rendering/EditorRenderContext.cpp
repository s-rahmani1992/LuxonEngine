#include "EditorRenderContext.h"
#include "Material.h"
#include "MeshRenderer.h"
#include "SplineRenderer.h"
#include "SpikeMeshRenderer.h"
#include "SurfaceInstanceRenderer.h"
#include "RendererSetup/MeshRendererSetup.h"
#include "RendererSetup/SplineRendererSetup.h"
#include "RendererSetup/SpikeMeshRendererSetup.h"
#include "RendererSetup/EditorSurfaceInstanceRendererSetup.h"
#include <Core/GameEntity.h>
#include <Core/Light/Lights.h>
#include <Core/Scene.h>
#include <algorithm>
#include <set>

namespace LuxonEngine::Rendering {
	EditorRenderContext::EditorRenderContext(SwapChainRenderContextDesc&& desc)
		:SwapChainRenderContext(std::move(desc))
	{
		m_backgroundColor[0] = 0.2f;
		m_backgroundColor[1] = 0.4f;
		m_backgroundColor[2] = 0.6f;
	}

	EditorRenderContext::~EditorRenderContext()
	{
		Flush();
		ReleasePasses();
	}

	bool EditorRenderContext::PrepareScene(const ref<Scene>& scene)
	{
		m_scene = scene;
		m_overrideMaterial = scene->rtGlobalMaterial;

		if (InitializeCameraBuffer(scene->mainCamera) == false)
			return false;

		SceneLightData editorLightData;
		editorLightData.directionalLights.push_back(DirectionalLight{
			.color = Color(1.0f, 1.0f, 1.0f, 1.0f),
			.direction = Vector3(2.0f, -6.0f, 2.0f),
			.intensity = 0.5f,
			});

		if (InitializeLightBuffer(editorLightData) == false)
			return false;

		m_entityGPUData.clear();

		return SyncEntities();
	}

	void EditorRenderContext::RegisterSetups()
	{
		m_setupRegistry.Register<MeshRenderer, MeshRendererSetup>();
		m_setupRegistry.Register<SplineRenderer, SplineRendererSetup>();
		m_setupRegistry.Register<SpikeMeshRenderer, SpikeMeshRendererSetup>();
		m_setupRegistry.Register<SurfaceInstanceRenderer, EditorSurfaceInstanceRendererSetup>();
		m_overrideSetup = std::make_unique<EditorOverrideRendererSetup>();
	}

	void EditorRenderContext::RunRendererSetups()
	{
		FillSetupContext();

		std::vector<GPURendererEntity> rendererEntities;
		std::vector<GPURendererEntity> overrideEntities;
		m_allEntities.clear();

		for (auto& entityData : m_entityGPUData) {
			GPURendererEntity rendererEntity = MakeRendererEntity(entityData);

			m_allEntities.push_back(rendererEntity);

			auto* meshRenderer = RendererCast<MeshRenderer>(rendererEntity.renderer);
			bool isSpline = RendererCast<SplineRenderer>(rendererEntity.renderer) != nullptr;
			bool meshWithoutMaterial = meshRenderer != nullptr && meshRenderer->GetMaterial() == nullptr;
			bool meshWithMaterial = meshRenderer != nullptr && meshWithoutMaterial == false;

			if (rendererEntity.renderer != nullptr && meshWithoutMaterial == false)
				rendererEntities.push_back(rendererEntity);

			if (isSpline == false && meshWithMaterial == false)
				overrideEntities.push_back(rendererEntity);
		}

		m_setupContext.sceneEntities = &m_scene->entities;
		m_setupContext.allEntities = std::span<const GPURendererEntity>(m_allEntities);

		m_setupRegistry.Setup(rendererEntities, m_setupContext);

		m_overrideSetup->SetOverrideMaterial(m_overrideMaterial.get());
		m_overrideSetup->Setup(overrideEntities, m_setupContext);
	}

	void EditorRenderContext::TeardownSetups()
	{
		SwapChainRenderContext::TeardownSetups();

		if (m_overrideSetup != nullptr)
			m_overrideSetup->Teardown();
	}

	bool EditorRenderContext::SyncEntities()
	{
		if (m_scene == nullptr)
			return true;

		const auto& sceneEntities = m_scene->entities;
		std::set<ref<GameEntity>> currentSet(sceneEntities.begin(), sceneEntities.end());
		std::set<ref<GameEntity>> existingSet;

		for (auto& entityData : m_entityGPUData)
			existingSet.insert(entityData.gameEntity);

		std::vector<ref<GameEntity>> added;

		for (auto& entity : sceneEntities)
			if (existingSet.find(entity) == existingSet.end())
				added.push_back(entity);

		ReleasePasses();

		for (auto& entityData : m_entityGPUData)
			if (currentSet.find(entityData.gameEntity) == currentSet.end())
				m_resourceFactory->DestroyBuffer(entityData.transformBuffer);

		m_entityGPUData.erase(
			std::remove_if(m_entityGPUData.begin(), m_entityGPUData.end(),
				[&currentSet](const GPUEntityData& entityData) { return currentSet.find(entityData.gameEntity) == currentSet.end(); }),
			m_entityGPUData.end());

		UploadTexturesAndMeshes(sceneEntities);

		if (CreateEntityGPUData(added) == false)
			return false;

		return InitializePasses();
	}
}
