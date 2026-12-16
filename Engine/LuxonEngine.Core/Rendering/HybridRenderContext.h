#pragma once
#include "SwapChainRenderContext.h"
#include "RendererSetup/DecalPostProcessSetup.h"

namespace LuxonEngine::Rendering {
	class LUXON_CORE_API HybridRenderContext : public SwapChainRenderContext {
	public:
		HybridRenderContext();
		HybridRenderContext(const HybridRenderContext&) = delete;
		HybridRenderContext& operator=(const HybridRenderContext&) = delete;

		virtual bool PrepareScene(const ref<Scene>& scene) override;

	protected:
		virtual void RegisterSetups() override;
		virtual void RunRendererSetups() override;
		virtual void TeardownSetups() override;
		virtual bool RenderToTarget() override;
		virtual void AdjustTargetDesc(GPUTextureDesc& textureDesc) const override;

	private:
		std::vector<ref<GameEntity>> m_sceneEntities;
		Scene* m_scene = nullptr;
		DecalPostProcessSetup m_decalSetup;
	};
}
