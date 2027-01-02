#include "EngineApplication.h"
#include "AssetRegistry.h"
#include "AssetDirectoryWatcher.h"
#include <Core/SerializationStream.h>
#include <Core/ThreadPool.h>
#include <EngineAPI.h>
#include <StringUtilities.h>
#include "EngineShaderRegistry.h"
#include "SelectionManager.h"
#include "EngineSceneManager.h"
#include <Rendering/ShaderCompiler.h>

LuxonEditor::EngineApplication LuxonEditor::EngineApplication::m_appInstance;

LuxonEditor::EngineApplication* LuxonEditor::EngineApplication::CreateApplication(const ApplicationConfig& config, std::string& error)
{
	m_appInstance = EngineApplication(config);

	if (m_appInstance.Initialize(error) == false)
		return nullptr;

	return &m_appInstance;
}

LuxonEditor::SelectionManager* LuxonEditor::EngineApplication::GetSelectionManager()
{
	return m_appInstance.m_selectionManager;
}

LuxonEngine::Rendering::GPUDeviceManager* LuxonEditor::EngineApplication::GetGPUApplication()
{
	return m_appInstance.m_gpuApplication;
}

LuxonEditor::EngineApplication::EngineApplication() = default;

LuxonEditor::EngineApplication::~EngineApplication() = default;

LuxonEditor::EngineApplication::EngineApplication(const ApplicationConfig& config)
	:m_projectPath(config.projectPath),
	m_assetWatcher(new AssetDirectoryWatcher(config.projectPath + "/Assets")),
	m_graphicAPI(config.graphicAPI)
{

}

LuxonEditor::EngineApplication::EngineApplication(EngineApplication&& src)
	:m_projectPath(src.m_projectPath), m_assetManager(src.m_assetManager),
	m_assetWatcher(src.m_assetWatcher), m_gpuApplication(src.m_gpuApplication),
	m_shaderRegistery(src.m_shaderRegistery), m_graphicAPI(src.m_graphicAPI),
	m_threadPool(std::move(src.m_threadPool))
{
	src.m_assetManager = nullptr;
	src.m_assetWatcher = nullptr;
	src.m_gpuApplication = nullptr;
	src.m_shaderRegistery = nullptr;
}

LuxonEditor::EngineApplication& LuxonEditor::EngineApplication::operator=(EngineApplication&& src)
{
	m_projectPath = std::string(std::move(src.m_projectPath));
	m_graphicAPI = src.m_graphicAPI;
	m_assetManager = src.m_assetManager;
	m_assetWatcher = src.m_assetWatcher;
	m_gpuApplication = src.m_gpuApplication;
	m_shaderRegistery = src.m_shaderRegistery;
	m_threadPool = std::move(src.m_threadPool);
	src.m_assetManager = nullptr;
	src.m_assetWatcher = nullptr;
	src.m_gpuApplication = nullptr;
	src.m_shaderRegistery = nullptr;
	return *this;
}

bool LuxonEditor::EngineApplication::Initialize(std::string& error)
{
	const UInt32 halfConcurrency = std::thread::hardware_concurrency() / 2;
	m_threadPool = std::make_unique<LuxonEngine::ThreadPool>(halfConcurrency != 0 ? halfConcurrency : 2);
	m_assetWatcher->Start();
	m_selectionManager = new SelectionManager();
	m_gpuApplication = CreateGPUApplication(m_graphicAPI);
	auto compiler = m_gpuApplication->GetShaderCompiler();
	m_shaderRegistery = new EngineShaderRegistry(compiler.get(), m_assetWatcher);
	m_gpuApplication->SetShaderRegistery(m_shaderRegistery);
	m_assetManager = new AssetRegistry(m_projectPath, m_assetWatcher);
	m_sceneManager = new EngineSceneManager();
	return true;
}

void LuxonEditor::EngineApplication::CompileShaders()
{
	m_shaderRegistery->CompileAllShaders();
}

void LuxonEditor::EngineApplication::LoadAssets()
{
	m_assetManager->ImportAllAssets();
}

void LuxonEditor::EngineApplication::LoadScene(const std::string& initialScenePath)
{
	m_sceneManager->Initialize(initialScenePath);
}

void LuxonEditor::EngineApplication::ShutDown()
{
	if (m_assetWatcher != nullptr)
		delete m_assetWatcher;
	m_threadPool.reset();
	if (m_assetManager != nullptr)
		delete m_assetManager;
	if (m_shaderRegistery != nullptr)
		delete m_shaderRegistery;
	if (m_gpuApplication != nullptr)
		delete m_gpuApplication;
}