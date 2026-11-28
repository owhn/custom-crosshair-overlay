// image.cpp
#include "image.h"
#ifndef CH_NATIVE_TEST
#include <wincodec.h>
#endif
#include <algorithm>
#include <cstring>

namespace {

template <class T> struct CP {  // mini ComPtr
    T* p = nullptr;
    ~CP() { if (p) p->Release(); }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
};

void SetErr(std::wstring* err, const wchar_t* msg) { if (err) *err = msg; }

bool ReadWholeFile(const std::wstring& path, std::vector<uint8_t>& data) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    bool ok = GetFileSizeEx(f, &sz) && sz.QuadPart > 0 && sz.QuadPart < (64 << 20);
    if (ok) {
        data.resize((size_t)sz.QuadPart);
        DWORD rd = 0;
        ok = ReadFile(f, data.data(), (DWORD)data.size(), &rd, nullptr) && rd == data.size();
    }
    CloseHandle(f);
    return ok;
}

bool WriteWholeFile(const std::wstring& path, const void* data, size_t size) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    bool ok = WriteFile(f, data, (DWORD)size, &wr, nullptr) && wr == size;
    CloseHandle(f);
    return ok;
}

uint32_t Rd32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }

// Extrait un canal selon un masque arbitraire et le ramène sur 8 bits.
struct Chan {
    uint32_t mask = 0; int shift = 0; uint32_t maxv = 0;
    explicit Chan(uint32_t m = 0) : mask(m) {
        if (!m) return;
        while (!((m >> shift) & 1)) ++shift;
        maxv = m >> shift;
    }
    uint32_t get(uint32_t v) const {
        if (!mask) return 0;
        uint32_t c = (v & mask) >> shift;
        return maxv == 255 ? c : (c * 255 + maxv / 2) / maxv;
    }
};

bool LoadBmp(const std::wstring& path, Image& out) {
    std::vector<uint8_t> d;
    if (!ReadWholeFile(path, d) || d.size() < 54 || d[0] != 'B' || d[1] != 'M') return false;
    const uint32_t offBits = Rd32(&d[10]);
    const uint32_t hsz = Rd32(&d[14]);
    if (hsz < 40 || 14 + (size_t)hsz > d.size()) return false;  // en-têtes OS/2 -> WIC
    BITMAPINFOHEADER bi;
    memcpy(&bi, &d[14], sizeof(bi));
    const int W = bi.biWidth;
    const bool topDown = bi.biHeight < 0;
    const int H = topDown ? -bi.biHeight : bi.biHeight;
    const int bpp = bi.biBitCount;
    const DWORD comp = bi.biCompression;
    if (W <= 0 || H <= 0 || W > 4096 || H > 4096) return false;
    if (bpp != 24 && bpp != 32) return false;            // palettes -> WIC
    if (comp != BI_RGB && comp != BI_BITFIELDS && comp != 6 /*BI_ALPHABITFIELDS*/) return false;
    if (bpp == 24 && comp != BI_RGB) return false;

    uint32_t mr = 0x00FF0000, mg = 0x0000FF00, mb = 0x000000FF, ma = 0;
    if (comp == BI_RGB && bpp == 32) ma = 0xFF000000;  // alpha "officieux" souvent présent
    if (comp == BI_BITFIELDS || comp == 6) {
        const size_t m = (hsz >= 52) ? 14 + 40 : 14 + hsz;  // masques dans l'en-tête V2+ ou juste après
        if (m + 12 > d.size()) return false;
        mr = Rd32(&d[m]); mg = Rd32(&d[m + 4]); mb = Rd32(&d[m + 8]);
        if ((hsz >= 56 || comp == 6) && m + 16 <= d.size()) ma = Rd32(&d[m + 12]);
    }
    const Chan cr(mr), cg(mg), cb(mb), ca(ma);

    const size_t stride = (((size_t)W * bpp + 31) / 32) * 4;
    if ((size_t)offBits + stride * H > d.size()) return false;

    out.create(W, H);
    bool anyAlpha = false;
    for (int y = 0; y < H; ++y) {
        const uint8_t* row = &d[offBits + stride * (topDown ? y : (H - 1 - y))];
        for (int x = 0; x < W; ++x) {
            uint32_t r, g, b, a;
            if (bpp == 24) {
                b = row[x * 3]; g = row[x * 3 + 1]; r = row[x * 3 + 2]; a = 255;
            } else {
                const uint32_t v = Rd32(row + x * 4);
                r = cr.get(v); g = cg.get(v); b = cb.get(v);
                a = ma ? ca.get(v) : 255;
                if (a) anyAlpha = true;
            }
            out.px[(size_t)y * W + x] = (a << 24) | (r << 16) | (g << 8) | b;
        }
    }
    // 32 bits dont l'alpha est entièrement à 0 => fichier sans vrai alpha : opaque + clé magenta.
    if (bpp == 32 && ma && !anyAlpha)
        for (auto& p : out.px) p |= 0xFF000000;
    if (bpp == 24 || (bpp == 32 && (!ma || !anyAlpha)))
        for (auto& p : out.px)
            if ((p & 0x00FFFFFF) == 0x00FF00FF) p = 0;
    return true;
}

bool SaveBmp(const std::wstring& path, const Image& img) {
    const uint32_t hdr = 14 + sizeof(BITMAPV4HEADER);
    const uint32_t dataSize = (uint32_t)img.w * img.h * 4;
    std::vector<uint8_t> f(hdr + dataSize, 0);
    BITMAPFILEHEADER fh{};
    fh.bfType = 0x4D42;
    fh.bfSize = hdr + dataSize;
    fh.bfOffBits = hdr;
    memcpy(&f[0], &fh, 14);
    BITMAPV4HEADER v4{};
    v4.bV4Size = sizeof(BITMAPV4HEADER);
    v4.bV4Width = img.w;
    v4.bV4Height = img.h;  // bottom-up : compatibilité maximale
    v4.bV4Planes = 1;
    v4.bV4BitCount = 32;
    v4.bV4V4Compression = BI_BITFIELDS;
    v4.bV4SizeImage = dataSize;
    v4.bV4XPelsPerMeter = v4.bV4YPelsPerMeter = 2835;
    v4.bV4RedMask = 0x00FF0000;
    v4.bV4GreenMask = 0x0000FF00;
    v4.bV4BlueMask = 0x000000FF;
    v4.bV4AlphaMask = 0xFF000000;
    v4.bV4CSType = 0x57696E20;  // LCS_WINDOWS_COLOR_SPACE ('Win ')
    memcpy(&f[14], &v4, sizeof(v4));
    uint8_t* dst = &f[hdr];
    for (int y = 0; y < img.h; ++y)
        memcpy(dst + (size_t)(img.h - 1 - y) * img.w * 4, &img.px[(size_t)y * img.w], (size_t)img.w * 4);
    return WriteWholeFile(path, f.data(), f.size());
}

#ifdef CH_NATIVE_TEST  // tests unitaires hors Windows : pas de WIC
bool LoadWic(const std::wstring&, Image&) { return false; }
bool SavePng(const std::wstring&, const Image&) { return false; }
#else
bool GetWic(CP<IWICImagingFactory>& f) {
    return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_IWICImagingFactory, (void**)&f.p));
}

bool LoadWic(const std::wstring& path, Image& out) {
    CP<IWICImagingFactory> f;
    CP<IWICBitmapDecoder> dec;
    CP<IWICBitmapFrameDecode> fr;
    CP<IWICFormatConverter> cv;
    if (!GetWic(f)) return false;
    if (FAILED(f->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                            WICDecodeMetadataCacheOnDemand, &dec.p))) return false;
    if (FAILED(dec->GetFrame(0, &fr.p))) return false;
    if (FAILED(f->CreateFormatConverter(&cv.p))) return false;
    if (FAILED(cv->Initialize(fr.p, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr,
                              0.0, WICBitmapPaletteTypeCustom))) return false;
    UINT w = 0, h = 0;
    if (FAILED(cv->GetSize(&w, &h)) || !w || !h || w > 4096 || h > 4096) return false;
    out.create((int)w, (int)h);
    return SUCCEEDED(cv->CopyPixels(nullptr, w * 4, w * h * 4, (BYTE*)out.px.data()));
}

bool SavePng(const std::wstring& path, const Image& img) {
    CP<IWICImagingFactory> f;
    CP<IWICStream> st;
    CP<IWICBitmapEncoder> enc;
    CP<IWICBitmapFrameEncode> fe;
    CP<IPropertyBag2> props;
    if (!GetWic(f)) return false;
    if (FAILED(f->CreateStream(&st.p))) return false;
    if (FAILED(st->InitializeFromFilename(path.c_str(), GENERIC_WRITE))) return false;
    if (FAILED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc.p))) return false;
    if (FAILED(enc->Initialize(st.p, WICBitmapEncoderNoCache))) return false;
    if (FAILED(enc->CreateNewFrame(&fe.p, &props.p))) return false;
    if (FAILED(fe->Initialize(props.p))) return false;
    if (FAILED(fe->SetSize(img.w, img.h))) return false;
    WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
    if (FAILED(fe->SetPixelFormat(&fmt)) || !IsEqualGUID(fmt, GUID_WICPixelFormat32bppBGRA)) return false;
    if (FAILED(fe->WritePixels(img.h, img.w * 4, img.w * img.h * 4, (BYTE*)img.px.data()))) return false;
    return SUCCEEDED(fe->Commit()) && SUCCEEDED(enc->Commit());
}
#endif

std::wstring LowerExt(const std::wstring& path) {
    size_t dot = path.find_last_of(L'.');
    size_t sep = path.find_last_of(L"\\/");
    if (dot == std::wstring::npos || (sep != std::wstring::npos && dot < sep)) return L"";
    std::wstring e = path.substr(dot);
    for (auto& c : e) c = (wchar_t)towlower(c);
    return e;
}

}  // namespace

bool g_imageLangFr = false;

bool ImageLoad(const std::wstring& path, Image& out, std::wstring* err) {
    Image tmp;
    bool ok = false;
    if (LowerExt(path) == L".bmp") ok = LoadBmp(path, tmp);
    if (!ok) ok = LoadWic(path, tmp);
    if (!ok) {
        SetErr(err, g_imageLangFr ? L"Format non reconnu ou fichier illisible." : L"Unknown format or unreadable file.");
        return false;
    }
    out = std::move(tmp);
    return true;
}

bool ImageSave(const std::wstring& path, const Image& img, std::wstring* err) {
    if (img.empty()) { SetErr(err, g_imageLangFr ? L"Image vide." : L"Empty image."); return false; }
    bool ok = (LowerExt(path) == L".png") ? SavePng(path, img) : SaveBmp(path, img);
    if (!ok) SetErr(err, g_imageLangFr ? L"Écriture impossible (droits d'accès ?)." : L"Could not write the file (access rights?).");
    return ok;
}

void GenerateCrosshair(const GenParams& p, Image& out) {
    const int T = std::clamp(p.thickness, 1, 64);
    const int O = std::clamp(p.outline, 0, 16);
    const int G = std::clamp(p.gap, 0, 128);
    int L = std::clamp(p.length, 0, 200);
    while (T + 2 * (G + L + O) > kMaxImageSize && L > 0) --L;
    const int W = T + 2 * (G + L + O);
    out.create(W, W);
    std::vector<uint8_t> m((size_t)W * W, 0);
    auto rect = [&](int x0, int y0, int rw, int rh) {
        for (int y = y0; y < y0 + rh; ++y)
            for (int x = x0; x < x0 + rw; ++x)
                if (x >= 0 && y >= 0 && x < W && y < W) m[(size_t)y * W + x] = 1;
    };
    const int c0 = O + G + L;  // début du bloc central (T x T)
    if (L > 0) {
        rect(c0 + T + G, c0, L, T);              // droite
        rect(c0 - G - L, c0, L, T);              // gauche
        rect(c0, c0 + T + G, T, L);              // bas
        if (!p.tstyle) rect(c0, c0 - G - L, T, L);  // haut
    }
    if (p.dot) rect(c0, c0, T, T);

    for (int y = 0; y < W; ++y)
        for (int x = 0; x < W; ++x) {
            if (m[(size_t)y * W + x]) { out.px[(size_t)y * W + x] = p.color; continue; }
            if (!O) continue;
            bool hit = false;
            for (int dy = -O; dy <= O && !hit; ++dy)
                for (int dx = -O; dx <= O; ++dx) {
                    int xx = x + dx, yy = y + dy;
                    if (xx >= 0 && yy >= 0 && xx < W && yy < W && m[(size_t)yy * W + xx]) { hit = true; break; }
                }
            if (hit) out.px[(size_t)y * W + x] = p.outlineColor;
        }
}

void ImageResizeCanvas(Image& img, int nw, int nh) {
    nw = std::clamp(nw, 1, kMaxImageSize);
    nh = std::clamp(nh, 1, kMaxImageSize);
    Image n;
    n.create(nw, nh);
    const int dx = (nw - img.w) / 2, dy = (nh - img.h) / 2;
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) n.set(x + dx, y + dy, img.get(x, y));
    img = std::move(n);
}
