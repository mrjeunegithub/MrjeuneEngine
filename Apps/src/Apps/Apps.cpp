#include "NKWindow/Core/NkMain.h"
#include "NKWindow/NkWindow.h"
#include "NKPlatform/NkPlatformDetect.h"
#include "NKLogger/NkLog.h"
#include "NKMath/NKMath.h"

#if defined(NKENTSEU_PLATFORM_WINDOWS)
    #include <windows.h>
#endif

using namespace nkentseu;
using namespace math;

struct Framebuffer {
    private:
        NkVector<uint8> pixels;
        NkVec2u size;
        uint32 stride = 0;

        #if defined(NKENTSEU_PLATFORM_WINDOWS)
            HWND hwnd      = nullptr;  // HWND
            HDC hdc       = nullptr;  // HDC
            HBITMAP dibBitmap = nullptr;  // HBITMAP DIBSection
            HDC dibDC     = nullptr;  // HDC mémoire
            void* dibBits   = nullptr;  // Pointeur pixels DIB
        #endif

        bool InitBackend(NkWindow& window) {
            #if defined(NKENTSEU_PLATFORM_WINDOWS)
                this->hwnd = window.GetSurfaceDesc().hwnd;
                // this->hwnd  = static_cast<HWND>(window.GetSurfaceDesc().hwnd);
                this->hdc  = GetDC(this->hwnd);

                BITMAPINFO bmi = {};
                bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
                bmi.bmiHeader.biWidth       = (LONG)size.width;
                bmi.bmiHeader.biHeight      = -(LONG)size.height; // top-down
                bmi.bmiHeader.biPlanes      = 1;
                bmi.bmiHeader.biBitCount    = 32;
                bmi.bmiHeader.biCompression = BI_RGB;

                void* bits = nullptr;
                this->dibBitmap = CreateDIBSection(static_cast<HDC>(this->hdc), &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
                if (!this->dibBitmap) { 
                    logger.Error("CreateDIBSection failed"); 
                    return false; 
                }

                this->dibBits = bits;
                this->dibDC   = CreateCompatibleDC(static_cast<HDC>(this->hdc));
                SelectObject(static_cast<HDC>(this->dibDC), static_cast<HBITMAP>(this->dibBitmap));
                return true;
            #else
                return false;
            #endif
        }

        void CloseBackend() {
            #if defined(NKENTSEU_PLATFORM_WINDOWS)
                if (this->dibDC) { 
                    DeleteDC(static_cast<HDC>(this->dibDC));
                    this->dibDC = nullptr;
                }

                if (this->dibBitmap) { 
                    DeleteObject(static_cast<HBITMAP>(this->dibBitmap)); 
                    this->dibBitmap = nullptr;
                }

                if (this->hdc && this->hwnd) {
                    ReleaseDC(static_cast<HWND>(this->hwnd), static_cast<HDC>(this->hdc));
                    this->hdc = nullptr;
                }
            #endif
        }

    public:
        Framebuffer(NkWindow& window) : size(window.GetSize()) {
            if (!IsValide()) return;
            stride = size.width * 4u;

            pixels.Reserve(size.width * size.height * 4);

            InitBackend(window);
        }

        ~Framebuffer() {
            CloseBackend();
        }

        bool Resize(uint32 w, uint32 h, NkWindow& window) {
            if (w == 0 || h == 0) return true;
            
            CloseBackend();

            stride = w * 4u;
            size.width = w;
            size.height = h;

            const usize pixelCount = static_cast<usize>(stride) * static_cast<usize>(h);
            pixels.Assign(static_cast<uint8>(0), static_cast<NkVector<uint8>::SizeType>(pixelCount));

            if (!InitBackend(window)) {
                return false;
            }
            return true;
        }

        bool IsValide() {
            if (size.width <= 0 || size.height <= 0) return false;
            return true;
        }

        uint8*       RowPtr(uint32 y)       { return pixels.Data() + y * stride; }
        const uint8* RowPtr(uint32 y) const { return pixels.Data() + y * stride; }

        void SetPixel(int x, int y, const NkColor& color) {
            if (x < 0 || x >= size.width || y < 0 || y >= size.height) return;

            uint8* p = RowPtr(y) + x * 4u;

            p[0] = color.r;
            p[1] = color.g;
            p[2] = color.b;
            p[3] = color.a;
        }

        NkColor GetPixel(int x, int y) {
            if (x < 0 || x >= size.width || y < 0 || y >= size.height) return NkColor::Transparent();

            uint8* p = RowPtr(y) + x * 4u;
            return NkColor(p[0], p[1], p[2], p[3]);
        }

        void Clear(const NkColor& color) {
            for (usize i = 0; i < pixels.Size(); i += 4) {
                pixels[i + 0] = color.r;
                pixels[i + 1] = color.g;
                pixels[i + 2] = color.b;
                pixels[i + 3] = color.a;
            }
        }

        void Present() {
            #if defined(NKENTSEU_PLATFORM_WINDOWS)
                if (this->dibBits && this->dibDC && this->hdc) {
                    memcpy(this->dibBits, pixels.Data(), pixels.Size());
                    BitBlt(static_cast<HDC>(this->hdc), 0, 0, (int)size.width, (int)size.height, static_cast<HDC>(this->dibDC), 0, 0, SRCCOPY);
                }
            #endif
        }

        void DrawCircleNaive(int xc, int yc, int r, NkColor color) { 
            for (float theta = 0; theta < 2 * NK_PI_F ; theta += 0.01) { 
                int x = xc + r * cos(theta); 
                int y = yc + r * sin(theta); 
                SetPixel(x, y, color);
            }
        } 

       /*  void DrawLineNaive(float x0, float y0, float x1, float y1, NkColor color) { 
            float m = (y1 - y0) / (x1 - x0);  // Calcul de la pente 
            float b = y0 - m * x0;             
            for (int x = round(x0); x <= round(x1); x++) { 
                float y = m * x + b;           
                int y_pixel = round(y);        
                SetPixel(x, y_pixel, color); 
            } 
        } */

        void DrawLineBresenham(int x0, int y0, int x1, int y1, NkColor color) { 
            int dx = abs(x1 - x0); 
            int dy = abs(y1 - y0); 
            int sx = (x0 < x1) ? 1 : -1;  // Direction en x 
            int sy = (y0 < y1) ? 1 : -1;  // Direction en y 
            // Variable de décision 
            int err = dx - dy; 
            while (true) { 
                SetPixel(x0, y0, color);
                if (x0 == x1 && y0 == y1) break; 
                int e2 = 2 * err; 
                // Décision pour x 
                if (e2 > -dy) { 
                    err -= dy; 
                    x0 += sx; 
                } 
                // Décision pour y 
                if (e2 < dx) { 
                    err += dx; 
                    y0 += sy; 
                } 
            } 
        } 

        void RemplirCercle(int xc, int yc, int r, NkColor color){
        
            for (float theta = 0; theta < 2 * NK_PI_F ; theta += 0.01) { 
                int x = xc - r * cos(theta); 
                int y = yc - r * sin(theta); 
                SetPixel(x, y, color);
                DrawLineBresenham(xc, yc, x, y, color);

            }
            
        }
        void DrawTriangleNaive(const NkVec2f& v0, const NkVec2f& v1, const NkVec2f& v2, NkColor color, Framebuffer& fb) { 
            // Calculer le bounding box 
            int minX = NkMin({v0.x, v1.x, v2.x}); 
            int maxX = NkMax({v0.x, v1.x, v2.x}); 
            int minY = NkMin({v0.y, v1.y, v2.y}); 
            int maxY = NkMax({v0.y, v1.y, v2.y}); 
            // Pour chaque pixel dans le bounding box 
            for (int y = minY; y <= maxY; y++) { 
                for (int x = minX; x <= maxX; x++) { 
                    NkVec2f p(x + 0.5f, y + 0.5f);  // Centre du pixel
                    if (IsPointInTriangle(p, v0, v1, v2)) { 
                        fb.SetPixel(x, y, color);  
                    } 
                } 
            } 
        
        }

        float EdgeFunction(const NkVec2f& a, const NkVec2f& b, const NkVec2f& c)
        {
            return (c.x - a.x) * (b.y - a.y) - (c.y - a.y) * (b.x - a.x);
        }

        bool IsPointInTriangle(const NkVec2f& p,
                            const NkVec2f& v0,
                            const NkVec2f& v1,
                            const NkVec2f& v2)
        {
            float w0 = EdgeFunction(v1, v2, p);
            float w1 = EdgeFunction(v2, v0, p);
            float w2 = EdgeFunction(v0, v1, p);

            return (w0 >= 0 && w1 >= 0 && w2 >= 0) ||
                (w0 <= 0 && w1 <= 0 && w2 <= 0);
        }
};

// =============================================================================
// Point d'entrée — nkmain (appelé par NkMetalEntryPoint.mm sur Apple,
//                           ou directement depuis main() sur Windows/Linux)
// =============================================================================
int nkmain(const NkEntryState& state) {
    // -------------------------------------------------------------------------
    // 2. Fenetre
    // -------------------------------------------------------------------------
    NkWindowConfig cfg;
    cfg.title       = "Trial-Apps";
    cfg.width       = 1280;
    cfg.height      = 720;
    cfg.centered    = true;
    cfg.resizable   = true;
    cfg.dropEnabled = true;

    bool resize;
    NkVec2u size(1280, 720);

    NkWindow window;
    if (!window.Create(cfg)) {
        logger.Error("[APPS] Window creation FAILED");
        return -2;
    }

    Framebuffer* fb = new Framebuffer(window);
    if (fb == nullptr) {
        return -3;
    }

    // -------------------------------------------------------------------------
    // 5. Boucle principale
    // -------------------------------------------------------------------------
    auto& eventSystem = NkEvents();

    bool running = true;
    float timeSeconds = 0.f;
    NkChrono chrono;
    NkElapsedTime elapsed;

    while (running) {
        NkElapsedTime e = chrono.Reset();

        // --- Pattern A : Dispatcher typA (OnEvent pour chaque event)
        while (NkEvent* event = eventSystem.PollEvent()) {
            if (auto wcl = event->As<NkWindowCloseEvent>()) {
                if (wcl->GetWindowId() == window.GetId()) { 
                    running = false;
                    break;
                }
            }

            if (auto wcl = event->As<NkWindowResizeEvent>()){
                resize = true;
                size.width = wcl->GetWidth();
                size.height = wcl->GetHeight();
            }

            if (auto wcl = event->As<NkWindowMaximizeEvent>()){
                resize = true;
                size = window.GetSize();
            }

            if (auto wcl = event->As<NkWindowMinimizeEvent>()){
                resize = true;
                size.width = 0;
                size.height = 0;
            }
        }

        if (!running) break;

        if (size.width == 0 || size.height == 0) continue;

        if (resize) {
            fb->Resize(size.width, size.height, window);
        }

        if (fb == nullptr) continue;
        fb->Clear(NkColor::Blue);
        fb->SetPixel(100, 100, NkColor::White());
        fb->RemplirCercle(300, 300, 50, NkColor::White());
        fb->DrawTriangleNaive(NkVec2f(400, 400), NkVec2f(500, 500), NkVec2f(600, 400), NkColor::White(), *fb);
        fb->Present();

        // --- Cap 60 fps ---
        elapsed = chrono.Elapsed();
        if (elapsed.milliseconds < 16)
            NkChrono::Sleep(16 - elapsed.milliseconds);
        else
            NkChrono::YieldThread();
    }

    delete fb;

    window.Close();

    return 0;
}