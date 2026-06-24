#include "NKWindow/Core/NkMain.h"
#include "include/VulkanContext.h"

// 1. Activer les extensions de plateforme Vulkan pour Windows avant l'inclusion


using namespace nkentseu;


// =============================================================================
// Point d'entrée — nkmain
// =============================================================================
int nkmain(const NkEntryState& state) {

    // -------------------------------------------------------------------------
    // 2. Fenêtre
    // -------------------------------------------------------------------------
    NkWindowConfig cfg;
    cfg.title       = "DaneVK";
    cfg.width       = 1280;
    cfg.height      = 720;
    cfg.centered    = true;
    cfg.resizable   = true;
    cfg.dropEnabled = true;

    NkWindow window(cfg);
    if (!window.IsOpen()) {
        logger.Error("[Sandbox] Window creation FAILED");
        NkContextShutdown();
        return -2;
    }

    // Extraction correcte (par copie ou commente si inutile pour l'instant)
    auto surf = window.GetSurfaceDesc();

    //Creation du contexte Vulkan
    VulkanContext vkContext;
    vkContext.Init(surf);
    
    // -------------------------------------------------------------------------
    // 5. Boucle principale
    // -------------------------------------------------------------------------
    auto& eventSystem = NkEvents();

    bool running = true;

    while (running)
    {
        while (NkEvent* event = eventSystem.PollEvent())
        {
            if (event->As<NkWindowCloseEvent>())
            {
                running = false;
                break;
            }
        }

        if (!running)
            break;

        // Rendu Vulkan
        vkContext.DrawFrame();
    }

    // -------------------------------------------------------------------------
    // Nettoyage
    // -------------------------------------------------------------------------
    vkContext.Shutdown();

    logger.Infof("[DaneVK] VulkanContext destroyed");

    window.Close();
    return 0;
}