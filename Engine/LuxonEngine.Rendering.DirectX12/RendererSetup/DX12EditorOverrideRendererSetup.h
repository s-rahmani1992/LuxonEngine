#pragma once
#include "Core/DX12RendererSetup.h"
#include "Rendering/GPURasterizationPipeline.h"

namespace LuxonEngine::Rendering {
	class Material;
}

namespace LuxonEngine::Rendering::DX12 {
	class DX12EditorOverrideRendererSetup : public IDX12RendererSetup
	{
	public:
		void SetOverrideMaterial(Material* material) { m_overrideMaterial = material; }

		virtual void Setup(std::span<DX12RendererEntity> entities, DX12PassSetupContext& context) override;
		virtual void Teardown() override;

	private:
		Material* m_overrideMaterial = nullptr;
		Ptr<GPURasterizationPipeline> m_pipeline;
	};
}
