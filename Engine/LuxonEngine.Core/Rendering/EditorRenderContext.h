#pragma once
#include "SwapChainRenderContext.h"
#include "RendererSetup/EditorOverrideRendererSetup.h"

namespace LuxonEngine::Rendering {
	class Material;

	class LUXON_CORE_API EditorRenderContext : public SwapChainRenderContext {
	public:
		explicit EditorRenderContext(SwapChainRenderContextDesc&& desc);
		EditorRenderContext(const EditorRenderContext&) = delete;
		EditorRenderContext& operator=(const EditorRenderContext&) = delete;
		~EditorRenderContext();

		virtual bool PrepareScene(const ref<Scene>& scene) override;

	protected:
		virtual void RegisterSetups() override;
		virtual void RunRendererSetups() override;
		virtual void TeardownSetups() override;
		virtual bool SyncEntities() override;

	private:
		Ptr<EditorOverrideRendererSetup> m_overrideSetup;
		ref<Material> m_overrideMaterial;
		ref<Scene> m_scene;
	};
}
