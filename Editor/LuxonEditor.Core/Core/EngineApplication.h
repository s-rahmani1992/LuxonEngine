#pragma once
#include <string>
#include <BasicTypes.h>

#ifdef LUXON_EXPORTS
#define LUXON_EDITOR_CORE_API __declspec(dllexport)
#else
#define LUXON_EDITOR_CORE_API __declspec(dllimport)
#endif

enum Graphic_API;

namespace LuxonEngine {
	class ThreadPool;
}

namespace LuxonEngine::Rendering {
	class GPUDeviceManager;
}

namespace LuxonEditor {
	class AssetRegistry;
	class AssetDirectoryWatcher;
	class EngineShaderRegistry;
	class SelectionManager;
	class EngineSceneManager;

	struct LUXON_EDITOR_CORE_API ApplicationConfig {
		std::string projectPath;
		Graphic_API graphicAPI;
	};

	class LUXON_EDITOR_CORE_API EngineApplication {
	public:
		static EngineApplication* CreateApplication(const ApplicationConfig& config, std::string& error);
		static std::string& GetProjectPath() { return m_appInstance.m_projectPath; }
		static AssetRegistry* GetAssetManager() { return m_appInstance.m_assetManager; }
		static SelectionManager* GetSelectionManager();
		static LuxonEngine::Rendering::GPUDeviceManager* GetGPUApplication();
		static EngineShaderRegistry* GetShaderRegistery() { return m_appInstance.m_shaderRegistery; }
		static EngineSceneManager* GetSceneManager() { return m_appInstance.m_sceneManager; }
		static LuxonEngine::ThreadPool* GetThreadPool() { return m_appInstance.m_threadPool.get(); }
		static void ShutDownApplication() { m_appInstance.ShutDown(); }
	private:
		static EngineApplication m_appInstance;

	public:
		EngineApplication();
		EngineApplication(const EngineApplication&) = delete;
		EngineApplication& operator=(const EngineApplication&) = delete;
		EngineApplication(EngineApplication&& src);
		EngineApplication& operator=(EngineApplication&& src);
		EngineApplication(const ApplicationConfig& config);
		~EngineApplication();
		bool Initialize(std::string& error);
		void CompileShaders();
		void LoadAssets();
		// initialScenePath: optional path to restore; empty means use the default.
		void LoadScene(const std::string& initialScenePath = {});
		void ShutDown();
	private:
		Graphic_API m_graphicAPI;
		std::string m_projectPath;
		EngineShaderRegistry* m_shaderRegistery = nullptr;
		AssetRegistry* m_assetManager = nullptr;
		AssetDirectoryWatcher* m_assetWatcher = nullptr;
		SelectionManager* m_selectionManager = nullptr;
		EngineSceneManager* m_sceneManager = nullptr;
		LuxonEngine::Rendering::GPUDeviceManager* m_gpuApplication = nullptr;
		Ptr<LuxonEngine::ThreadPool> m_threadPool;
	};
}