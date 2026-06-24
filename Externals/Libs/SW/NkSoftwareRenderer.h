#pragma once
// =============================================================================
// NkSoftwareRenderer.h
// Moteur de rendu logiciel 2D - Framebuffer, Rasterizer, Vertex, Fragment
// =============================================================================
// Fonctionnalités :
//   • Framebuffer logiciel avec buffer de pixels RGBA8
//   • Structure Vertex 2D (position, couleur, UV, épaisseur de ligne)
//   • Structure Fragment pour l'interpolation et le shading
//   • Rasterizer : points, lignes (Bresenham), triangles (scanline)
//   • Blending basique : None, Alpha, Additive, Multiply
//   • Fonctions de dessin : Clear, DrawPixel, DrawLine, DrawTriangle, DrawQuad
//
// Usage typique :
//   NkSoftwareRenderer renderer(800, 600);
//   renderer.Clear({0, 0, 0, 255});
//   renderer.DrawTriangle(v0, v1, v2, {255, 0, 0, 255});
//   const uint8_t* pixels = renderer.GetFramebuffer().pixels;
//
// Notes :
//   • Une instruction par ligne pour lisibilité et débogage
//   • Tous les membres publics sont documentés
//   • Exemples d'utilisation en fin de fichier
// =============================================================================

#include "NkTypes.h"
#include "NKMath/NKMath.h"
#include "NKWindow/Core/NkSurface.h"
#include "NKMath/NkMat.h"
#include <cstdint>
#include <cstring>
#include <algorithm>

namespace nkentseu {

    // -------------------------------------------------------------------------
    // NkColorRGBA8 - Couleur 8 bits par canal (RGBA)
    // -------------------------------------------------------------------------
    struct NkColorRGBA8 {
        uint8_t r = 0;  // Canal rouge [0-255]
        uint8_t g = 0;  // Canal vert [0-255]
        uint8_t b = 0;  // Canal bleu [0-255]
        uint8_t a = 255; // Canal alpha [0-255], opaque par défaut

        // Constructeur par défaut
        NkColorRGBA8() = default;

        // Constructeur avec valeurs
        NkColorRGBA8(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha = 255);

        // Opérateur d'égalité
        bool operator==(const NkColorRGBA8& other) const;

        // Opérateur de différence
        bool operator!=(const NkColorRGBA8& other) const;

        // Conversion en uint32_t (format 0xAABBGGRR pour compatibilité little-endian)
        uint32_t ToU32() const;

        // Création depuis uint32_t
        static NkColorRGBA8 FromU32(uint32_t value);

        // Interpolation linéaire entre deux couleurs
        static NkColorRGBA8 Lerp(const NkColorRGBA8& a, const NkColorRGBA8& b, float t);
    };

    // -------------------------------------------------------------------------
    // NkVertex2D - Vertex pour primitives 2D
    // -------------------------------------------------------------------------
    struct NkVertex2D {
        math::NkVec2f position;    // Position écran en pixels (x, y)
        NkColorRGBA8  color;       // Couleur du vertex
        math::NkVec2f uv;          // Coordonnées de texture (optionnel)
        float         pointSize;   // Taille pour les points (en pixels)
        float         lineWidth;   // Épaisseur pour les lignes (en pixels)

        // Constructeur par défaut
        NkVertex2D();

        // Constructeur complet
        NkVertex2D(float x, float y, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);

        // Constructeur avec Vec2
        NkVertex2D(const math::NkVec2f& pos, const NkColorRGBA8& col);
    };

    // -------------------------------------------------------------------------
    // NkFragment - Données interpolées pour le shading d'un pixel
    // -------------------------------------------------------------------------
    struct NkFragment {
        math::NkVec2f position;    // Position du pixel (x, y)
        NkColorRGBA8  color;       // Couleur interpolée
        math::NkVec2f uv;          // UV interpolés pour texturing
        float         depth;       // Valeur de profondeur (optionnel, 0.0-1.0)
        bool          discard;     // Flag pour discard le fragment (alpha test)

        // Constructeur par défaut
        NkFragment();

        // Constructeur avec position et couleur
        NkFragment(float x, float y, const NkColorRGBA8& col);
    };

    // -------------------------------------------------------------------------
    // NkBlendMode - Modes de blending supportés
    // -------------------------------------------------------------------------
    enum class NkBlendMode : uint8_t {
        None,           // Remplacement pur : dest = src
        Alpha,          // Alpha blending standard : dest = src * a + dest * (1-a)
        Additive,       // Additif : dest = src + dest
        Multiply,       // Multiplicatif : dest = src * dest / 255
        Screen,         // Screen : dest = 255 - (255-src)*(255-dest)/255
        Count           // Valeur pour itération/validation
    };

    // -------------------------------------------------------------------------
    // NkFramebuffer - Buffer de pixels en mémoire pour rendu logiciel
    // -------------------------------------------------------------------------
    struct NkFramebuffer {
        uint8_t* pixels;        // Tableau linéaire de pixels (format RGBA, 4 octets/pixel)
        uint32_t width;         // Largeur du framebuffer en pixels
        uint32_t height;        // Hauteur du framebuffer en pixels
        uint32_t stride;        // Nombre d'octets par ligne (width * 4, padding éventuel)
        bool     ownsMemory;    // Flag : ce framebuffer gère-t-il sa propre mémoire ?

        // Constructeur par défaut (framebuffer invalide)
        NkFramebuffer();

        // Constructeur avec allocation interne
        NkFramebuffer(uint32_t w, uint32_t h);

        // Constructeur avec buffer externe (pas de copie, pas de ownership)
        NkFramebuffer(uint8_t* externalPixels, uint32_t w, uint32_t h, uint32_t strideBytes);

        // Destructeur : libère la mémoire si ownsMemory == true
        ~NkFramebuffer();

        // Supprime copy, autorise move
        NkFramebuffer(const NkFramebuffer&) = delete;
        NkFramebuffer& operator=(const NkFramebuffer&) = delete;
        NkFramebuffer(NkFramebuffer&& other) noexcept;
        NkFramebuffer& operator=(NkFramebuffer&& other) noexcept;

        // Initialisation avec allocation interne
        bool Create(uint32_t w, uint32_t h);

        // Destruction et libération de mémoire
        void Destroy();

        // Vérifie si le framebuffer est valide et utilisable
        bool IsValid() const;

        // Accède à un pixel à (x, y) en écriture, retourne nullptr si hors limites
        NkColorRGBA8* GetPixelPtr(uint32_t x, uint32_t y);

        // Accède à un pixel à (x, y) en lecture, retourne noir si hors limites
        NkColorRGBA8 GetPixel(uint32_t x, uint32_t y) const;

        // Remplit tout le framebuffer avec une couleur unie
        void Clear(const NkColorRGBA8& color);

        // Remplit une région rectangulaire avec une couleur
        void ClearRect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const NkColorRGBA8& color);

        // Copie le contenu vers un autre framebuffer (avec redimensionnement si nécessaire)
        void BlitTo(NkFramebuffer& target) const;
    };

    // -------------------------------------------------------------------------
    // NkRasterizer - Moteur de rasterization pour primitives 2D
    // -------------------------------------------------------------------------
    class NkRasterizer {
    public:
        // Constructeur : lie le rasterizer à un framebuffer cible
        explicit NkRasterizer(NkFramebuffer& target);

        // Définit le framebuffer cible pour le rendu
        void SetTarget(NkFramebuffer& target);

        // Récupère le framebuffer cible actuel
        NkFramebuffer& GetTarget() const;

        // Définit le mode de blending pour les opérations de dessin
        void SetBlendMode(NkBlendMode mode);

        // Récupère le mode de blending actuel
        NkBlendMode GetBlendMode() const;

        // Active/désactive le test d'alpha (discard si alpha < threshold)
        void SetAlphaTest(bool enabled, uint8_t threshold = 1);

        // Dessine un pixel à (x, y) avec la couleur donnée (respecte blending)
        void DrawPixel(int32_t x, int32_t y, const NkColorRGBA8& color);

        // Dessine un point centré sur (x, y) avec taille et couleur
        void DrawPoint(float x, float y, float size, const NkColorRGBA8& color);

        // Dessine une ligne entre (x0,y0) et (x1,y1) avec couleur et épaisseur
        void DrawLine(float x0, float y0, float x1, float y1, float thickness, const NkColorRGBA8& color);

        // Dessine un triangle rempli avec les 3 vertices et couleur interpolée
        void DrawTriangle(const NkVertex2D& v0, const NkVertex2D& v1, const NkVertex2D& v2);

        // Dessine un quad (2 triangles) à partir de 4 vertices
        void DrawQuad(const NkVertex2D& v0, const NkVertex2D& v1, const NkVertex2D& v2, const NkVertex2D& v3);

        // Dessine un rectangle rempli à (x,y) de taille (w,h) avec couleur
        void DrawRect(float x, float y, float w, float h, const NkColorRGBA8& color);

        // Dessine un rectangle avec bordure : couleur de remplissage + couleur de bord
        void DrawRectOutlined(float x, float y, float w, float h, const NkColorRGBA8& fill, const NkColorRGBA8& outline, float outlineWidth = 1.0f);

        // Applique le blending sur un pixel destination avec une couleur source
        static void BlendPixel(NkColorRGBA8& dest, const NkColorRGBA8& src, NkBlendMode mode);

    private:
        // Fonction de shading par défaut : retourne la couleur interpolée du fragment
        NkColorRGBA8 ShadeFragment(const NkFragment& frag);

        // Rasterization d'un triangle en mode scanline avec interpolation barycentrique
        void RasterizeTriangleScanline(const NkVertex2D& v0, const NkVertex2D& v1, const NkVertex2D& v2);

        // Algorithme de ligne épaissie (naïf : multiple lignes Bresenham)
        void DrawThickLineBresenham(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t thickness, const NkColorRGBA8& color);

        // Algorithme de Bresenham pour ligne 1px
        void DrawLineBresenham(int32_t x0, int32_t y0, int32_t x1, int32_t y1, const NkColorRGBA8& color);

        // Interpolation barycentrique de couleur entre 3 vertices pour un point (x,y)
        NkColorRGBA8 InterpolateColor(float x, float y, const NkVertex2D& v0, const NkVertex2D& v1, const NkVertex2D& v2);

        // Clamp une valeur float dans un intervalle [min, max]
        static float Clamp(float value, float minVal, float maxVal);

        // Clamp un entier dans un intervalle [min, max]
        static int32_t ClampInt(int32_t value, int32_t minVal, int32_t maxVal);

        NkFramebuffer* mTarget;           // Framebuffer de rendu cible
        NkBlendMode    mBlendMode;        // Mode de blending actif
        bool           mAlphaTestEnabled; // Flag test d'alpha
        uint8_t        mAlphaThreshold;   // Seuil de discard pour alpha test
    };

    // -------------------------------------------------------------------------
    // NkSoftwareRenderer - Classe de haut niveau pour rendu logiciel 2D
    // -------------------------------------------------------------------------
    class NkSoftwareRenderer {
    public:
        // Constructeur : crée un framebuffer interne de taille (w, h)
        NkSoftwareRenderer(uint32_t width, uint32_t height);

        // Constructeur avec framebuffer externe (pas de copie)
        NkSoftwareRenderer(NkFramebuffer& externalBuffer);

        // Destructeur : libère les ressources si framebuffer interne
        ~NkSoftwareRenderer();

        // Supprime copy, autorise move
        NkSoftwareRenderer(const NkSoftwareRenderer&) = delete;
        NkSoftwareRenderer& operator=(const NkSoftwareRenderer&) = delete;
        NkSoftwareRenderer(NkSoftwareRenderer&&) = default;
        NkSoftwareRenderer& operator=(NkSoftwareRenderer&&) = default;

        // Récupère le framebuffer de rendu (pour lecture ou blit)
        NkFramebuffer& GetFramebuffer();

        // Récupère le framebuffer en lecture seule
        const NkFramebuffer& GetFramebuffer() const;

        // Récupère le rasterizer pour dessin de primitives
        NkRasterizer& GetRasterizer();

        // Efface l'écran avec une couleur unie
        void Clear(const NkColorRGBA8& color);

        // Définit le mode de blending pour toutes les opérations suivantes
        void SetBlendMode(NkBlendMode mode);

        // Active/désactive le test d'alpha avec seuil optionnel
        void SetAlphaTest(bool enabled, uint8_t threshold = 1);

        // Dessine un pixel à (x, y) avec couleur
        void DrawPixel(int32_t x, int32_t y, const NkColorRGBA8& color);

        // Dessine un point de taille donnée à (x, y)
        void DrawPoint(float x, float y, float size, const NkColorRGBA8& color);

        // Dessine une ligne entre deux points avec épaisseur et couleur
        void DrawLine(float x0, float y0, float x1, float y1, float thickness, const NkColorRGBA8& color);

        // Dessine un triangle rempli avec interpolation de couleur entre vertices
        void DrawTriangle(const NkVertex2D& v0, const NkVertex2D& v1, const NkVertex2D& v2);

        // Dessine un quad (rectangle texturable) avec 4 vertices
        void DrawQuad(const NkVertex2D& v0, const NkVertex2D& v1, const NkVertex2D& v2, const NkVertex2D& v3);

        // Dessine un rectangle rempli simple
        void DrawRect(float x, float y, float w, float h, const NkColorRGBA8& color);

        // Dessine un rectangle avec bordure
        void DrawRectOutlined(float x, float y, float w, float h, const NkColorRGBA8& fill, const NkColorRGBA8& outline, float outlineWidth = 1.0f);

        // Copie le framebuffer vers une surface système (ex: pour affichage)
        void PresentToSurface(NkSurfaceDesc& surface) const;

        // Redimensionne le framebuffer interne (recrée le buffer, perte du contenu)
        bool Resize(uint32_t newWidth, uint32_t newHeight);

        // Récupère les dimensions actuelles du framebuffer
        math::NkVec2u GetSize() const;

    private:
        NkFramebuffer mFramebuffer;     // Framebuffer de rendu (interne ou externe)
        NkRasterizer  mRasterizer;      // Rasterizer lié au framebuffer
        bool          mOwnsFramebuffer; // Flag : ce renderer gère-t-il le framebuffer ?
    };

} // namespace nkentseu

// =============================================================================
// EXEMPLES D'UTILISATION
// =============================================================================
/*
// -----------------------------------------------------------------------------
// Exemple 1 : Rendu basique avec framebuffer interne
// -----------------------------------------------------------------------------
#include "NkSoftwareRenderer.h"

void Example_BasicRendering() {
    // Créer un renderer 800x600 avec framebuffer interne
    nkentseu::NkSoftwareRenderer renderer(800, 600);

    // Effacer l'écran en noir
    renderer.Clear({0, 0, 0, 255});

    // Dessiner un triangle rouge-vert-bleu avec interpolation de couleur
    nkentseu::NkVertex2D v0(400, 100, 255, 0, 0);    // Rouge en haut
    nkentseu::NkVertex2D v1(200, 500, 0, 255, 0);    // Vert en bas-gauche
    nkentseu::NkVertex2D v2(600, 500, 0, 0, 255);    // Bleu en bas-droite
    renderer.DrawTriangle(v0, v1, v2);

    // Dessiner une ligne blanche épaisse
    renderer.DrawLine(0, 300, 800, 300, 3.0f, {255, 255, 255, 255});

    // Dessiner un rectangle jaune avec bordure rouge
    renderer.DrawRectOutlined(100, 100, 200, 150, {255, 255, 0, 200}, {255, 0, 0, 255}, 2.0f);

    // Activer le blending alpha pour effets de transparence
    renderer.SetBlendMode(nkentseu::NkBlendMode::Alpha);

    // Dessiner un point semi-transparent
    renderer.DrawPoint(400, 300, 20.0f, {255, 255, 255, 128});

    // Récupérer les pixels pour affichage ou sauvegarde
    const auto& fb = renderer.GetFramebuffer();
    // fb.pixels contient width*height*4 octets en format RGBA
}

// -----------------------------------------------------------------------------
// Exemple 2 : Utilisation avec framebuffer externe (ex: texture partagée)
// -----------------------------------------------------------------------------
void Example_ExternalFramebuffer() {
    // Buffer externe alloué ailleurs (ex: texture OpenGL, buffer partagé)
    uint8_t* externalPixels = new uint8_t[1024 * 768 * 4];

    // Créer un framebuffer wrapper autour du buffer externe
    nkentseu::NkFramebuffer fb(externalPixels, 1024, 768, 1024 * 4);

    // Créer le renderer avec ce framebuffer externe
    nkentseu::NkSoftwareRenderer renderer(fb);

    // Utiliser normalement
    renderer.Clear({30, 30, 60, 255});
    renderer.DrawRect(50, 50, 300, 200, {100, 200, 255, 255});

    // Les pixels sont écrits directement dans externalPixels
    // Ne pas oublier de libérer externalPixels après usage
    delete[] externalPixels;
}

// -----------------------------------------------------------------------------
// Exemple 3 : Animation simple avec boucle de rendu
// -----------------------------------------------------------------------------
void Example_SimpleAnimation() {
    nkentseu::NkSoftwareRenderer renderer(640, 480);
    float time = 0.0f;

    while (true) { // Boucle principale de l'application
        // Effacer avec dégradé animé
        uint8_t bg = static_cast<uint8_t>(128 + 127 * sinf(time));
        renderer.Clear({bg, bg, bg + 20, 255});

        // Dessiner un cercle approximatif avec des points
        float cx = 320 + 100 * cosf(time * 2.0f);
        float cy = 240 + 50 * sinf(time * 1.5f);
        for (int i = 0; i < 64; ++i) {
            float angle = (i / 64.0f) * 6.28318f;
            float px = cx + 40 * cosf(angle);
            float py = cy + 40 * sinf(angle);
            uint8_t r = static_cast<uint8_t>(128 + 127 * cosf(angle + time));
            uint8_t g = static_cast<uint8_t>(128 + 127 * sinf(angle + time));
            renderer.DrawPoint(px, py, 4.0f, {r, g, 255, 255});
        }

        // Dessiner un triangle tournant
        float triAngle = time * 1.5f;
        nkentseu::NkVertex2D tv0(320 + 50 * cosf(triAngle), 240 + 50 * sinf(triAngle), 255, 100, 100);
        nkentseu::NkVertex2D tv1(320 + 50 * cosf(triAngle + 2.094f), 240 + 50 * sinf(triAngle + 2.094f), 100, 255, 100);
        nkentseu::NkVertex2D tv2(320 + 50 * cosf(triAngle + 4.188f), 240 + 50 * sinf(triAngle + 4.188f), 100, 100, 255);
        renderer.DrawTriangle(tv0, tv1, tv2);

        // Incrémenter le temps
        time += 0.016f; // ~60 FPS

        // Ici : présenter le framebuffer à l'écran via votre backend windowing
        // renderer.PresentToSurface(yourSurfaceDesc);

        // Break condition pour l'exemple
        if (time > 10.0f) break;
    }
}

// -----------------------------------------------------------------------------
// Exemple 4 : Blending modes démo
// -----------------------------------------------------------------------------
void Example_BlendingModes() {
    nkentseu::NkSoftwareRenderer renderer(400, 300);

    // Fond blanc pour bien voir les blending
    renderer.Clear({255, 255, 255, 255});

    // Rectangle de base (couleur source)
    renderer.DrawRect(50, 50, 100, 100, {255, 0, 0, 200}); // Rouge semi-transparent

    // Mode Alpha : superposition normale
    renderer.SetBlendMode(nkentseu::NkBlendMode::Alpha);
    renderer.DrawRect(100, 100, 100, 100, {0, 255, 0, 200}); // Vert sur rouge

    // Mode Additive : effet lumineux
    renderer.SetBlendMode(nkentseu::NkBlendMode::Additive);
    renderer.DrawRect(200, 50, 80, 80, {255, 255, 100, 150}); // Jaune additif

    // Mode Multiply : effet d'ombre
    renderer.SetBlendMode(nkentseu::NkBlendMode::Multiply);
    renderer.DrawRect(220, 150, 80, 80, {50, 50, 200, 255}); // Bleu multiplicatif

    // Retour au mode normal
    renderer.SetBlendMode(nkentseu::NkBlendMode::None);
}

// -----------------------------------------------------------------------------
// Exemple 5 : Intégration avec NkWindow (pseudo-code)
// -----------------------------------------------------------------------------
/*
void NkWindow_RenderLoop() {
    // Initialisation
    nkentseu::NkSoftwareRenderer renderer(1280, 720);
    nkentseu::NkWindow window;
    window.Create({.title = "Software Render", .width = 1280, .height = 720});

    while (window.IsOpen()) {
        // Poll events
        nkentseu::NkEvents().PollEvents();

        // Rendu logiciel
        renderer.Clear({20, 20, 40, 255});
        // ... dessin de vos primitives ...

        // Présentation : copier le framebuffer vers la surface window
        auto surface = window.GetSurfaceDesc();
        renderer.PresentToSurface(surface);

        // Swap buffers si nécessaire (selon backend)
        window.SwapBuffers();
    }
}
*/
// =============================================================================
// FIN DES EXEMPLES
// =============================================================================