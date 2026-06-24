#include "VulkanContext.h"


void VulkanContext::CreateVkInstance() 
{
        VkApplicationInfo appInfo{};
        appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        appInfo.pApplicationName = "DaneVK";
        appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
        appInfo.pEngineName = "MrJeuneEngine";
        appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
        appInfo.apiVersion = VK_API_VERSION_1_2;
        

        NkVector<const char*> extensions;
        extensions.PushBack(VK_KHR_SURFACE_EXTENSION_NAME);

    #if defined(NKENTSEU_PLATFORM_WINDOWS) || defined(_WIN32)
        extensions.PushBack(VK_KHR_WIN32_SURFACE_EXTENSION_NAME);
    #elif defined(NKENTSEU_WINDOWING_XLIB)
        extensions.PushBack(VK_KHR_XLIB_SURFACE_EXTENSION_NAME);
    #elif defined(NKENTSEU_WINDOWING_XCB)
        extensions.PushBack(VK_KHR_XCB_SURFACE_EXTENSION_NAME);
    #elif defined(NKENTSEU_WINDOWING_WAYLAND)
        extensions.PushBack(VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME);
    #elif defined(NKENTSEU_PLATFORM_ANDROID)
        extensions.PushBack(VK_KHR_ANDROID_SURFACE_EXTENSION_NAME);
    #elif defined(NKENTSEU_PLATFORM_MACOS)
        extensions.PushBack(VK_EXT_METAL_SURFACE_EXTENSION_NAME);
        extensions.PushBack(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
        extensions.PushBack(VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME);
    #endif

        // Remplacement des variables 'd.' par des valeurs explicites pour le TP01
        bool enableValidationLayers = true; // Mets à 'false' si tu veux désactiver temporairement
        bool enableDebugUtils = true;

        if (enableDebugUtils) {
            extensions.PushBack(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        }

        NkVector<const char*> layers;
        if (enableValidationLayers) {
            layers.PushBack("VK_LAYER_KHRONOS_validation");
            logger.Infof("[NkVulkan] Validation layers enabled");
        }

        VkInstanceCreateInfo info{};
        info.sType                   = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        info.pApplicationInfo        = &appInfo;
        info.enabledExtensionCount   = (uint32)extensions.Size();
        info.ppEnabledExtensionNames = extensions.Data();
        info.enabledLayerCount       = (uint32)layers.Size();
        info.ppEnabledLayerNames     = layers.Data();

    #if defined(NKENTSEU_PLATFORM_MACOS)
        info.flags = VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
    #endif

        NK_VK_CHECK(vkCreateInstance(&info, nullptr, &mInstance));
        logger.Infof("[NkVulkan] VkInstance created successfully!");

}

void VulkanContext::CheckLayer()
{
    VkDebugUtilsMessengerCreateInfoEXT debugInfo{};
    debugInfo.sType =
        VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;

    debugInfo.messageSeverity =
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;

    debugInfo.messageType =
        VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;

    debugInfo.pfnUserCallback =
        [](VkDebugUtilsMessageSeverityFlagBitsEXT,
           VkDebugUtilsMessageTypeFlagsEXT,
           const VkDebugUtilsMessengerCallbackDataEXT* data,
           void*) -> VkBool32
        {
            std::cout
                << "[Vulkan Validation] "
                << data->pMessage
                << std::endl;

            return VK_FALSE;
        };

    auto createDebug =(PFN_vkCreateDebugUtilsMessengerEXT)
    vkGetInstanceProcAddr(mInstance, "vkCreateDebugUtilsMessengerEXT");

    if(!createDebug)
        logger.Error("Extension Debug Utils indisponible");
    VkResult result =createDebug(mInstance, &debugInfo, nullptr, &mDebugMessenger);

    if(result != VK_SUCCESS)
    {
        logger.Error("Impossible de créer le Debug Messenger");
    }
        
}
void VulkanContext::SelectGPU()
{
    // Énumérer les GPUs disponibles 
    uint32 deviceCount = 0; 
    vkEnumeratePhysicalDevices(mInstance, &deviceCount, nullptr); 
    if (deviceCount == 0) { 
        logger.Error("Aucun GPU avec support Vulkan trouvé !"); 
    } 
    
    std::vector<VkPhysicalDevice> physicalDevices(deviceCount); 
    vkEnumeratePhysicalDevices(mInstance, &deviceCount, physicalDevices.data()); 
    
    // Sélectionner le meilleur GPU via un score 
    int bestScore = 0; 
    
    for (auto device : physicalDevices) 
    { 
        VkPhysicalDeviceProperties props; 
        VkPhysicalDeviceFeatures   features; 
        vkGetPhysicalDeviceProperties(device, &props); 
        vkGetPhysicalDeviceFeatures(device, &features); 
    
        int score = 0; 
        // GPU dédié (carte graphique séparée) >> GPU intégré 
        if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) 
            score += 1000; 
        // Taille max des textures comme indicateur de puissance 
        score += props.limits.maxImageDimension2D; 
    
        printf("GPU: %s, score: %d\n", props.deviceName, score); 
    
        if (score > bestScore) { 
            bestScore       = score; 
            mSelectedDevice  = device; 
        } 
    }
}

    // Trouver les indices des queue families nécessaires 
void VulkanContext::FindQueueFamilies() 
{ 
    uint32 count = 0;     
    vkGetPhysicalDeviceQueueFamilyProperties(mSelectedDevice, &count, nullptr); 
    std::vector<VkQueueFamilyProperties> families(count); 
    vkGetPhysicalDeviceQueueFamilyProperties(mSelectedDevice, &count, families.data()); 
 
    for (int i = 0; i < (int)count; i++) { 
        // Vérifier le support graphics 
        if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) 
            mIndices.graphicsFamily = i; 
 
        // Vérifier le support de présentation sur notre surface 
        VkBool32 presentSupport = VK_FALSE; 
        vkGetPhysicalDeviceSurfaceSupportKHR(mSelectedDevice, i, mSurface, &presentSupport); 
        if (presentSupport) mIndices.presentFamily = i; 
 
        if (mIndices.isComplete()) break; 
    } 
} 

void VulkanContext::CreateVkDevice()
{
    float queuePriority = 1.0f;

    std::set<int32> uniqueFamilies =
    {
        mIndices.graphicsFamily,
        mIndices.presentFamily
    };

    std::vector<VkDeviceQueueCreateInfo> queueInfos;

    for (int32 family : uniqueFamilies)
    {
        VkDeviceQueueCreateInfo queueInfo{};
        queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueInfo.queueFamilyIndex = family;
        queueInfo.queueCount = 1;
        queueInfo.pQueuePriorities = &queuePriority;
        queueInfos.push_back(queueInfo);
    }

    VkPhysicalDeviceFeatures supportedFeatures{};
    vkGetPhysicalDeviceFeatures(mSelectedDevice, &supportedFeatures);

    if (!supportedFeatures.samplerAnisotropy)
    {
        logger.Error("Le GPU ne supporte pas l'anisotropie");
    }

    VkPhysicalDeviceFeatures deviceFeatures{};
    deviceFeatures.samplerAnisotropy = VK_TRUE;

    const std::vector<const char*> deviceExtensions =
    {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME
    };

    VkDeviceCreateInfo deviceInfo{};
    deviceInfo.sType =
        VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;

    deviceInfo.queueCreateInfoCount = static_cast<int32>(queueInfos.size());
    deviceInfo.pQueueCreateInfos = queueInfos.data();
    deviceInfo.enabledExtensionCount = static_cast<int32>(deviceExtensions.size());
    deviceInfo.ppEnabledExtensionNames = deviceExtensions.data();
    deviceInfo.pEnabledFeatures = &deviceFeatures;

    VkResult result = vkCreateDevice(mSelectedDevice, &deviceInfo, nullptr, &mDevice);

    if (result != VK_SUCCESS)
    {
        logger.Error("Échec création VkDevice");
    }

    vkGetDeviceQueue( mDevice, mIndices.graphicsFamily, 0, &mGraphicsQueue);
    vkGetDeviceQueue(mDevice, mIndices.presentFamily, 0, &mPresentQueue);
}

void VulkanContext::CreateSurface(const NkSurfaceDesc& surf)
{

    VkWin32SurfaceCreateInfoKHR createInfo{};
    createInfo.sType =
        VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;

    createInfo.hinstance =
        surf.hinstance;

    createInfo.hwnd = surf.hwnd;

    VkResult result = vkCreateWin32SurfaceKHR(mInstance, &createInfo, nullptr, &mSurface);

    if(result != VK_SUCCESS)
    {
        logger.Error("Impossible de créer la surface Vulkan");
    }
}



//Fonctions de la classe VulkanContext

void VulkanContext::Init(const NkSurfaceDesc& surf)
{
    CreateVkInstance();
    CheckLayer();
    CreateSurface(surf);
    SelectGPU();
    FindQueueFamilies();
    CreateVkDevice();
    CreateSwapchain();
    CreateVkImageViews();
    CreateRenderPass();
    CreateGraphicsPipeline();
    CreateSyncObjects();
    CreateFramebuffers();
    CreateCommandPool();
    CreateCommandBuffers();
}

void VulkanContext::Shutdown()
{
    if (mDevice != VK_NULL_HANDLE)
        vkDeviceWaitIdle(mDevice);

    // Synchronisation
    if (mInFlightFence != VK_NULL_HANDLE)
        vkDestroyFence(mDevice, mInFlightFence, nullptr);

    if (mImageAvailableSemaphore != VK_NULL_HANDLE)
        vkDestroySemaphore(mDevice, mImageAvailableSemaphore, nullptr);

    if (mRenderFinishedSemaphore != VK_NULL_HANDLE)
        vkDestroySemaphore(mDevice, mRenderFinishedSemaphore, nullptr);

    // Framebuffers
    for (auto framebuffer : mFramebuffers)
        vkDestroyFramebuffer(mDevice, framebuffer, nullptr);

    // RenderPass
    if (mRenderPass != VK_NULL_HANDLE)
        vkDestroyRenderPass(mDevice, mRenderPass, nullptr);

    // Command Pool
    if (mCommandPool != VK_NULL_HANDLE)
        vkDestroyCommandPool(mDevice, mCommandPool, nullptr);

    // Image Views
    for (auto imageView : mSwapchainImageViews)
        vkDestroyImageView(mDevice, imageView, nullptr);

    // Swapchain
    if (mSwapchain != VK_NULL_HANDLE)
        vkDestroySwapchainKHR(mDevice, mSwapchain, nullptr);

    // Device
    if (mDevice != VK_NULL_HANDLE)
        vkDestroyDevice(mDevice, nullptr);

    // Surface
    if (mSurface != VK_NULL_HANDLE)
        vkDestroySurfaceKHR(mInstance, mSurface, nullptr);

    // Debug Messenger
    if (mDebugMessenger != VK_NULL_HANDLE)
    {
        auto destroyDebug =(PFN_vkDestroyDebugUtilsMessengerEXT)
            vkGetInstanceProcAddr(mInstance, "vkDestroyDebugUtilsMessengerEXT");

        if (destroyDebug)
        {
            destroyDebug(mInstance, mDebugMessenger, nullptr);
        }   
    }

    // Instance
    if (mInstance != VK_NULL_HANDLE)
    {
        vkDestroyInstance(mInstance, nullptr);
    }
}

 
void VulkanContext::QuerySwapchainSupport() {  
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(mSelectedDevice, mSurface, &mDetails.capabilities); 
 
    uint32 count; 
    vkGetPhysicalDeviceSurfaceFormatsKHR(mSelectedDevice, mSurface, &count, nullptr); 
    mDetails.formats.resize(count); 
    vkGetPhysicalDeviceSurfaceFormatsKHR(mSelectedDevice, mSurface, &count, mDetails.formats.data()); 
 
    vkGetPhysicalDeviceSurfacePresentModesKHR(mSelectedDevice, mSurface, &count, nullptr); 
    mDetails.presentModes.resize(count); 
    vkGetPhysicalDeviceSurfacePresentModesKHR(mSelectedDevice, mSurface, &count, mDetails.presentModes.data()); 
 
} 

VkSurfaceFormatKHR VulkanContext::ChooseSwapFormat(const std::vector<VkSurfaceFormatKHR>& 
formats) { 
    for (auto& f : formats) { 
        if (f.format     == VK_FORMAT_B8G8R8A8_SRGB && 
            f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) 
            return f;  // Format préféré : BGRA8 sRGB  
    } 
    return formats[0];  // Fallback 
}

// Choisir le mode de présentation 
VkPresentModeKHR VulkanContext::ChooseSwapPresentMode(const std::vector<VkPresentModeKHR>& modes) 
{ 
    for (auto& m : modes) { 
        if (m == VK_PRESENT_MODE_MAILBOX_KHR) return m;  // Triple buffering 
    } 
    return VK_PRESENT_MODE_FIFO_KHR;  // Fallback : V-Sync (toujours dispo) 
} 
 
// Choisir la résolution 
VkExtent2D VulkanContext::ChooseSwapExtent(const VkSurfaceCapabilitiesKHR& caps, int w, int h) { 
    if (caps.currentExtent.width != UINT32_MAX) 
        return caps.currentExtent;  // Résolution fixée par la plateforme 
 
    // Clamper aux limites supportées 
    return { 
        std::clamp((uint32)w, caps.minImageExtent.width, caps.maxImageExtent.width), 
        std::clamp((uint32)h, caps.minImageExtent.height, caps.maxImageExtent.height) 
    }; 
} 

    // Création de la swapchain 
void VulkanContext::CreateSwapchain()
{
    QuerySwapchainSupport(); 
    auto format  = ChooseSwapFormat(mDetails.formats); 
    auto present = ChooseSwapPresentMode(mDetails.presentModes); 
    auto extent  = ChooseSwapExtent(mDetails.capabilities, 1280, 720); 
    
    // Triple buffering si possible 
    uint32 imageCount = mDetails.capabilities.minImageCount + 1; 
    if (mDetails.capabilities.maxImageCount > 0) 
        imageCount = std::min(imageCount, mDetails.capabilities.maxImageCount); 
    
    VkSwapchainCreateInfoKHR swapInfo = {}; 
    swapInfo.sType            = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR; 
    swapInfo.surface          = mSurface; 
    swapInfo.minImageCount    = imageCount; 
    swapInfo.imageFormat      = format.format; 
    swapInfo.imageColorSpace  = format.colorSpace; 
    swapInfo.imageExtent      = extent; 
    swapInfo.imageArrayLayers = 1;  // Pas de stéréo 
    swapInfo.imageUsage       = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT; 
    
    // Si graphics et present sont sur des queues différentes 
    uint32 queueFamilyIndices[] = { 
        (uint32)mIndices.graphicsFamily, 
        (uint32)mIndices.presentFamily 
    }; 
    if (mIndices.graphicsFamily != mIndices.presentFamily) { 
        swapInfo.imageSharingMode      = VK_SHARING_MODE_CONCURRENT; 
        swapInfo.queueFamilyIndexCount = 2; 
        swapInfo.pQueueFamilyIndices   = queueFamilyIndices; 
    } else { 
        swapInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;  // Plus performant 
    } 
    
    swapInfo.preTransform   = mDetails.capabilities.currentTransform; 
    swapInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR; 
    swapInfo.presentMode    = present; 
    swapInfo.clipped        = VK_TRUE;  // Ne pas rendre les pixels couverts 
    swapInfo.oldSwapchain   = VK_NULL_HANDLE; 
    
    if (vkCreateSwapchainKHR(mDevice, &swapInfo, nullptr, &mSwapchain) != VK_SUCCESS) 
        throw std::runtime_error("Échec création swapchain");

    vkGetSwapchainImagesKHR(mDevice, mSwapchain, &imageCount, nullptr);
    mSwapchainImages.resize(imageCount);
    vkGetSwapchainImagesKHR(mDevice, mSwapchain, &imageCount, mSwapchainImages.data());

    // Stocker le format et l'extent choisis (utiles dans ImageViews/RenderPass)
    mSwapchainFormat = format.format;
    mSwapchainExtent = extent;

}

void VulkanContext::CreateVkImageViews()
{
    // Récupérer les images de la swapchain 
    mSwapchainImageViews.resize(
        mSwapchainImages.size());

    for (size_t i = 0;
         i < mSwapchainImages.size();
         i++)
    {
        VkImageViewCreateInfo viewInfo{};

        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;

        viewInfo.image = mSwapchainImages[i];

        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;

        viewInfo.format = mSwapchainFormat;
    
        // Swizzle des canaux (pas de remapping ici) 
        viewInfo.components = { 
            VK_COMPONENT_SWIZZLE_IDENTITY,  // R 
            VK_COMPONENT_SWIZZLE_IDENTITY,  // G 
            VK_COMPONENT_SWIZZLE_IDENTITY,  // B 
            VK_COMPONENT_SWIZZLE_IDENTITY   // A 
        }; 
    
        // On veut l'aspect color (pas depth, pas stencil) 
        viewInfo.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT; 
        viewInfo.subresourceRange.baseMipLevel   = 0; 
        viewInfo.subresourceRange.levelCount     = 1; 
        viewInfo.subresourceRange.baseArrayLayer = 0; 
        viewInfo.subresourceRange.layerCount     = 1; 
    
        VkResult result = vkCreateImageView(mDevice, &viewInfo, nullptr, &mSwapchainImageViews[i]);
        if(result != VK_SUCCESS)
        {
            logger.Error("Impossible de créer une ImageView");
        }
    }
    
}

void VulkanContext::CreateSyncObjects()
{
    mImageAvailableSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
    mRenderFinishedSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
    mInFlightFences.resize(MAX_FRAMES_IN_FLIGHT);

    VkSemaphoreCreateInfo semInfo{};
    semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    for(uint32 i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
    {
        vkCreateSemaphore(mDevice, &semInfo, nullptr, &mImageAvailableSemaphores[i]);

        vkCreateSemaphore(mDevice, &semInfo, nullptr, &mRenderFinishedSemaphores[i]);

        vkCreateFence(mDevice, &fenceInfo,nullptr, &mInFlightFences[i]);
    }
}

void VulkanContext::CreateRenderPass()
{
        // Description de l'attachement color 
    VkAttachmentDescription colorAttachment = {}; 
    colorAttachment.format         = mSwapchainFormat; 
    colorAttachment.samples        = VK_SAMPLE_COUNT_1_BIT;  // Pas de MSAA 
    
    // loadOp : que faire au début de la render pass ? 
    colorAttachment.loadOp  = VK_ATTACHMENT_LOAD_OP_CLEAR;   // Effacer 
    // storeOp : que faire à la fin ? 
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;  // Stocker pour afficher 
    
    // Stencil (pas utilisé dans ce module) 
    colorAttachment.stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE; 
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE; 
    
    // Layout initial : UNDEFINED (on s'en fout, on va tout effacer) 
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; 
    // Layout final : doit être PRESENT pour l'affichage 
    colorAttachment.finalLayout   = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR; 
    
    // Référence à l'attachement dans la subpass 
    VkAttachmentReference colorAttachmentRef = {}; 
    colorAttachmentRef.attachment = 0;  // Index dans le tableau d'attachements 
    colorAttachmentRef.layout     = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; 
    
    // La subpass unique 
    VkSubpassDescription subpass = {}; 
    subpass.pipelineBindPoint       = VK_PIPELINE_BIND_POINT_GRAPHICS; 
    subpass.colorAttachmentCount    = 1; 
    subpass.pColorAttachments       = &colorAttachmentRef; 
    
    // Dépendance : le rendu doit attendre que l'image soit disponible 
    VkSubpassDependency dependency = {}; 
    dependency.srcSubpass    = VK_SUBPASS_EXTERNAL;  // Avant la render pass 
    dependency.dstSubpass    = 0;                    // Notre subpass 
    dependency.srcStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; 
    dependency.srcAccessMask = 0; 
    dependency.dstStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; 
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT; 
    
    // Créer le render pass 
    VkRenderPassCreateInfo renderPassInfo = {}; 
    renderPassInfo.sType           = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO; 
    renderPassInfo.attachmentCount = 1; 
    renderPassInfo.pAttachments    = &colorAttachment; 
    renderPassInfo.subpassCount    = 1; 
    renderPassInfo.pSubpasses      = &subpass; 
    renderPassInfo.dependencyCount = 1; 
    renderPassInfo.pDependencies   = &dependency; 
    
    if (vkCreateRenderPass(mDevice, &renderPassInfo, nullptr, &mRenderPass) != 
    VK_SUCCESS) 
        throw std::runtime_error("Échec création render pass"); 
}

void VulkanContext::CreateFramebuffers()
{
    mFramebuffers.resize(mSwapchainImageViews.size());

    for (size_t i = 0; i < mSwapchainImageViews.size(); i++)
    {
        VkImageView attachments[] = { mSwapchainImageViews[i] };

        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = mRenderPass;
        framebufferInfo.attachmentCount = 1;
        framebufferInfo.pAttachments = attachments;
        framebufferInfo.width = mSwapchainExtent.width;
        framebufferInfo.height = mSwapchainExtent.height;
        framebufferInfo.layers = 1;

        if (vkCreateFramebuffer(mDevice, &framebufferInfo, nullptr, &mFramebuffers[i]) != VK_SUCCESS)
        {
            logger.Error("Impossible de créer le framebuffer");
        }
    }
}

void VulkanContext::CreateCommandPool()
{
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.queueFamilyIndex = mIndices.graphicsFamily;
    poolInfo.flags = 0; // Optional
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

    if (vkCreateCommandPool(mDevice, &poolInfo, nullptr, &mCommandPool) != VK_SUCCESS) {
        logger.Error("Impossible de créer le command pool");
    }
}

void VulkanContext::CreateCommandBuffers()
{
    mCommandBuffers.resize(mFramebuffers.size());

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = mCommandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = (uint32)mCommandBuffers.size();

    if (vkAllocateCommandBuffers(mDevice, &allocInfo, mCommandBuffers.data()) != VK_SUCCESS) {
        logger.Error("Impossible d'allouer les command buffers");
    }
}

void VulkanContext::RecordCommandBuffer(uint32 imageIndex)
{
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = 0; // Optional
    beginInfo.pInheritanceInfo = nullptr; // Optional

    vkBeginCommandBuffer(mCommandBuffers[mCurrentFrame], &beginInfo);

    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = mRenderPass;
    renderPassInfo.framebuffer = mFramebuffers[imageIndex];
    renderPassInfo.renderArea.offset = { 0, 0 };
    renderPassInfo.renderArea.extent =  mSwapchainExtent;

    VkClearValue clearColor = { {{0.3f, 0.5f, 0.4f, 1.0f}} };
    renderPassInfo.clearValueCount = 1;
    renderPassInfo.pClearValues = &clearColor;

    vkCmdBeginRenderPass(mCommandBuffers[mCurrentFrame], &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

    // Ici on pourrait ajouter des commandes de dessin (vkCmdDraw, etc.)

    vkCmdEndRenderPass(mCommandBuffers[mCurrentFrame]);

    if (vkEndCommandBuffer(mCommandBuffers[mCurrentFrame]) != VK_SUCCESS) {
        logger.Error("Impossible d'enregistrer le command buffer");
    }
}

void VulkanContext::DrawFrame()
{
    // 1. Attendre que la frame précédente soit terminée
    vkWaitForFences(
        mDevice,
        1,
        &mInFlightFences[mCurrentFrame],
        VK_TRUE,
        UINT64_MAX
    );

    // 2. Acquérir une image de la swapchain
    uint32 imageIndex;
    VkResult result = vkAcquireNextImageKHR(
        mDevice,
        mSwapchain,
        UINT64_MAX,
        mImageAvailableSemaphores[mCurrentFrame],
        VK_NULL_HANDLE,
        &imageIndex
    );

    if (result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        RecreateSwapchain();
        return;
    }

    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
    {
        throw std::runtime_error("Erreur acquisition image swapchain");
    }

    // 3. Reset fence
    vkResetFences(
        mDevice,
        1,
        &mInFlightFences[mCurrentFrame]
    );

    // 4. Réenregistrer le command buffer
    vkResetCommandBuffer(
        mCommandBuffers[mCurrentFrame],
        0
    );

    RecordCommandBuffer(
        imageIndex
    );

    // 5. Soumettre au GPU
    VkSemaphore waitSemaphores[] =
    {
        mImageAvailableSemaphores[mCurrentFrame]
    };

    VkPipelineStageFlags waitStages[] =
    {
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
    };

    VkSemaphore signalSemaphores[] =
    {
        mRenderFinishedSemaphores[mCurrentFrame]
    };

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.pWaitDstStageMask = waitStages;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &mCommandBuffers[mCurrentFrame];
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    if (vkQueueSubmit(
            mGraphicsQueue,
            1,
            &submitInfo,
            mInFlightFences[mCurrentFrame]
        ) != VK_SUCCESS)
    {
        throw std::runtime_error("Erreur vkQueueSubmit");
    }

    // 6. Présenter à l'écran
    VkSwapchainKHR swapchains[] =
    {
        mSwapchain
    };

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = swapchains;
    presentInfo.pImageIndices = &imageIndex;

    result = vkQueuePresentKHR(
        mPresentQueue,
        &presentInfo
    );

    if (result == VK_ERROR_OUT_OF_DATE_KHR ||
        result == VK_SUBOPTIMAL_KHR)
    {
        RecreateSwapchain();
    }
    else if (result != VK_SUCCESS)
    {
        throw std::runtime_error("Erreur présentation swapchain");
    }

    // 7. Frame suivante
    mCurrentFrame =
        (mCurrentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void VulkanContext::RecreateSwapchain()
{
    vkDeviceWaitIdle(mDevice);

    // Nettoyer les ressources liées à l'ancienne swapchain
    for (auto framebuffer : mFramebuffers)
        vkDestroyFramebuffer(mDevice, framebuffer, nullptr);

    for (auto imageView : mSwapchainImageViews)
        vkDestroyImageView(mDevice, imageView, nullptr);

    vkDestroySwapchainKHR(mDevice, mSwapchain, nullptr);

    // Recréer la swapchain et les ressources associées
    CreateSwapchain();
    CreateVkImageViews();
    CreateFramebuffers();
}

std::vector<char> ReadFile(const std::string& filename)
{
    std::ifstream file(filename, std::ios::ate | std::ios::binary);

    if (!file.is_open())
        logger.Error("Impossible d'ouvrir le fichier");

    size_t fileSize = (size_t)file.tellg();

    std::vector<char> buffer(fileSize);

    file.seekg(0);
    file.read(buffer.data(), fileSize);

    file.close();

    return buffer;
}

void VulkanContext::CreateGraphicsPipeline()
{
  
    
}