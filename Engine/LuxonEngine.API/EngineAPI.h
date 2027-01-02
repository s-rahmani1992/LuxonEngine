#pragma once
#include <Rendering/GPUDeviceManager.h>
#include <Rendering/GPUSwapChain.h>
#include <Rendering/HybridRenderContext.h>
#include <Rendering/EditorRenderContext.h>
#include <Rendering/RayTracingRenderContext.h>
#include <Rendering/ShaderProgram.h>
#include <Rendering/ShaderCompiler.h>
#include <Rendering/Material.h>
#include <Rendering/GPUAssetManager.h>
#include <Rendering/MeshRenderer.h>
#include <Rendering/SplineRenderer.h>
#include <Rendering/GBufferRTReflectionRenderer.h>
#include <Rendering/SpikeMeshRenderer.h>
#include <Rendering/SurfaceInstanceRenderer.h>
#include <Rendering/RayTracingComponent.h>
#include <Core/Logger.h>
#include <BasicTypes.h>
#include <Platform/GraphicWindow.h>
#include <Core/Transform.h>
#include <Core/Camera/PerspectiveCamera.h>
#include <Core/Light/Lights.h>
#include <Core/Scene.h>
#include <Core/ShapeBuilder.h>
#include <Core/Mesh.h>
#include <Core/ThreadPool.h>

#define LUXON_ENGINE_API extern "C" __declspec(dllexport)

namespace Render = LuxonEngine::Rendering;

enum Graphic_API {
	DIRECTX_12,
	VULKAN,
};

LUXON_ENGINE_API Render::GPUDeviceManager* CreateGPUApplication(Graphic_API graphicApi);