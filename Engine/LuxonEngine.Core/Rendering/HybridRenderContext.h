#pragma once
#include "SwapChainRenderContext.h"

namespace LuxonEngine::Rendering {
	class LUXON_CORE_API HybridRenderContext : public SwapChainRenderContext {
	public:
		explicit HybridRenderContext(SwapChainRenderContextDesc&& desc);
		HybridRenderContext(const HybridRenderContext&) = delete;
		HybridRenderContext& operator=(const HybridRenderContext&) = delete;

		virtual bool PrepareScene(const ref<Scene>& scene) override;

	protected:
		virtual void RegisterSetups() override;
		virtual void RunRendererSetups() override;

	private:
		std::vector<ref<GameEntity>> m_sceneEntities;
	};
}
