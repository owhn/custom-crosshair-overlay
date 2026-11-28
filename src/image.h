// image.h - image RGBA minimale, chargement/sauvegarde BMP/PNG, générateur de crosshair
#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>

// Pixels stockés en 0xAARRGGBB (en mémoire : B,G,R,A), alpha NON prémultiplié.
struct Image {
    int w = 0, h = 0;
    std::vector<uint32_t> px;

    bool empty() const { return w <= 0 || h <= 0; }
    void create(int W, int H) { w = W; h = H; px.assign((size_t)W * H, 0); }
    uint32_t get(int x, int y) const { return px[(size_t)y * w + x]; }
    void set(int x, int y, uint32_t c) {
        if (x >= 0 && y >= 0 && x < w && y < h) px[(size_t)y * w + x] = c;
    }
};

constexpr int kMaxImageSize = 512;

// Langue des messages d'erreur (false = anglais, true = français), réglée par l'interface.
extern bool g_imageLangFr;

// .bmp : lecteur maison (24/32 bits, BI_RGB/BI_BITFIELDS), repli sur WIC sinon.
// Autres formats (.png, .gif, .ico, .jpg, .tif...) : WIC (intégré à Windows, 0 dépendance).
// BMP 24 bits : le magenta pur (255,0,255) est traité comme transparent.
bool ImageLoad(const std::wstring& path, Image& out, std::wstring* err = nullptr);

// Extension .png -> PNG via WIC ; sinon BMP 32 bits avec canal alpha (BITMAPV4HEADER).
bool ImageSave(const std::wstring& path, const Image& img, std::wstring* err = nullptr);

struct GenParams {
    int length = 6;      // longueur des branches
    int thickness = 2;   // épaisseur des branches / du point
    int gap = 3;         // écart entre le centre et les branches
    int outline = 1;     // épaisseur du contour (0 = aucun)
    bool dot = false;    // point central
    bool tstyle = false; // style T (pas de branche haute)
    uint32_t color = 0xFF00FF00;
    uint32_t outlineColor = 0xFF000000;
};

void GenerateCrosshair(const GenParams& p, Image& out);

// Agrandit/rogne la toile en gardant le contenu centré.
void ImageResizeCanvas(Image& img, int nw, int nh);
