#include "vulkan-pch.h"
#include "VulkanDeviceManager.h"
#include "Platform/GraphicWindow.h"
#include "Rendering/HybridRenderContext.h"
#include "Rendering/EditorRenderContext.h"
#include "Rendering/RayTracingRenderContext.h"
#include "VulkanShaderCompiler.h"
#include "VulkanPipelineFactory.h"
#include "VulkanPassFactory.h"
#include "VulkanSwapChain.h"
#include "VulkanAssetManager.h"
#include "VulkanMaterialFactory.h"
#include "VulkanBufferFactory.h"
#include <set>

LuxonEngine::Rendering::Vulkan::VulkanDeviceManager* LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::s_instance;

bool LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::Initialize()
{
	// Get Supported Extensions
	UInt32 extensionCount = 0;
	vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, nullptr);
	std::vector<VkExtensionProperties> extensions(extensionCount);
	vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, extensions.data());

	// Get Supported Layers
	UInt32 layerCount = 0;
	vkEnumerateInstanceLayerProperties(&layerCount, nullptr);
	std::vector<VkLayerProperties> layers(layerCount);
	vkEnumerateInstanceLayerProperties(&layerCount, layers.data());

	// Creating Vulkan Instance
	VkApplicationInfo appInfo{
		.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
		.pNext = nullptr,
		.pApplicationName = "Vulkan Engine",
		.applicationVersion = VK_MAKE_VERSION(1, 0, 0),
		.pEngineName = "No Engine",
		.engineVersion = VK_MAKE_VERSION(1, 0, 0),
		.apiVersion = VK_API_VERSION_1_3, };

	std::vector<const char*> enabledLayers;
	std::vector<const char*> enabledExtensions;

	enabledExtensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
	enabledExtensions.push_back("VK_KHR_win32_surface");

	enabledExtensions.push_back(VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME);

#if defined(_DEBUG)

	enabledLayers.push_back("VK_LAYER_KHRONOS_validation");
	enabledExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

#endif

	VkInstanceCreateInfo vkCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
		.pNext = nullptr,
		.flags = 0,
		.pApplicationInfo = &appInfo,
		.enabledLayerCount = (UInt32)enabledLayers.size(),
		.ppEnabledLayerNames = enabledLayers.size() == 0 ? nullptr : enabledLayers.data(),
		.enabledExtensionCount = (UInt32)enabledExtensions.size(),
		.ppEnabledExtensionNames = enabledExtensions.size() == 0 ? nullptr : enabledExtensions.data(),
	};

	VkResult result = vkCreateInstance(&vkCreateInfo, nullptr, &m_instance);

	if(result != VK_SUCCESS)
		return false;

#if defined(_DEBUG)

	// Setup Debug Messenger
	VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{
		.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
		.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
		.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
		.pfnUserCallback = DebugMessageCallback,
		.pUserData = nullptr,
	};

	auto func = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(m_instance, "vkCreateDebugUtilsMessengerEXT");

	func(m_instance, &debugCreateInfo, nullptr, &m_debugMessenger);

#endif

	// Create a temporary hidden Win32 window to query surface support � no Application dependency needed
	HINSTANCE hInstance = GetModuleHandle(nullptr);
	const wchar_t* tempClassName = L"VkTempWindowClass";

	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(WNDCLASSEXW);
	wc.lpfnWndProc = DefWindowProcW;
	wc.hInstance = hInstance;
	wc.lpszClassName = tempClassName;
	RegisterClassExW(&wc);

	HWND tempHwnd = CreateWindowExW(
		0, tempClassName, L"Temp", WS_OVERLAPPEDWINDOW,
		0, 0, 100, 100,
		nullptr, nullptr, hInstance, nullptr);

	// Getting suitable physical device (preferably discrete GPU)
	UInt32 deviceCount = 0;
	vkEnumeratePhysicalDevices(m_instance, &deviceCount, nullptr);

	if (deviceCount == 0) // No Vulkan compatible devices found
	{
		DestroyWindow(tempHwnd);
		UnregisterClassW(tempClassName, hInstance);
		return false;
	}

	std::vector<VkPhysicalDevice> devices(deviceCount);
	vkEnumeratePhysicalDevices(m_instance, &deviceCount, devices.data());
	VkPhysicalDeviceProperties deviceProperties;

	VkSurfaceKHR tempSurface;
	VkWin32SurfaceCreateInfoKHR createInfo
	{
		.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR,
		.hinstance = hInstance,
		.hwnd = tempHwnd,
	};

	result = vkCreateWin32SurfaceKHR(m_instance, &createInfo, nullptr, &tempSurface);

	if (result != VK_SUCCESS)
	{
		DestroyWindow(tempHwnd);
		UnregisterClassW(tempClassName, hInstance);
		return false;
	}

	bool deviceFound = false;
	Int32 surfaceFamilyIndex = -1;
	std::vector<const char*> requiredDeviceExtensions;
	requiredDeviceExtensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);

	requiredDeviceExtensions.push_back(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME);
	requiredDeviceExtensions.push_back(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
	requiredDeviceExtensions.push_back(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);
	requiredDeviceExtensions.push_back(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
	requiredDeviceExtensions.push_back(VK_KHR_SPIRV_1_4_EXTENSION_NAME);
	requiredDeviceExtensions.push_back(VK_KHR_SHADER_FLOAT_CONTROLS_EXTENSION_NAME);
	requiredDeviceExtensions.push_back(VK_KHR_RAY_QUERY_EXTENSION_NAME);
	requiredDeviceExtensions.push_back(VK_EXT_MESH_SHADER_EXTENSION_NAME);

	for (auto& devicePtr : devices) {
		vkGetPhysicalDeviceProperties(devicePtr, &deviceProperties);
		if (deviceProperties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU &&
			CheckQueueSupport(devicePtr) &&
			CheckDeviceExtensionSupport(devicePtr, requiredDeviceExtensions) &&
			CheckDeviceSwapChainSupport(devicePtr, tempSurface))
		{
			surfaceFamilyIndex = FindPresentFamilies(devicePtr, tempSurface);
			if(surfaceFamilyIndex == -1)
				continue;

			deviceFound = true;
			m_physicalDevice = devicePtr;
			break;
		}
	}

	vkDestroySurfaceKHR(m_instance, tempSurface, nullptr);
	DestroyWindow(tempHwnd);
	UnregisterClassW(tempClassName, hInstance);

	if (deviceFound == false) // No Suitable discrete GPU found
		return false;


	// Create Logical Device and Graphics Queue
	float queuePriority = 1.0f;
	Int32 graphicsQueueFamilyIndex = FindQueueFamilies(m_physicalDevice, VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT);

	VkPhysicalDeviceFeatures deviceFeatures{};
	deviceFeatures.geometryShader = VK_TRUE;

	std::set<UInt32> uniqueQueueFamilies = { (UInt32)graphicsQueueFamilyIndex, (UInt32)surfaceFamilyIndex };

	std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;

	for(auto& queueFamily : uniqueQueueFamilies) {
		VkDeviceQueueCreateInfo queueCreateInfo{
			.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0,
			.queueFamilyIndex = queueFamily,
			.queueCount = 1,
			.pQueuePriorities = &queuePriority,
		};
		queueCreateInfos.push_back(queueCreateInfo);
	}

	// acceleration structure feature
	VkPhysicalDeviceAccelerationStructureFeaturesKHR accelStructFeature{};
	accelStructFeature.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
	accelStructFeature.pNext = nullptr;
	accelStructFeature.accelerationStructure = VK_TRUE;

	// ray tracing pipeline feature
	VkPhysicalDeviceRayTracingPipelineFeaturesKHR rtPipelineFeature{};
	rtPipelineFeature.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR;
	rtPipelineFeature.pNext = &accelStructFeature;
	rtPipelineFeature.rayTracingPipeline = VK_TRUE;

	// ray query feature (required when SPIR-V uses RayQueryKHR capability)
	VkPhysicalDeviceRayQueryFeaturesKHR rayQueryFeature{};
	rayQueryFeature.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR;
	rayQueryFeature.pNext = &rtPipelineFeature;
	rayQueryFeature.rayQuery = VK_TRUE;

	// mesh shader feature (required when SPIR-V uses MeshShadingEXT capability)
	VkPhysicalDeviceMeshShaderFeaturesEXT meshShaderFeature{};
	meshShaderFeature.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT;
	meshShaderFeature.pNext = &rayQueryFeature;
	meshShaderFeature.taskShader = VK_TRUE;
	meshShaderFeature.meshShader = VK_TRUE;

	VkPhysicalDeviceVulkan12Features enabled12{};
	enabled12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
	enabled12.pNext = &meshShaderFeature;
	enabled12.descriptorIndexing = VK_TRUE;
	enabled12.runtimeDescriptorArray = VK_TRUE;
	enabled12.bufferDeviceAddress = VK_TRUE;
	enabled12.uniformBufferStandardLayout = VK_TRUE;
	enabled12.scalarBlockLayout = VK_TRUE;

	// top-level features2
	VkPhysicalDeviceFeatures2 features2{};
	features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
	features2.pNext = &enabled12;
	features2.features = deviceFeatures;

	VkDeviceCreateInfo deviceCreateInfo{
		.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
		.pNext = &features2,
		.flags = 0,
		.queueCreateInfoCount = (UInt32)queueCreateInfos.size(),
		.pQueueCreateInfos = queueCreateInfos.data(),
		.enabledExtensionCount = (UInt32)requiredDeviceExtensions.size(),
		.ppEnabledExtensionNames = requiredDeviceExtensions.data(),
		.pEnabledFeatures = nullptr,
	};

	result = vkCreateDevice(m_physicalDevice, &deviceCreateInfo, nullptr, &m_graphicDevice);

	if (result != VK_SUCCESS)
		return false;

	m_graphicsQueueFamilyIndex = (UInt32)graphicsQueueFamilyIndex;
	m_surfaceQueueFamilyIndex = (UInt32)surfaceFamilyIndex;

	m_accelProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR;

	m_rtPipelineProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR;

	// chain them into VkPhysicalDeviceProperties2
	VkPhysicalDeviceProperties2 props2{};
	props2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
	props2.pNext = &m_accelProps;
	m_accelProps.pNext = &m_rtPipelineProps;

	vkGetPhysicalDeviceProperties2(m_physicalDevice, &props2);

	s_instance = this;
	m_bufferFactory = std::make_shared<VulkanBufferFactory>(m_graphicDevice, m_physicalDevice);

	m_shaderCompiler = std::make_shared<VulkanShaderCompiler>(m_graphicDevice);
	
	if(m_shaderCompiler->Initialize() == false)
		return false;

	m_assetManager = std::make_shared<VulkanAssetManager>(m_graphicDevice, m_physicalDevice);

	if (m_assetManager->Initializes(m_graphicsQueueFamilyIndex) == false)
		return false;

	m_pipelineFactory = std::make_shared<VulkanPipelineFactory>(m_graphicDevice);
	m_passFactory = std::make_unique<VulkanPassFactory>(m_graphicDevice, m_graphicsQueueFamilyIndex);

	return true;
}
ref<LuxonEngine::Rendering::GraphicContext> LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::CreateHybridContextForWindows(ref<LuxonEngine::Platform::GraphicWindow>& window)
{
	ref<HybridRenderContext> context = std::make_shared<HybridRenderContext>(CreateRenderContextDesc(window));

	if (context->Initialize() == false)
		return nullptr;

	return context;
}

ref<LuxonEngine::Rendering::GraphicContext> LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::CreateRayTracingContextForWindows(ref<LuxonEngine::Platform::GraphicWindow>& window)
{
	SwapChainRenderContextDesc desc = CreateRenderContextDesc(window, GPUTextureUsage::UnorderedAccess | GPUTextureUsage::TransferDestination);
	desc.rayTracingOutputFormat = GPUFormat::R32G32B32A32_FLOAT;
	desc.rayTracingOutputUsage = GPUTextureUsage::UnorderedAccess | GPUTextureUsage::TransferSource | GPUTextureUsage::ShaderResource;
	ref<RayTracingRenderContext> context = std::make_shared<RayTracingRenderContext>(std::move(desc));

	if (context->Initialize() == false)
		return nullptr;

	return context;
}

ref<LuxonEngine::Rendering::GraphicContext> LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::CreateEditorContext(ref<LuxonEngine::Platform::GraphicWindow>& window)
{
	ref<EditorRenderContext> context = std::make_shared<EditorRenderContext>(CreateRenderContextDesc(window));

	if (context->Initialize() == false)
		return nullptr;

	return context;
}

LuxonEngine::Rendering::SwapChainRenderContextDesc LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::CreateRenderContextDesc(ref<LuxonEngine::Platform::GraphicWindow>& window, GPUTextureUsage swapChainUsage)
{
	GPUSwapChainDesc swapChainDesc{ .window = window.get(), .bufferCount = 2, .usage = swapChainUsage };

	SwapChainRenderContextDesc desc;
	desc.resourceFactory = GetResourceFactory();
	desc.pipelineFactory = m_pipelineFactory.get();
	desc.passFactory = m_passFactory.get();
	desc.assetManager = m_assetManager;
	desc.shaderRegistery = m_shaderRegistery;
	desc.swapChain = CreateSwapChain(swapChainDesc);
	desc.flipProjectionY = true;
	desc.solidCullMode = GPUCullMode::None;
	desc.transformBufferKind = GPUTransformBufferKind::Structured;
	return desc;
}

ref<LuxonEngine::Rendering::GPUAssetManager> LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::CreateAssetManager()
{
	return m_assetManager;
}

ref<LuxonEngine::Rendering::ShaderCompiler> LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::GetShaderCompiler()
{
	return m_shaderCompiler;
}

ref<LuxonEngine::Rendering::MaterialFactory> LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::CreateMaterialFactory()
{
	ref<VulkanMaterialFactory> materialFactory = std::make_shared<VulkanMaterialFactory>();
	return materialFactory;
}

LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::VulkanDeviceManager() = default;

LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::~VulkanDeviceManager()
{
#if defined(_DEBUG)
	auto func = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(m_instance, "vkDestroyDebugUtilsMessengerEXT");
	func(m_instance, m_debugMessenger, nullptr);
#endif

	m_pipelineFactory.reset();
	vkDestroyDevice(m_graphicDevice, nullptr);
	vkDestroyInstance(m_instance, nullptr);
}
VkQueue LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::GetGraphicsQueue() const
{
	VkQueue graphicsQueue;
	vkGetDeviceQueue(m_graphicDevice, m_graphicsQueueFamilyIndex, 0, &graphicsQueue);
	return graphicsQueue;
}
#if defined(_DEBUG)

VKAPI_ATTR VkBool32 VKAPI_CALL LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::DebugMessageCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity, VkDebugUtilsMessageTypeFlagsEXT messageType, const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserData)
{
	if (messageSeverity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {// consider warning and error messages only
		std::string message = "[VULKAN ";
		message += (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) ? "ERROR] --> " : "WARNING] --> ";
		message += pCallbackData->pMessage;
		message += '\n';
		OutputDebugStringA(message.c_str());
	}
	
	return VK_FALSE;
}

#endif

bool LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::CheckQueueSupport(VkPhysicalDevice device)
{
	UInt32 targetFlags = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT | VK_QUEUE_TRANSFER_BIT;
	UInt32 flags = 0;

	UInt32 queueFamilyCount = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);
	std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
	vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

	for(auto & queueFamily : queueFamilies) {
		flags |= (queueFamily.queueFlags & targetFlags);
	}

	return flags == targetFlags;
}

Int32 LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::FindQueueFamilies(VkPhysicalDevice device, UInt32 flag)
{
	UInt32 queueFamilyCount = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);
	std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
	vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

	for(int i = 0; i < queueFamilyCount; i++) {
		if ((queueFamilies[i].queueFlags & flag) == flag)
			return i;
	}

	return -1;
}

Int32 LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::FindPresentFamilies(VkPhysicalDevice device, VkSurfaceKHR surface)
{
	UInt32 queueFamilyCount = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);
	std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
	vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());
	VkBool32 presentSupport = false;

	for (int i = 0; i < queueFamilyCount; i++) {
		vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport);

		if (presentSupport)
			return i;
	}

	return -1;
}

bool LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::CheckDeviceExtensionSupport(VkPhysicalDevice device, const std::vector<const char*>& requiredExtensions)
{
	uint32_t extensionCount;
	vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);

	std::vector<VkExtensionProperties> availableExtensions(extensionCount);
	vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, availableExtensions.data());

	std::set<std::string> tempExtensions(requiredExtensions.begin(), requiredExtensions.end());

	for (const auto& extension : availableExtensions) {
		tempExtensions.erase(extension.extensionName);
	}

	return tempExtensions.empty();
}

bool LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::CheckDeviceSwapChainSupport(VkPhysicalDevice device, VkSurfaceKHR surface)
{
	std::vector<VkSurfaceFormatKHR> formats;
	std::vector<VkPresentModeKHR> presentModes;

	uint32_t formatCount;
	vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, nullptr);
	uint32_t presentModeCount;
	vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, nullptr);
	return formatCount > 0 && presentModeCount > 0;
}

LuxonEngine::Rendering::GPUResourceFactory* LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::GetResourceFactory()
{
	return m_bufferFactory.get();
}

LuxonEngine::Rendering::GPUPipelineFactory* LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::GetPipelineFactory()
{
	return m_pipelineFactory.get();
}

LuxonEngine::Rendering::GPUPassFactory* LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::GetPassFactory()
{
	return m_passFactory.get();
}

Ptr<LuxonEngine::Rendering::GPUSwapChain> LuxonEngine::Rendering::Vulkan::VulkanDeviceManager::CreateSwapChain(const GPUSwapChainDesc& desc)
{
	auto swapChain = std::make_unique<VulkanSwapChain>(m_instance, m_physicalDevice, m_graphicDevice, m_surfaceQueueFamilyIndex);

	if (swapChain->Initialize(desc) == false)
		return nullptr;

	return swapChain;
}
