// =============================================================================
// NkSoftwareRenderer.cpp
// Implémentation du moteur de rendu logiciel 2D
// =============================================================================

#include "NkSoftwareRenderer.h"
#include <cmath>
#include <algorithm>

namespace nkentseu {

    // ========================================================================
    // NkColorRGBA8 - Implémentation
    // ========================================================================

    NkColorRGBA8::NkColorRGBA8(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha)
        : r(red), g(green), b(blue), a(alpha) {
        // Constructeur : initialise les canaux RGBA
    }

    bool NkColorRGBA8::operator==(const NkColorRGBA8& other) const {
        // Comparaison d'égalité sur les 4 canaux
        return (r == other.r) && (g == other.g) && (b == other.b) && (a == other.a);
    }

    bool NkColorRGBA8::operator!=(const NkColorRGBA8& other) const {
        // Comparaison de différence
        return !(*this == other);
    }

    uint32_t NkColorRGBA8::ToU32() const {
        // Conversion en uint32 format 0xAABBGGRR (little-endian friendly)
        return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(b) << 16) | (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(r);
    }

    NkColorRGBA8 NkColorRGBA8::FromU32(uint32_t value) {
        // Reconstruction depuis uint32 format 0xAABBGGRR
        NkColorRGBA8 color;
        color.r = static_cast<uint8_t>(value & 0xFF);
        color.g = static_cast<uint8_t>((value >> 8) & 0xFF);
        color.b = static_cast<uint8_t>((value >> 16) & 0xFF);
        color.a = static_cast<uint8_t>((value >> 24) & 0xFF);
        return color;
    }

    NkColorRGBA8 NkColorRGBA8::Lerp(const NkColorRGBA8& a, const NkColorRGBA8& b, float t) {
        // Interpolation linéaire entre deux couleurs avec facteur t [0,1]
        NkColorRGBA8 result;
        result.r = static_cast<uint8_t>(a.r + (b.r - a.r) * t);
        result.g = static_cast<uint8_t>(a.g + (b.g - a.g) * t);
        result.b = static_cast<uint8_t>(a.b + (b.b - a.b) * t);
        result.a = static_cast<uint8_t>(a.a + (b.a - a.a) * t);
        return result;
    }

    // ========================================================================
    // NkVertex2D - Implémentation
    // ========================================================================

    NkVertex2D::NkVertex2D()
        : position(0.0f, 0.0f), color(), uv(0.0f, 0.0f), pointSize(1.0f), lineWidth(1.0f) {
        // Constructeur par défaut : vertex à l'origine, couleur opaque blanche
    }

    NkVertex2D::NkVertex2D(float x, float y, uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha)
        : position(x, y), color(red, green, blue, alpha), uv(0.0f, 0.0f), pointSize(1.0f), lineWidth(1.0f) {
        // Constructeur avec position et couleur
    }

    NkVertex2D::NkVertex2D(const math::NkVec2f& pos, const NkColorRGBA8& col)
        : position(pos), color(col), uv(0.0f, 0.0f), pointSize(1.0f), lineWidth(1.0f) {
        // Constructeur avec Vec2 et Color
    }

    // ========================================================================
    // NkFragment - Implémentation
    // ========================================================================

    NkFragment::NkFragment()
        : position(0.0f, 0.0f), color(), uv(0.0f, 0.0f), depth(0.0f), discard(false) {
        // Constructeur par défaut : fragment nul
    }

    NkFragment::NkFragment(float x, float y, const NkColorRGBA8& col)
        : position(x, y), color(col), uv(0.0f, 0.0f), depth(0.0f), discard(false) {
        // Constructeur avec position et couleur
    }

    // ========================================================================
    // NkFramebuffer - Implémentation
    // ========================================================================

    NkFramebuffer::NkFramebuffer()
        : pixels(nullptr), width(0), height(0), stride(0), ownsMemory(false) {
        // Constructeur par défaut : framebuffer invalide
    }

    NkFramebuffer::NkFramebuffer(uint32_t w, uint32_t h)
        : pixels(nullptr), width(0), height(0), stride(0), ownsMemory(false) {
        // Constructeur avec allocation interne
        Create(w, h);
    }

    NkFramebuffer::NkFramebuffer(uint8_t* externalPixels, uint32_t w, uint32_t h, uint32_t strideBytes)
        : pixels(externalPixels), width(w), height(h), stride(strideBytes), ownsMemory(false) {
        // Constructeur avec buffer externe : pas d'allocation, pas de copie
    }

    NkFramebuffer::~NkFramebuffer() {
        // Destructeur : libère la mémoire uniquement si on la possède
        Destroy();
    }

    NkFramebuffer::NkFramebuffer(NkFramebuffer&& other) noexcept
        : pixels(other.pixels), width(other.width), height(other.height), stride(other.stride), ownsMemory(other.ownsMemory) {
        // Move constructor : transfère la propriété
        other.pixels = nullptr;
        other.width = 0;
        other.height = 0;
        other.stride = 0;
        other.ownsMemory = false;
    }

    NkFramebuffer& NkFramebuffer::operator=(NkFramebuffer&& other) noexcept {
        // Move assignment : libère l'existant puis transfère
        if (this != &other) {
            Destroy();
            pixels = other.pixels;
            width = other.width;
            height = other.height;
            stride = other.stride;
            ownsMemory = other.ownsMemory;
            other.pixels = nullptr;
            other.width = 0;
            other.height = 0;
            other.stride = 0;
            other.ownsMemory = false;
        }
        return *this;
    }

    bool NkFramebuffer::Create(uint32_t w, uint32_t h) {
        // Allocation d'un nouveau buffer de pixels RGBA
        if (w == 0 || h == 0) return false;
        Destroy();
        width = w;
        height = h;
        stride = w * 4; // 4 octets par pixel RGBA
        pixels = new uint8_t[static_cast<size_t>(width) * height * 4];
        ownsMemory = true;
        return (pixels != nullptr);
    }

    void NkFramebuffer::Destroy() {
        // Libération de la mémoire si on la possède
        if (ownsMemory && pixels) {
            delete[] pixels;
        }
        pixels = nullptr;
        width = 0;
        height = 0;
        stride = 0;
        ownsMemory = false;
    }

    bool NkFramebuffer::IsValid() const {
        // Vérifie que le framebuffer est utilisable
        return (pixels != nullptr) && (width > 0) && (height > 0);
    }

    NkColorRGBA8* NkFramebuffer::GetPixelPtr(uint32_t x, uint32_t y) {
        // Retourne un pointeur vers le pixel (x,y) ou nullptr si hors limites
        if (x >= width || y >= height) return nullptr;
        size_t offset = static_cast<size_t>(y) * stride + x * 4;
        return reinterpret_cast<NkColorRGBA8*>(&pixels[offset]);
    }

    NkColorRGBA8 NkFramebuffer::GetPixel(uint32_t x, uint32_t y) const {
        // Retourne la couleur du pixel (x,y) ou noir si hors limites
        if (x >= width || y >= height) return {0, 0, 0, 255};
        size_t offset = static_cast<size_t>(y) * stride + x * 4;
        const uint8_t* p = &pixels[offset];
        return {p[0], p[1], p[2], p[3]};
    }

    void NkFramebuffer::Clear(const NkColorRGBA8& color) {
        // Remplissage de tout le framebuffer avec la couleur donnée
        if (!IsValid()) return;
        uint32_t pixelValue = color.ToU32();
        uint32_t* pixelPtr = reinterpret_cast<uint32_t*>(pixels);
        size_t pixelCount = static_cast<size_t>(width) * height;
        for (size_t i = 0; i < pixelCount; ++i) {
            pixelPtr[i] = pixelValue;
        }
    }

    void NkFramebuffer::ClearRect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const NkColorRGBA8& color) {
        // Remplissage d'une région rectangulaire
        if (!IsValid()) return;
        uint32_t xEnd = std::min(x + w, width);
        uint32_t yEnd = std::min(y + h, height);
        uint32_t pixelValue = color.ToU32();
        for (uint32_t yy = y; yy < yEnd; ++yy) {
            uint32_t* row = reinterpret_cast<uint32_t*>(&pixels[static_cast<size_t>(yy) * stride]);
            for (uint32_t xx = x; xx < xEnd; ++xx) {
                row[xx] = pixelValue;
            }
        }
    }

    void NkFramebuffer::BlitTo(NkFramebuffer& target) const {
        // Copie du contenu vers un autre framebuffer avec redimensionnement si besoin
        if (!IsValid() || !target.IsValid()) return;
        uint32_t copyW = std::min(width, target.width);
        uint32_t copyH = std::min(height, target.height);
        for (uint32_t y = 0; y < copyH; ++y) {
            const uint8_t* srcRow = &pixels[static_cast<size_t>(y) * stride];
            uint8_t* dstRow = &target.pixels[static_cast<size_t>(y) * target.stride];
            std::memcpy(dstRow, srcRow, static_cast<size_t>(copyW) * 4);
        }
    }

    // ========================================================================
    // NkRasterizer - Implémentation
    // ========================================================================

    NkRasterizer::NkRasterizer(NkFramebuffer& target)
        : mTarget(&target), mBlendMode(NkBlendMode::None), mAlphaTestEnabled(false), mAlphaThreshold(1) {
        // Constructeur : lie le rasterizer au framebuffer cible
    }

    void NkRasterizer::SetTarget(NkFramebuffer& target) {
        // Change le framebuffer cible pour le rendu
        mTarget = &target;
    }

    NkFramebuffer& NkRasterizer::GetTarget() const {
        // Retourne le framebuffer cible actuel
        return *mTarget;
    }

    void NkRasterizer::SetBlendMode(NkBlendMode mode) {
        // Définit le mode de blending pour les prochains dessins
        if (static_cast<uint8_t>(mode) < static_cast<uint8_t>(NkBlendMode::Count)) {
            mBlendMode = mode;
        }
    }

    NkBlendMode NkRasterizer::GetBlendMode() const {
        // Retourne le mode de blending actif
        return mBlendMode;
    }

    void NkRasterizer::SetAlphaTest(bool enabled, uint8_t threshold) {
        // Active/désactive le test d'alpha avec seuil de discard
        mAlphaTestEnabled = enabled;
        mAlphaThreshold = threshold;
    }

    void NkRasterizer::DrawPixel(int32_t x, int32_t y, const NkColorRGBA8& color) {
        // Dessine un pixel unique avec blending appliqué
        if (!mTarget->IsValid()) return;
        if (x < 0 || static_cast<uint32_t>(x) >= mTarget->width) return;
        if (y < 0 || static_cast<uint32_t>(y) >= mTarget->height) return;
        if (mAlphaTestEnabled && color.a < mAlphaThreshold) return;
        NkColorRGBA8* destPixel = mTarget->GetPixelPtr(static_cast<uint32_t>(x), static_cast<uint32_t>(y));
        if (destPixel) {
            BlendPixel(*destPixel, color, mBlendMode);
        }
    }

    void NkRasterizer::DrawPoint(float x, float y, float size, const NkColorRGBA8& color) {
        // Dessine un point carré centré sur (x,y) avec la taille donnée
        if (size <= 0.0f) return;
        int32_t half = static_cast<int32_t>(size * 0.5f);
        int32_t x0 = static_cast<int32_t>(x) - half;
        int32_t y0 = static_cast<int32_t>(y) - half;
        int32_t x1 = static_cast<int32_t>(x) + half;
        int32_t y1 = static_cast<int32_t>(y) + half;
        for (int32_t py = y0; py <= y1; ++py) {
            for (int32_t px = x0; px <= x1; ++px) {
                DrawPixel(px, py, color);
            }
        }
    }

    void NkRasterizer::DrawLineBresenham(int32_t x0, int32_t y0, int32_t x1, int32_t y1, const NkColorRGBA8& color) {
        // Algorithme de Bresenham pour ligne 1 pixel d'épaisseur
        int32_t dx = std::abs(x1 - x0);
        int32_t dy = std::abs(y1 - y0);
        int32_t sx = (x0 < x1) ? 1 : -1;
        int32_t sy = (y0 < y1) ? 1 : -1;
        int32_t err = dx - dy;
        while (true) {
            DrawPixel(x0, y0, color);
            if (x0 == x1 && y0 == y1) break;
            int32_t e2 = 2 * err;
            if (e2 > -dy) { err -= dy; x0 += sx; }
            if (e2 < dx) { err += dx; y0 += sy; }
        }
    }

    void NkRasterizer::DrawThickLineBresenham(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t thickness, const NkColorRGBA8& color) {
        // Ligne épaisse : multiple lignes Bresenham décalées perpendiculairement
        if (thickness <= 1) {
            DrawLineBresenham(x0, y0, x1, y1, color);
            return;
        }
        int32_t dx = x1 - x0;
        int32_t dy = y1 - y0;
        float length = std::sqrt(static_cast<float>(dx * dx + dy * dy));
        if (length < 0.001f) {
            DrawPoint(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(thickness), color);
            return;
        }
        float nx = -static_cast<float>(dy) / length;
        float ny = static_cast<float>(dx) / length;
        int32_t half = thickness / 2;
        for (int32_t i = -half; i <= half; ++i) {
            int32_t ox = static_cast<int32_t>(nx * static_cast<float>(i));
            int32_t oy = static_cast<int32_t>(ny * static_cast<float>(i));
            DrawLineBresenham(x0 + ox, y0 + oy, x1 + ox, y1 + oy, color);
        }
    }

    void NkRasterizer::DrawLine(float x0, float y0, float x1, float y1, float thickness, const NkColorRGBA8& color) {
        // Interface publique : dessine une ligne avec épaisseur flottante
        if (!mTarget->IsValid()) return;
        int32_t ix0 = static_cast<int32_t>(x0 + 0.5f);
        int32_t iy0 = static_cast<int32_t>(y0 + 0.5f);
        int32_t ix1 = static_cast<int32_t>(x1 + 0.5f);
        int32_t iy1 = static_cast<int32_t>(y1 + 0.5f);
        int32_t ithick = static_cast<int32_t>(thickness + 0.5f);
        DrawThickLineBresenham(ix0, iy0, ix1, iy1, ithick, color);
    }

    float NkRasterizer::Clamp(float value, float minVal, float maxVal) {
        // Clamp float dans [minVal, maxVal]
        if (value < minVal) return minVal;
        if (value > maxVal) return maxVal;
        return value;
    }

    int32_t NkRasterizer::ClampInt(int32_t value, int32_t minVal, int32_t maxVal) {
        // Clamp int dans [minVal, maxVal]
        if (value < minVal) return minVal;
        if (value > maxVal) return maxVal;
        return value;
    }

    NkColorRGBA8 NkRasterizer::InterpolateColor(float x, float y, const NkVertex2D& v0, const NkVertex2D& v1, const NkVertex2D& v2) {
        // Interpolation barycentrique de couleur pour un point (x,y) dans le triangle
        float x0 = v0.position.x; float y0 = v0.position.y;
        float x1 = v1.position.x; float y1 = v1.position.y;
        float x2 = v2.position.x; float y2 = v2.position.y;
        float denom = ((y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2));
        if (std::abs(denom) < 0.0001f) return v0.color;
        float a = ((y1 - y2) * (x - x2) + (x2 - x1) * (y - y2)) / denom;
        float b = ((y2 - y0) * (x - x2) + (x0 - x2) * (y - y2)) / denom;
        float c = 1.0f - a - b;
        float r = Clamp(a * v0.color.r + b * v1.color.r + c * v2.color.r, 0.0f, 255.0f);
        float g = Clamp(a * v0.color.g + b * v1.color.g + c * v2.color.g, 0.0f, 255.0f);
        float bch = Clamp(a * v0.color.b + b * v1.color.b + c * v2.color.b, 0.0f, 255.0f);
        float ach = Clamp(a * v0.color.a + b * v1.color.a + c * v2.color.a, 0.0f, 255.0f);
        return {static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(bch), static_cast<uint8_t>(ach)};
    }

    void NkRasterizer::RasterizeTriangleScanline(const NkVertex2D& v0, const NkVertex2D& v1, const NkVertex2D& v2) {
        // Rasterization scanline avec interpolation barycentrique de couleur
        const NkVertex2D* verts[3] = {&v0, &v1, &v2};
        int32_t minY = static_cast<int32_t>(std::min({v0.position.y, v1.position.y, v2.position.y}));
        int32_t maxY = static_cast<int32_t>(std::max({v0.position.y, v1.position.y, v2.position.y}));
        minY = ClampInt(minY, 0, static_cast<int32_t>(mTarget->height) - 1);
        maxY = ClampInt(maxY, 0, static_cast<int32_t>(mTarget->height) - 1);
        for (int32_t y = minY; y <= maxY; ++y) {
            float scanline[2] = {static_cast<float>(mTarget->width), -1.0f};
            for (int i = 0; i < 3; ++i) {
                int j = (i + 1) % 3;
                float y0 = verts[i]->position.y;
                float y1 = verts[j]->position.y;
                if ((y0 <= static_cast<float>(y) && static_cast<float>(y) < y1) || (y1 <= static_cast<float>(y) && static_cast<float>(y) < y0)) {
                    float t = (static_cast<float>(y) - y0) / (y1 - y0);
                    float x = verts[i]->position.x + t * (verts[j]->position.x - verts[i]->position.x);
                    if (x < scanline[0]) scanline[0] = x;
                    if (x > scanline[1]) scanline[1] = x;
                }
            }
            if (scanline[0] > scanline[1]) continue;
            int32_t xStart = ClampInt(static_cast<int32_t>(scanline[0] + 0.5f), 0, static_cast<int32_t>(mTarget->width) - 1);
            int32_t xEnd = ClampInt(static_cast<int32_t>(scanline[1] + 0.5f), 0, static_cast<int32_t>(mTarget->width) - 1);
            for (int32_t x = xStart; x <= xEnd; ++x) {
                NkColorRGBA8 fragColor = InterpolateColor(static_cast<float>(x), static_cast<float>(y), v0, v1, v2);
                if (mAlphaTestEnabled && fragColor.a < mAlphaThreshold) continue;
                DrawPixel(x, y, fragColor);
            }
        }
    }

    void NkRasterizer::DrawTriangle(const NkVertex2D& v0, const NkVertex2D& v1, const NkVertex2D& v2) {
        // Dessine un triangle rempli avec interpolation de couleur
        if (!mTarget->IsValid()) return;
        RasterizeTriangleScanline(v0, v1, v2);
    }

    void NkRasterizer::DrawQuad(const NkVertex2D& v0, const NkVertex2D& v1, const NkVertex2D& v2, const NkVertex2D& v3) {
        // Dessine un quad comme deux triangles : (0,1,2) et (0,2,3)
        DrawTriangle(v0, v1, v2);
        DrawTriangle(v0, v2, v3);
    }

    void NkRasterizer::DrawRect(float x, float y, float w, float h, const NkColorRGBA8& color) {
        // Dessine un rectangle rempli simple
        if (!mTarget->IsValid()) return;
        int32_t x0 = ClampInt(static_cast<int32_t>(x + 0.5f), 0, static_cast<int32_t>(mTarget->width));
        int32_t y0 = ClampInt(static_cast<int32_t>(y + 0.5f), 0, static_cast<int32_t>(mTarget->height));
        int32_t x1 = ClampInt(static_cast<int32_t>(x + w + 0.5f), 0, static_cast<int32_t>(mTarget->width));
        int32_t y1 = ClampInt(static_cast<int32_t>(y + h + 0.5f), 0, static_cast<int32_t>(mTarget->height));
        for (int32_t yy = y0; yy < y1; ++yy) {
            for (int32_t xx = x0; xx < x1; ++xx) {
                DrawPixel(xx, yy, color);
            }
        }
    }

    void NkRasterizer::DrawRectOutlined(float x, float y, float w, float h, const NkColorRGBA8& fill, const NkColorRGBA8& outline, float outlineWidth) {
        // Dessine un rectangle avec remplissage et bordure
        DrawRect(x, y, w, h, fill);
        DrawLine(x, y, x + w, y, outlineWidth, outline);
        DrawLine(x + w, y, x + w, y + h, outlineWidth, outline);
        DrawLine(x + w, y + h, x, y + h, outlineWidth, outline);
        DrawLine(x, y + h, x, y, outlineWidth, outline);
    }

    void NkRasterizer::BlendPixel(NkColorRGBA8& dest, const NkColorRGBA8& src, NkBlendMode mode) {
        // Applique le mode de blending sur le pixel destination
        if (src.a == 0) return;
        if (mode == NkBlendMode::None) {
            dest = src;
            return;
        }
        float srcA = static_cast<float>(src.a) / 255.0f;
        float destA = static_cast<float>(dest.a) / 255.0f;
        if (mode == NkBlendMode::Alpha) {
            float invA = 1.0f - srcA;
            dest.r = static_cast<uint8_t>(src.r * srcA + dest.r * invA);
            dest.g = static_cast<uint8_t>(src.g * srcA + dest.g * invA);
            dest.b = static_cast<uint8_t>(src.b * srcA + dest.b * invA);
            dest.a = static_cast<uint8_t>(std::min(255.0f, src.a + dest.a * invA));
        }
        else if (mode == NkBlendMode::Additive) {
            dest.r = static_cast<uint8_t>(std::min(255, static_cast<int32_t>(dest.r) + src.r));
            dest.g = static_cast<uint8_t>(std::min(255, static_cast<int32_t>(dest.g) + src.g));
            dest.b = static_cast<uint8_t>(std::min(255, static_cast<int32_t>(dest.b) + src.b));
            dest.a = static_cast<uint8_t>(std::min(255, static_cast<int32_t>(dest.a) + src.a));
        }
        else if (mode == NkBlendMode::Multiply) {
            dest.r = static_cast<uint8_t>((static_cast<uint16_t>(dest.r) * src.r) / 255);
            dest.g = static_cast<uint8_t>((static_cast<uint16_t>(dest.g) * src.g) / 255);
            dest.b = static_cast<uint8_t>((static_cast<uint16_t>(dest.b) * src.b) / 255);
            dest.a = static_cast<uint8_t>(std::min(255, static_cast<int32_t>(dest.a) + src.a));
        }
        else if (mode == NkBlendMode::Screen) {
            dest.r = static_cast<uint8_t>(255 - ((255 - dest.r) * (255 - src.r) / 255));
            dest.g = static_cast<uint8_t>(255 - ((255 - dest.g) * (255 - src.g) / 255));
            dest.b = static_cast<uint8_t>(255 - ((255 - dest.b) * (255 - src.b) / 255));
            dest.a = static_cast<uint8_t>(std::min(255, static_cast<int32_t>(dest.a) + src.a));
        }
    }

    NkColorRGBA8 NkRasterizer::ShadeFragment(const NkFragment& frag) {
        // Fonction de shading par défaut : retourne la couleur du fragment
        return frag.color;
    }

    // ========================================================================
    // NkSoftwareRenderer - Implémentation
    // ========================================================================

    NkSoftwareRenderer::NkSoftwareRenderer(uint32_t width, uint32_t height)
        : mFramebuffer(width, height), mRasterizer(mFramebuffer), mOwnsFramebuffer(true) {
        // Constructeur avec framebuffer interne alloué
    }

    NkSoftwareRenderer::NkSoftwareRenderer(NkFramebuffer& externalBuffer)
        : mFramebuffer(externalBuffer), mRasterizer(mFramebuffer), mOwnsFramebuffer(false) {
        // Constructeur avec framebuffer externe : pas de copie, pas de ownership
    }

    NkSoftwareRenderer::~NkSoftwareRenderer() {
        // Destructeur : rien de spécial, le framebuffer gère sa mémoire
    }

    NkFramebuffer& NkSoftwareRenderer::GetFramebuffer() {
        // Retourne le framebuffer de rendu en écriture
        return mFramebuffer;
    }

    const NkFramebuffer& NkSoftwareRenderer::GetFramebuffer() const {
        // Retourne le framebuffer en lecture seule
        return mFramebuffer;
    }

    NkRasterizer& NkSoftwareRenderer::GetRasterizer() {
        // Retourne le rasterizer pour dessin de primitives avancées
        return mRasterizer;
    }

    void NkSoftwareRenderer::Clear(const NkColorRGBA8& color) {
        // Efface tout le framebuffer avec la couleur donnée
        mFramebuffer.Clear(color);
    }

    void NkSoftwareRenderer::SetBlendMode(NkBlendMode mode) {
        // Définit le mode de blending pour toutes les opérations suivantes
        mRasterizer.SetBlendMode(mode);
    }

    void NkSoftwareRenderer::SetAlphaTest(bool enabled, uint8_t threshold) {
        // Active/désactive le test d'alpha avec seuil optionnel
        mRasterizer.SetAlphaTest(enabled, threshold);
    }

    void NkSoftwareRenderer::DrawPixel(int32_t x, int32_t y, const NkColorRGBA8& color) {
        // Dessine un pixel via le rasterizer
        mRasterizer.DrawPixel(x, y, color);
    }

    void NkSoftwareRenderer::DrawPoint(float x, float y, float size, const NkColorRGBA8& color) {
        // Dessine un point de taille donnée
        mRasterizer.DrawPoint(x, y, size, color);
    }

    void NkSoftwareRenderer::DrawLine(float x0, float y0, float x1, float y1, float thickness, const NkColorRGBA8& color) {
        // Dessine une ligne avec épaisseur
        mRasterizer.DrawLine(x0, y0, x1, y1, thickness, color);
    }

    void NkSoftwareRenderer::DrawTriangle(const NkVertex2D& v0, const NkVertex2D& v1, const NkVertex2D& v2) {
        // Dessine un triangle avec interpolation de couleur
        mRasterizer.DrawTriangle(v0, v1, v2);
    }

    void NkSoftwareRenderer::DrawQuad(const NkVertex2D& v0, const NkVertex2D& v1, const NkVertex2D& v2, const NkVertex2D& v3) {
        // Dessine un quad (rectangle texturable)
        mRasterizer.DrawQuad(v0, v1, v2, v3);
    }

    void NkSoftwareRenderer::DrawRect(float x, float y, float w, float h, const NkColorRGBA8& color) {
        // Dessine un rectangle rempli simple
        mRasterizer.DrawRect(x, y, w, h, color);
    }

    void NkSoftwareRenderer::DrawRectOutlined(float x, float y, float w, float h, const NkColorRGBA8& fill, const NkColorRGBA8& outline, float outlineWidth) {
        // Dessine un rectangle avec bordure
        mRasterizer.DrawRectOutlined(x, y, w, h, fill, outline, outlineWidth);
    }

    void NkSoftwareRenderer::PresentToSurface(NkSurfaceDesc& surface) const {
        // Copie le framebuffer vers une surface système pour affichage
        if (!mFramebuffer.IsValid()) return;
        if (!surface.IsValid()) return;
        uint32_t copyW = std::min(mFramebuffer.width, surface.width);
        uint32_t copyH = std::min(mFramebuffer.height, surface.height);
        uint8_t* destPixels = nullptr;
    #if defined(NKENTSEU_PLATFORM_WINDOWS)
        if (surface.hwnd) {
            HDC hdc = GetDC(surface.hwnd);
            if (hdc) {
                // Ici : utiliser SetDIBitsToDevice ou BitBlt pour copier les pixels
                // Exemple simplifié : boucle pixel par pixel (lent mais portable)
                for (uint32_t y = 0; y < copyH; ++y) {
                    const uint8_t* srcRow = &mFramebuffer.pixels[y * mFramebuffer.stride];
                    for (uint32_t x = 0; x < copyW; ++x) {
                        uint32_t srcOffset = x * 4;
                        uint8_t b = srcRow[srcOffset + 0];
                        uint8_t g = srcRow[srcOffset + 1];
                        uint8_t r = srcRow[srcOffset + 2];
                        // Écrire dans le DC via SetPixel ou buffer intermédiaire
                        // SetPixel(hdc, x, y, RGB(r,g,b)); // Lent, à remplacer par buffer
                    }
                }
                ReleaseDC(surface.hwnd, hdc);
            }
        }
    #elif defined(NKENTSEU_PLATFORM_MACOS) || defined(NKENTSEU_PLATFORM_IOS)
        // Metal : copier dans MTLTexture ou CAMetalLayer via CPU buffer
        // À implémenter selon le backend Metal
    #elif defined(NKENTSEU_WINDOWING_XLIB) || defined(NKENTSEU_WINDOWING_XCB)
        // X11 : utiliser XPutImage pour copier le buffer
        // À implémenter selon le backend X11
    #else
        // Fallback générique : rien faire ou logger un warning
    #endif
        // Note : cette fonction est un placeholder - l'implémentation réelle
        // dépend du backend windowing/graphique utilisé par votre application.
    }

    bool NkSoftwareRenderer::Resize(uint32_t newWidth, uint32_t newHeight) {
        // Redimensionne le framebuffer interne (perte du contenu précédent)
        if (!mOwnsFramebuffer) return false;
        return mFramebuffer.Create(newWidth, newHeight);
    }

    math::NkVec2u NkSoftwareRenderer::GetSize() const {
        // Retourne les dimensions actuelles du framebuffer
        return {mFramebuffer.width, mFramebuffer.height};
    }

} // namespace nkentseu