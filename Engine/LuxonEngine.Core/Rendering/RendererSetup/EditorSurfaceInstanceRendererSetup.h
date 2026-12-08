#pragma once
#include "../../export.h"
#include "../GPURendererSetup.h"
#include "../GPUMeshPipeline.h"

namespace LuxonEngine::Rendering {
	class LUXON_CORE_API EditorSurfaceInstanceRendererSetup : public GPURendererSetup
	{
	public:
		EditorSurfaceInstanceRendererSetup() = default;
		EditorSurfaceInstanceRendererSetup(const EditorSurfaceInstanceRendererSetup&) = delete;
		EditorSurfaceInstanceRendererSetup& operator=(const EditorSurfaceInstanceRendererSetup&) = delete;

		virtual void Setup(std::span<GPURendererEntity> entities, GPURendererSetupContext& context) override;
		virtual void Teardown() override;

	private:
		std::vector<Ptr<GPUMeshPipeline>> m_pipelines;
	};
}
