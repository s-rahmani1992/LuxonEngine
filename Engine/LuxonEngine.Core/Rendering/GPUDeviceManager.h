#pragma once
#include "../BasicTypes.h"
#include"../Platform/GraphicWindow.h"
#include "GPUSwapChain.h"
#include "GPUPipelineTypes.h"

namespace LuxonEngine::Rendering {
	using namespace Platform;

	enum class GPUTransformBufferKind
	{
		Constant,
		Structured,
	};

	/// <summary>
	/// the API-specific rendering conventions the graphic contexts adapt to
	/// </summary>
	struct GPUApiTraits {
		bool flipProjectionY = false;
		GPUCullMode solidCullMode = GPUCullMode::None;
		GPUTransformBufferKind transformBufferKind = GPUTransformBufferKind::Constant;
		GPUFormat rayTracingOutputFormat = GPUFormat::R8G8B8A8_UNORM;
		GPUTextureUsage rayTracingOutputUsage = GPUTextureUsage::UnorderedAccess;
	};

	class GPUAssetManager;
	class GPUResourceFactory;
	class GPUPipelineFactory;
	class GPUPassFactory;
	class ShaderCompiler;
	class ShaderRegistery;

	/// <summary>
	/// an abstract class representing GPU Adapter device
	/// </summary>
	class GPUDeviceManager {
	public:
		/// <summary>
		/// Initializes the device manager and returns true if successful
		/// </summary>
		/// <returns></returns>
		virtual bool Initialize() = 0;

		/// <summary>
		/// Returns the asset manager for uploading and managing GPU assets. the device manager owns it
		/// </summary>
		/// <returns></returns>
		virtual GPUAssetManager* GetAssetManager() = 0;

		/// <summary>
		/// Returns the rendering conventions of the graphic API
		/// </summary>
		/// <returns></returns>
		virtual GPUApiTraits GetApiTraits() const = 0;

		/// <summary>
		/// Creates Shader Compiler for managing shaders and shader programs
		/// </summary>
		/// <returns></returns>
		virtual ref<ShaderCompiler> GetShaderCompiler() = 0;

		/// <summary>
		/// Returns the factory for creating GPU buffers and textures. the device manager owns it
		/// </summary>
		/// <returns></returns>
		virtual GPUResourceFactory* GetResourceFactory() = 0;

		/// <summary>
		/// Returns the factory for creating pipeline modules from shader programs. the device manager owns it
		/// </summary>
		/// <returns></returns>
		virtual GPUPipelineFactory* GetPipelineFactory() = 0;

		/// <summary>
		/// Returns the factory for creating passes and pass sequences. the device manager owns it
		/// </summary>
		/// <returns></returns>
		virtual GPUPassFactory* GetPassFactory() = 0;

		/// <summary>
		/// Creates a swap chain presenting to the window of the description
		/// </summary>
		/// <param name="desc">swap chain description</param>
		/// <returns>the swap chain, or null when it cannot be created</returns>
		virtual Ptr<GPUSwapChain> CreateSwapChain(const GPUSwapChainDesc& desc) = 0;

		/// <summary>
		/// Sets the shader registery used by the graphic contexts to retrieve internal shader programs.
		/// the device manager does not take ownership of the registery
		/// </summary>
		/// <param name="shaderRegistery">shader registery</param>
		void SetShaderRegistery(ShaderRegistery* shaderRegistery) { m_shaderRegistery = shaderRegistery; }

		ShaderRegistery* GetShaderRegistery() const { return m_shaderRegistery; }

		template<typename TContext, class ...Args>
		Ptr<TContext> CreateRenderContext(const GPUTextureDesc& textureDesc, GPUSwapChain* swapChain, Args && ...args)
		{
			auto context = std::make_unique<TContext>(std::forward<Args>(args)...);
			if (context->InitializeInternal(this, textureDesc, swapChain))
			{
				return context;
			}
			return nullptr;
		}

	protected:
		ShaderRegistery* m_shaderRegistery = nullptr;
	};
}