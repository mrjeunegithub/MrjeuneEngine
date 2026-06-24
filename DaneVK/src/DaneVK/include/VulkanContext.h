#pragma once
#ifndef VULKAN_CONTEXT_H_INCLUDED
#define VULKAN_CONTEXT_H_INCLUDED


#include "NKWindow/NkWindow.h"
#if defined(_WIN32) || defined(NKENTSEU_PLATFORM_WINDOWS)
    #define VK_USE_PLATFORM_WIN32_KHR
#endif
#include "vulkan/vulkan.h"
#include "NKMath/NKMath.h"
#include <fstream>
#include <set>

// Définir une macro de secours si NK_VK_CHECK n'est pas encore définie dans ton framework
#ifndef NK_VK_CHECK
    #define NK_VK_CHECK(x) x
#endif

using namespace nkentseu;
using namespace math;

struct QueueFamilyIndices { 
    int32 graphicsFamily = -1;  // -1 = non trouvé 
    int32 presentFamily  = -1; 
 
    bool isComplete() const { 
        return graphicsFamily >= 0 && presentFamily >= 0; 
    } 
}; 

// Query des capacités de la surface 
struct SwapchainSupportDetails { 
    VkSurfaceCapabilitiesKHR        capabilities; 
    std::vector<VkSurfaceFormatKHR> formats; 
    std::vector<VkPresentModeKHR>   presentModes; 
};
 

class VulkanContext 
{
private:
    VkInstance mInstance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT mDebugMessenger = VK_NULL_HANDLE;
    VkPhysicalDevice mSelectedDevice = VK_NULL_HANDLE;
    VkSurfaceKHR mSurface = VK_NULL_HANDLE;
    QueueFamilyIndices mIndices;
    VkQueue mGraphicsQueue, mPresentQueue;
    VkDevice mDevice = VK_NULL_HANDLE;
    VkRenderPass mRenderPass;
    VkPipelineLayout mPipelineLayout = VK_NULL_HANDLE;
    VkPipeline mGraphicsPipeline = VK_NULL_HANDLE;

    SwapchainSupportDetails mDetails;
    VkFormat mSwapchainFormat;
    VkExtent2D mSwapchainExtent;


    VkSwapchainKHR mSwapchain = VK_NULL_HANDLE;
    std::vector<VkImage> mSwapchainImages; 
    std::vector<VkImageView> mSwapchainImageViews;
    std::vector<VkFramebuffer> mFramebuffers;

    VkCommandPool mCommandPool = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> mCommandBuffers;
    static constexpr uint32 MAX_FRAMES_IN_FLIGHT = 2;

    // Objets de synchronisation (créés une fois)  
    VkSemaphore mImageAvailableSemaphore; // Signal : image acquise
    VkSemaphore mRenderFinishedSemaphore; // Signal : rendu terminé 
    VkFence mInFlightFence; // Pour que le CPU attende le GPU 

    std::vector<VkSemaphore> mImageAvailableSemaphores;
    std::vector<VkSemaphore> mRenderFinishedSemaphores;
    std::vector<VkFence> mInFlightFences;
    uint32 mCurrentFrame = 0;

private:
    void CreateVkInstance();
    void CheckLayer();
    void CreateSurface(const NkSurfaceDesc& surfaceDesc);
    void SelectGPU();
    void FindQueueFamilies();
    void CreateVkDevice();
    void CreateSwapchain();
    void CreateVkImageViews();
    void CreateRenderPass();
    void CreateGraphicsPipeline();
    static std::vector<char> ReadSpirvFile(const std::string& path);
    VkShaderModule CreateShaderModule(const std::vector<char>& code);
    void CreateSyncObjects();
    void CreateFramebuffers();
    void CreateCommandPool();
    void CreateCommandBuffers();
    void RecordCommandBuffer(uint32 imageIndex);
    void RecreateSwapchain();

    

    void QuerySwapchainSupport();
    VkSurfaceFormatKHR ChooseSwapFormat(const std::vector<VkSurfaceFormatKHR>& formats);
    VkPresentModeKHR ChooseSwapPresentMode(const std::vector<VkPresentModeKHR>& presentModes);
    VkExtent2D ChooseSwapExtent(const VkSurfaceCapabilitiesKHR& caps, int w, int h);
    


public :
    void Init(const NkSurfaceDesc& surf);
    void Shutdown();
    void DrawFrame();

    VkInstance GetInstance() const { return mInstance; }
    VkDevice GetDevice() const { return mDevice; }
    VkSurfaceKHR GetSurface() const { return mSurface; }
    VkRenderPass GetRenderPass() const { return mRenderPass; }

   
    
};
    

#endif