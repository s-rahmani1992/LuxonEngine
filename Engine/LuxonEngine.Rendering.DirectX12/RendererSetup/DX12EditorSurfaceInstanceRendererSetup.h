#pragma once
#include "Core/DX12RendererSetup.h"

namespace LuxonEngine::Rendering::DX12 {
	class DX12EditorSurfaceInstanceRendererSetup : public IDX12RendererSetup
	{
	public:
		virtual void Setup(std::span<DX12RendererEntity> entities, DX12PassSetupContext& context) override;
	};
}
