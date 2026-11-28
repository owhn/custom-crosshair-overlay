// Crosshair Overlay - overlay de crosshair externe, léger, sans injection.
// Win32 pur + WIC. Fenêtre layered/click-through au-dessus du jeu, affichée tant que l'exécutable
// d'un profil est lancé (ou à la demande via le raccourci global).
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <tlhelp32.h>
#include <algorithm>
#include <climits>
#include <cmath>
#include <cwchar>
#include <string>
#include <vector>
#include "image.h"
#include "resource.h"
#include "strings.h"

#ifdef _MSC_VER
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "uuid.lib")
#endif

// ---------------------------------------------------------------- IDs
enum {
    IDC_TABS = 90,
    IDC_LIST = 100, IDC_ADD, IDC_REMOVE, IDC_PATH, IDC_ENABLED, IDC_GAMELIB, IDC_PICKIMG,
    IDC_USEEDIT, IDC_TOEDIT, IDC_ADDHELP, IDC_GPREVIEW, IDC_GNAME,
    IDC_OFFX = 120, IDC_OFFY = 121,
    IDC_HOTKEY = 130, IDC_HOTKEYAPPLY, IDC_STARTUP, IDC_STARTMIN, IDC_PREVIEW, IDC_STATUS, IDC_QUIT, IDC_LANG,
    IDC_NEW = 150, IDC_OPEN, IDC_SAVE, IDC_UNDO, IDC_CLEAR, IDC_SWATCH = 156,
    IDC_ALPHA = 157, IDC_SWATCH2 = 158, IDC_SLOT1 = 159,
    IDC_SYMH = 160, IDC_SYMV = 161, IDC_W = 162, IDC_H = 163, IDC_RESIZE = 164, IDC_CANVAS = 165, IDC_SLOT2 = 166,
    IDC_GLEN = 170, IDC_GTHICK = 171, IDC_GGAP = 172, IDC_GOUT = 173,
    IDC_GDOT = 174, IDC_GT = 175, IDC_GOUTSWATCH = 177, IDC_GEN = 178, IDC_INFO = 179,
    IDC_LIBRARY = 190, IDC_LIBADD, IDC_LIBDIR,
    IDM_SHOW = 300, IDM_TOGGLE, IDM_QUIT,
    IDM_PRESET = 2000,  // + index du preset (menu de la zone de notification)
};
constexpr int kSpinIdOffset = 1000;  // id du up-down = id de l'edit + 1000
constexpr UINT WM_TRAY = WM_APP + 1;
constexpr UINT WM_SHOWME = WM_APP + 2;
constexpr UINT WM_REBUILDUI = WM_APP + 3;  // changement de langue : interface recréée hors de la notification
constexpr UINT_PTR kTimerId = 1;
constexpr UINT kTimerMs = 250;
constexpr int kScanEvery = 4;  // scan des processus toutes les 4 × 250 ms
constexpr int kHotkeyId = 1;
constexpr int kBaseW = 700, kBaseH = 680;  // taille cliente de référence (DIP) = taille minimale
constexpr int kThumbDip = 40;              // vignettes de la bibliothèque
constexpr int kPreviewDip = 160;           // aperçu du crosshair du jeu (onglet Général)
enum { kPageGeneral = 0, kPageEditor = 1, kPageSettings = 2, kPageCount, kAllPages = -1 };
const wchar_t* kMainClass = L"CrosshairOverlayMain";
const wchar_t* kOverlayClass = L"CrosshairOverlayLayer";
const wchar_t* kCanvasClass = L"CrosshairOverlayCanvas";

// ---------------------------------------------------------------- état
struct Game {
    std::wstring exe;    // nom du fichier (comparaison insensible à la casse)
    std::wstring path;   // chemin complet (affichage)
    std::wstring image;  // relatif au dossier de l'appli si possible
    int offX = 0, offY = 0;
    bool enabled = true;
};
struct Preset { std::wstring name, path; };
struct RunProc { std::wstring exe; DWORD pid; };

static HINSTANCE g_hInst;
static HWND g_hMain, g_hOverlay, g_hCanvas;
static std::wstring g_exeDir, g_iniPath, g_chDir, g_presetDir;
static std::vector<Game> g_games;
static bool g_startMin = false, g_preview = false;
static WORD g_hotkey = MAKEWORD(VK_F12, HOTKEYF_CONTROL);
static UINT g_dpi = 96;
static HFONT g_font;
static HWINEVENTHOOK g_hookFg, g_hookMin;
static NOTIFYICONDATAW g_nid;
static UINT g_msgTaskbarCreated;
static int g_uiLock = 0;
static bool g_trayHintShown = false;
static int g_lang = kLangEn;
static int g_page = kPageGeneral;

// fenêtre principale (taille, plein écran)
static RECT g_winRect{};
static bool g_hasWinRect = false, g_winMax = false, g_fullscreen = false;
static WINDOWPLACEMENT g_wpPrev{sizeof(WINDOWPLACEMENT)};

// éditeur
static Image g_edit;
static int g_editVersion = 0;
static std::vector<Image> g_undo;
static uint32_t g_colors[2] = {0xFF00FF00, 0xFFFF2020};  // couleur 1 / couleur 2 (touches 1 et 2)
static int g_slot = 0;
static uint32_t g_outlineColor = 0xFF000000;
static GenParams g_gen;
static COLORREF g_customColors[16];
static HBRUSH g_brSwatch[3];
static int g_cz = 1, g_cox = 0, g_coy = 0;  // géométrie du canevas (zoom, origine)
static int g_paintMode = 0, g_lastIX = 0, g_lastIY = 0;

// bibliothèque de crosshairs
static std::vector<Preset> g_presets;
static HIMAGELIST g_il;
static int g_thumb = 40;
static int g_trayTarget = -1;
static Image g_gamePrev;  // aperçu du crosshair du jeu sélectionné
static bool g_gamePrevOk = false;

// détection des jeux
static std::vector<RunProc> g_running;
static std::wstring g_runKey;
static HWND g_gameWnd;
static int g_manual = 0;  // 0 = automatique, 1 = forcé affiché, -1 = forcé masqué (raccourci)
static int g_tick = 0;

// overlay
struct ImgCache { std::wstring path; FILETIME t{}; Image img; bool ok = false; int gen = 0; };
static ImgCache g_cache;
static std::wstring g_ovKey;
static bool g_ovVisible = false;
static int g_ovX = INT_MIN, g_ovY = INT_MIN;
static std::wstring g_lastStatus;

struct UILock { UILock() { ++g_uiLock; } ~UILock() { --g_uiLock; } };

// ---------------------------------------------------------------- utilitaires
static int S(int v) { return MulDiv(v, (int)g_dpi, 96); }
static const wchar_t* T(StrId id) { return kStrings[g_lang][id]; }
static HWND Ctl(int id) { return GetDlgItem(g_hMain, id); }
static uint32_t& Col() { return g_colors[g_slot]; }

static std::wstring FileName(const std::wstring& p) {
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? p : p.substr(s + 1);
}
static std::wstring Stem(const std::wstring& p) {
    std::wstring f = FileName(p);
    size_t d = f.find_last_of(L'.');
    return d == std::wstring::npos ? f : f.substr(0, d);
}
static bool IEq(const std::wstring& a, const std::wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) == 0; }
static std::wstring ResolvePath(const std::wstring& p) {
    if (p.empty()) return p;
    if (p.size() > 1 && (p[1] == L':' || (p[0] == L'\\' && p[1] == L'\\'))) return p;
    return g_exeDir + L"\\" + p;
}
static std::wstring MakeRel(const std::wstring& p) {
    std::wstring pre = g_exeDir + L"\\";
    if (p.size() > pre.size() && _wcsnicmp(p.c_str(), pre.c_str(), pre.size()) == 0) return p.substr(pre.size());
    return p;
}
static bool FileExists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static int GetInt(int id, int def) {
    wchar_t b[32];
    if (!GetDlgItemTextW(g_hMain, id, b, 32)) return def;
    wchar_t* e = nullptr;
    long v = wcstol(b, &e, 10);
    return e == b ? def : (int)v;
}
static void SetInt(int id, int v) { UILock l; SetDlgItemInt(g_hMain, id, (UINT)v, TRUE); }
static bool Checked(int id) { return IsDlgButtonChecked(g_hMain, id) == BST_CHECKED; }
static void SetCheck(int id, bool v) { UILock l; CheckDlgButton(g_hMain, id, v ? BST_CHECKED : BST_UNCHECKED); }
static COLORREF ToColorRef(uint32_t c) { return RGB((c >> 16) & 255, (c >> 8) & 255, c & 255); }
static uint32_t FromColorRef(COLORREF c, uint32_t a) {
    return (a << 24) | ((uint32_t)GetRValue(c) << 16) | ((uint32_t)GetGValue(c) << 8) | GetBValue(c);
}
static void Error(const std::wstring& msg) { MessageBoxW(g_hMain, msg.c_str(), L"Crosshair Overlay", MB_ICONWARNING); }

static std::wstring HotkeyText() {
    const BYTE vk = LOBYTE(g_hotkey), hf = HIBYTE(g_hotkey);
    if (!vk) return T(sHotkeyNone);
    std::wstring s;
    if (hf & HOTKEYF_CONTROL) s += L"Ctrl+";
    if (hf & HOTKEYF_SHIFT) s += T(sKeyShift);
    if (hf & HOTKEYF_ALT) s += L"Alt+";
    LONG sc = (LONG)MapVirtualKeyW(vk, MAPVK_VK_TO_VSC) << 16;
    if (hf & HOTKEYF_EXT) sc |= 1 << 24;
    wchar_t b[64] = L"";
    s += GetKeyNameTextW(sc, b, 64) > 0 ? b : L"?";
    return s;
}

// ---------------------------------------------------------------- configuration (INI UTF-16, portable)
static std::wstring IniStr(const wchar_t* sec, const wchar_t* key, const wchar_t* def = L"") {
    wchar_t b[4096];
    GetPrivateProfileStringW(sec, key, def, b, 4096, g_iniPath.c_str());
    return b;
}
static long IniInt(const wchar_t* sec, const wchar_t* key, long def) {
    std::wstring s = IniStr(sec, key);
    if (s.empty()) return def;
    wchar_t* e = nullptr;
    long v = wcstol(s.c_str(), &e, 10);
    return e == s.c_str() ? def : v;
}
static uint32_t IniHex(const wchar_t* sec, const wchar_t* key, uint32_t def) {
    std::wstring s = IniStr(sec, key);
    if (s.empty()) return def;
    return (uint32_t)wcstoul(s.c_str(), nullptr, 16);
}

static void LoadConfig() {
    const wchar_t* G = L"General";
    const std::wstring lang = IniStr(G, L"Language", kLangCodes[kLangEn]);
    g_lang = kLangEn;
    for (int i = 0; i < kLangCount; ++i)
        if (IEq(lang, kLangCodes[i])) g_lang = i;
    g_imageLangFr = g_lang == kLangFr;
    g_page = std::clamp((int)IniInt(G, L"Tab", kPageGeneral), 0, kPageCount - 1);
    g_startMin = IniInt(G, L"StartMinimized", 0) != 0;
    g_hotkey = (WORD)IniInt(G, L"Hotkey", g_hotkey);
    g_colors[0] = IniHex(G, L"Color1", IniHex(G, L"Color", g_colors[0]));
    g_colors[1] = IniHex(G, L"Color2", g_colors[1]);
    g_slot = IniInt(G, L"ColorSlot", 0) == 1 ? 1 : 0;
    g_outlineColor = IniHex(G, L"OutlineColor", g_outlineColor);
    g_gen.length = IniInt(G, L"GenLength", g_gen.length);
    g_gen.thickness = IniInt(G, L"GenThickness", g_gen.thickness);
    g_gen.gap = IniInt(G, L"GenGap", g_gen.gap);
    g_gen.outline = IniInt(G, L"GenOutline", g_gen.outline);
    g_gen.dot = IniInt(G, L"GenDot", 0) != 0;
    g_gen.tstyle = IniInt(G, L"GenT", 0) != 0;
    const long r = IniInt(G, L"WinRight", LONG_MIN);
    if (r != LONG_MIN) {
        g_winRect = {IniInt(G, L"WinLeft", 0), IniInt(G, L"WinTop", 0), r, IniInt(G, L"WinBottom", 0)};
        g_hasWinRect = g_winRect.right > g_winRect.left && g_winRect.bottom > g_winRect.top;
    }
    g_winMax = IniInt(G, L"WinMaximized", 0) != 0;
    const long n = IniInt(G, L"GameCount", 0);
    g_games.clear();
    for (long i = 0; i < n && i < 1000; ++i) {
        std::wstring sec = L"Game" + std::to_wstring(i);
        Game g;
        g.exe = IniStr(sec.c_str(), L"Exe");
        if (g.exe.empty()) continue;
        g.path = IniStr(sec.c_str(), L"Path");
        g.image = IniStr(sec.c_str(), L"Image");
        g.offX = IniInt(sec.c_str(), L"OffX", 0);
        g.offY = IniInt(sec.c_str(), L"OffY", 0);
        g.enabled = IniInt(sec.c_str(), L"Enabled", 1) != 0;
        g_games.push_back(g);
    }
}

static void CaptureWindowPlacement() {
    if (!g_hMain) return;
    WINDOWPLACEMENT wp{sizeof(wp)};
    if (g_fullscreen) wp = g_wpPrev;
    else if (!GetWindowPlacement(g_hMain, &wp)) return;
    g_winRect = wp.rcNormalPosition;
    g_hasWinRect = true;
    g_winMax = g_fullscreen ? (wp.showCmd == SW_SHOWMAXIMIZED) : IsZoomed(g_hMain) != 0;
}

static void SaveConfig() {
    CaptureWindowPlacement();
    // Fichier recréé avec BOM UTF-16 : WritePrivateProfileStringW écrit alors en Unicode (chemins accentués OK).
    HANDLE f = CreateFileW(g_iniPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    const WORD bom = 0xFEFF;
    DWORD wr = 0;
    WriteFile(f, &bom, 2, &wr, nullptr);
    CloseHandle(f);
    auto W = [](const wchar_t* s, const wchar_t* k, const std::wstring& v) {
        WritePrivateProfileStringW(s, k, v.c_str(), g_iniPath.c_str());
    };
    auto WI = [&](const wchar_t* s, const wchar_t* k, long v) { W(s, k, std::to_wstring(v)); };
    auto WH = [&](const wchar_t* s, const wchar_t* k, uint32_t v) {
        wchar_t b[16];
        swprintf(b, 16, L"%08X", v);
        W(s, k, b);
    };
    const wchar_t* G = L"General";
    W(G, L"Language", kLangCodes[g_lang]);
    WI(G, L"Tab", g_page);
    WI(G, L"StartMinimized", g_startMin);
    WI(G, L"Hotkey", g_hotkey);
    WH(G, L"Color1", g_colors[0]);
    WH(G, L"Color2", g_colors[1]);
    WI(G, L"ColorSlot", g_slot);
    WH(G, L"OutlineColor", g_outlineColor);
    WI(G, L"GenLength", g_gen.length);
    WI(G, L"GenThickness", g_gen.thickness);
    WI(G, L"GenGap", g_gen.gap);
    WI(G, L"GenOutline", g_gen.outline);
    WI(G, L"GenDot", g_gen.dot);
    WI(G, L"GenT", g_gen.tstyle);
    if (g_hasWinRect) {
        WI(G, L"WinLeft", g_winRect.left);
        WI(G, L"WinTop", g_winRect.top);
        WI(G, L"WinRight", g_winRect.right);
        WI(G, L"WinBottom", g_winRect.bottom);
        WI(G, L"WinMaximized", g_winMax);
    }
    WI(G, L"GameCount", (long)g_games.size());
    for (size_t i = 0; i < g_games.size(); ++i) {
        std::wstring sec = L"Game" + std::to_wstring(i);
        const Game& g = g_games[i];
        W(sec.c_str(), L"Exe", g.exe);
        W(sec.c_str(), L"Path", g.path);
        W(sec.c_str(), L"Image", g.image);
        WI(sec.c_str(), L"OffX", g.offX);
        WI(sec.c_str(), L"OffY", g.offY);
        WI(sec.c_str(), L"Enabled", g.enabled);
    }
}

// ---------------------------------------------------------------- lancement au démarrage (raccourci dans shell:startup)
static std::wstring StartupLinkPath() {
    PWSTR p = nullptr;
    std::wstring r;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Startup, 0, nullptr, &p))) r = std::wstring(p) + L"\\Crosshair Overlay.lnk";
    CoTaskMemFree(p);
    return r;
}
static bool StartupEnabled() {
    const std::wstring p = StartupLinkPath();
    return !p.empty() && FileExists(p);
}
static bool SetStartup(bool on) {
    const std::wstring lnk = StartupLinkPath();
    if (lnk.empty()) return false;
    if (!on) return DeleteFileW(lnk.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND;
    bool ok = false;
    IShellLinkW* sl = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&sl))) {
        wchar_t exe[MAX_PATH * 4];
        GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe));
        sl->SetPath(exe);
        sl->SetArguments(L"/tray");  // démarre directement dans la zone de notification
        sl->SetWorkingDirectory(g_exeDir.c_str());
        sl->SetDescription(L"Crosshair Overlay");
        IPersistFile* pf = nullptr;
        if (SUCCEEDED(sl->QueryInterface(IID_IPersistFile, (void**)&pf))) {
            ok = SUCCEEDED(pf->Save(lnk.c_str(), TRUE));
            pf->Release();
        }
        sl->Release();
    }
    return ok;
}

// ---------------------------------------------------------------- overlay
static void OverlayHide() {
    if (g_ovVisible) {
        ShowWindow(g_hOverlay, SW_HIDE);
        g_ovVisible = false;
    }
}

// Pousse l'image dans la fenêtre layered. Taille fenêtre = taille image : aucun scaling.
static void OverlayUpload(const Image& img, int x, int y) {
    HDC scr = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(scr);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = img.w;
    bi.bmiHeader.biHeight = -img.h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bmp && bits) {
        uint32_t* d = (uint32_t*)bits;
        for (size_t i = 0; i < img.px.size(); ++i) {  // UpdateLayeredWindow exige de l'alpha prémultiplié
            const uint32_t c = img.px[i], a = c >> 24;
            if (a == 255) { d[i] = c; continue; }
            if (a == 0) { d[i] = 0; continue; }
            const uint32_t r = ((c >> 16) & 255) * a / 255, g = ((c >> 8) & 255) * a / 255, b = (c & 255) * a / 255;
            d[i] = (a << 24) | (r << 16) | (g << 8) | b;
        }
        HGDIOBJ old = SelectObject(mem, bmp);
        POINT dst{x, y}, src{0, 0};
        SIZE sz{img.w, img.h};
        BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(g_hOverlay, scr, &dst, &sz, mem, &src, 0, &bf, ULW_ALPHA);
        SelectObject(mem, old);
        DeleteObject(bmp);
    }
    DeleteDC(mem);
    ReleaseDC(nullptr, scr);
}

static void OverlayShow(const Image& img, const std::wstring& key, int x, int y) {
    if (img.empty()) { OverlayHide(); return; }
    if (key != g_ovKey) {
        OverlayUpload(img, x, y);
        g_ovKey = key;
        g_ovX = x;
        g_ovY = y;
    }
    UINT fl = SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER;
    if (x == g_ovX && y == g_ovY) fl |= SWP_NOMOVE;
    if (!g_ovVisible) fl |= SWP_SHOWWINDOW;
    // Réaffirme TOPMOST à chaque tick : certains jeux se remettent au-dessus.
    SetWindowPos(g_hOverlay, HWND_TOPMOST, x, y, 0, 0, fl);
    g_ovX = x;
    g_ovY = y;
    g_ovVisible = true;
}

static void SetStatus(const std::wstring& s) {
    if (s == g_lastStatus) return;
    g_lastStatus = s;
    SetWindowTextW(Ctl(IDC_STATUS), s.c_str());
}

static bool FileTimeOf(const std::wstring& p, FILETIME& ft) {
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fa)) return false;
    ft = fa.ftLastWriteTime;
    return true;
}

// Image du profil, rechargée si le chemin change ou si le fichier a été modifié (édition externe en direct).
static const Image* CacheGet(const std::wstring& path) {
    FILETIME ft{};
    const bool exists = !path.empty() && FileTimeOf(path, ft);
    if (path != g_cache.path || CompareFileTime(&ft, &g_cache.t) != 0) {
        g_cache.path = path;
        g_cache.t = ft;
        g_cache.ok = exists && ImageLoad(path, g_cache.img) && !g_cache.img.empty();
        ++g_cache.gen;
    }
    return g_cache.ok ? &g_cache.img : nullptr;
}

static int FindGame(const std::wstring& exe) {
    for (size_t i = 0; i < g_games.size(); ++i)
        if (g_games[i].enabled && IEq(g_games[i].exe, exe)) return (int)i;
    return -1;
}

// Liste des processus lancés correspondant à un profil actif. Toolhelp ne fait qu'énumérer les noms :
// aucun handle n'est ouvert sur le jeu (compatible avec les anti-cheats qui protègent leur processus).
static void ScanProcesses() {
    std::vector<RunProc> run;
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        for (BOOL ok = Process32FirstW(s, &pe); ok; ok = Process32NextW(s, &pe))
            if (FindGame(pe.szExeFile) >= 0) run.push_back({pe.szExeFile, pe.th32ProcessID});
        CloseHandle(s);
    }
    std::wstring key;
    for (const auto& g : g_games)
        for (const auto& r : run)
            if (g.enabled && IEq(r.exe, g.exe)) { key += g.exe + L"|"; break; }
    // Un jeu se lance ou se ferme : on revient au mode automatique (annule le raccourci ON/OFF).
    if (key != g_runKey) {
        g_runKey = key;
        g_manual = 0;
    }
    g_running = std::move(run);
}

struct WinFind { HWND fg, best; long long area; };
static BOOL CALLBACK EnumGameWnd(HWND h, LPARAM lp) {
    auto* f = (WinFind*)lp;
    if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
    if (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    bool mine = false;
    for (const auto& r : g_running)
        if (r.pid == pid) { mine = true; break; }
    if (!mine) return TRUE;
    RECT rc{};
    GetClientRect(h, &rc);
    long long a = IsIconic(h) ? 0 : (long long)rc.right * rc.bottom;
    if (h == f->fg) a = LLONG_MAX;  // la fenêtre au premier plan est prioritaire
    if (a > f->area) { f->best = h; f->area = a; }
    return TRUE;
}

// Fenêtre principale du jeu lancé : celle au premier plan si elle lui appartient, sinon la plus grande.
static void RefreshGameWindow() {
    g_gameWnd = nullptr;
    if (g_running.empty()) return;
    WinFind f{GetForegroundWindow(), nullptr, -1};
    EnumWindows(EnumGameWnd, (LPARAM)&f);
    g_gameWnd = f.best;
}

static void MonitorCenter(HWND h, int& cx, int& cy) {
    MONITORINFO mi{sizeof(mi)};
    HMONITOR mon = h ? MonitorFromWindow(h, MONITOR_DEFAULTTOPRIMARY) : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    GetMonitorInfoW(mon, &mi);
    cx = mi.rcMonitor.left + (mi.rcMonitor.right - mi.rcMonitor.left) / 2;
    cy = mi.rcMonitor.top + (mi.rcMonitor.bottom - mi.rcMonitor.top) / 2;
}

static int SelGame();

static void UpdateOverlay() {
    if (!g_hOverlay) return;
    if (g_gameWnd && !IsWindow(g_gameWnd)) g_gameWnd = nullptr;
    DWORD gpid = 0;
    if (g_gameWnd) GetWindowThreadProcessId(g_gameWnd, &gpid);
    int gi = -1;
    std::wstring gname;
    for (const auto& r : g_running)
        if (!g_gameWnd || r.pid == gpid) { gi = FindGame(r.exe); gname = r.exe; break; }
    RECT rc{};
    const bool usable = g_gameWnd && !IsIconic(g_gameWnd) && GetClientRect(g_gameWnd, &rc) && rc.right > 0 && rc.bottom > 0;
    const bool show = g_manual > 0 || (g_manual == 0 && usable);
    std::wstring status;
    if (show) {
        // Image : celle du jeu lancé, sinon (affichage forcé sans jeu) celle du profil sélectionné, sinon l'éditeur.
        const int pgi = gi >= 0 ? gi : SelGame();
        const Image* img = nullptr;
        std::wstring key;
        int offX = 0, offY = 0;
        if (pgi >= 0) {
            img = CacheGet(ResolvePath(g_games[pgi].image));
            key = L"g:" + g_cache.path + L"#" + std::to_wstring(g_cache.gen);
            offX = g_games[pgi].offX;
            offY = g_games[pgi].offY;
            if (!img) status = g_games[pgi].exe + T(sStImgMissing);
        } else if (!g_edit.empty()) {
            img = &g_edit;
            key = L"#edit" + std::to_wstring(g_editVersion);
        }
        if (img) {
            int cx, cy;
            if (usable) {
                POINT o{0, 0};
                ClientToScreen(g_gameWnd, &o);
                cx = o.x + rc.right / 2;  // pixel central de la zone cliente du jeu
                cy = o.y + rc.bottom / 2;
            } else {
                MonitorCenter(g_gameWnd ? g_gameWnd : GetForegroundWindow(), cx, cy);
            }
            OverlayShow(*img, key, cx - img->w / 2 + offX, cy - img->h / 2 + offY);
            if (usable)
                status = T(sStShownOn) + gname + T(sStGameArea) + std::to_wstring(rc.right) + L" × " +
                         std::to_wstring(rc.bottom) + L" px";
            else
                status = T(sStManual) + HotkeyText() + T(sStToHide);
            SetStatus(status);
            return;
        }
    }
    if (g_preview && g_manual >= 0 && !g_edit.empty()) {
        int cx, cy;
        MonitorCenter(g_hMain, cx, cy);
        OverlayShow(g_edit, L"#edit" + std::to_wstring(g_editVersion), cx - g_edit.w / 2, cy - g_edit.h / 2);
        SetStatus(status.empty() ? std::wstring(T(sStPreview)) : status);
        return;
    }
    OverlayHide();
    if (status.empty()) {
        if (gname.empty())
            status = T(sStNoGame) + HotkeyText() + T(sStToShow);
        else if (g_manual < 0)
            status = gname + T(sStHidden) + HotkeyText() + T(sStToShow);
        else if (g_gameWnd && IsIconic(g_gameWnd))
            status = gname + T(sStMinimized);
        else
            status = gname + T(sStWaiting);
    }
    SetStatus(status);
}

static void Rescan() {
    ScanProcesses();
    RefreshGameWindow();
    UpdateOverlay();
}

static void CALLBACK WinEventProc(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) {
    RefreshGameWindow();
    UpdateOverlay();
}

static void ToggleOverlay() {
    g_manual = g_ovVisible ? -1 : 1;
    UpdateOverlay();
}

// ---------------------------------------------------------------- raccourci global
static bool RegisterToggleHotkey() {
    UnregisterHotKey(g_hMain, kHotkeyId);
    if (!LOBYTE(g_hotkey)) return true;
    const BYTE hf = HIBYTE(g_hotkey);
    UINT mod = MOD_NOREPEAT;
    if (hf & HOTKEYF_SHIFT) mod |= MOD_SHIFT;
    if (hf & HOTKEYF_CONTROL) mod |= MOD_CONTROL;
    if (hf & HOTKEYF_ALT) mod |= MOD_ALT;
    return RegisterHotKey(g_hMain, kHotkeyId, mod, LOBYTE(g_hotkey)) != 0;
}

// ---------------------------------------------------------------- éditeur
static void UpdateInfo(int hx = -1, int hy = -1) {
    std::wstring s = std::to_wstring(g_edit.w) + L" × " + std::to_wstring(g_edit.h) + L" px";
    s += (g_edit.w % 2 && g_edit.h % 2) ? T(sExactCenter) : T(sEvenSize);
    if (hx >= 0) s += L"   [" + std::to_wstring(hx) + L", " + std::to_wstring(hy) + L"]";
    SetWindowTextW(Ctl(IDC_INFO), s.c_str());
}

static void EditorChanged(bool syncSize) {
    ++g_editVersion;
    InvalidateRect(g_hCanvas, nullptr, FALSE);
    if (syncSize) {
        SetInt(IDC_W, g_edit.w);
        SetInt(IDC_H, g_edit.h);
    }
    UpdateInfo();
    UpdateOverlay();
}

static void PushUndo() {
    g_undo.push_back(g_edit);
    if (g_undo.size() > 64) g_undo.erase(g_undo.begin());
}

static void Undo() {
    if (g_undo.empty()) return;
    g_edit = std::move(g_undo.back());
    g_undo.pop_back();
    EditorChanged(true);
}

static void RefreshSwatches() {
    InvalidateRect(Ctl(IDC_SWATCH), nullptr, TRUE);
    InvalidateRect(Ctl(IDC_SWATCH2), nullptr, TRUE);
    InvalidateRect(Ctl(IDC_GOUTSWATCH), nullptr, TRUE);
}

// Couleur active du pinceau : 1 ou 2 (touches 1 / 2, boutons radio ou clic sur l'aperçu).
static void SelectSlot(int s) {
    g_slot = s ? 1 : 0;
    SetCheck(IDC_SLOT1, g_slot == 0);
    SetCheck(IDC_SLOT2, g_slot == 1);
    SetInt(IDC_ALPHA, (int)(Col() >> 24));
    RefreshSwatches();
}

static GenParams ReadGenParams() {
    g_gen.length = std::clamp(GetInt(IDC_GLEN, g_gen.length), 0, 200);
    g_gen.thickness = std::clamp(GetInt(IDC_GTHICK, g_gen.thickness), 1, 64);
    g_gen.gap = std::clamp(GetInt(IDC_GGAP, g_gen.gap), 0, 128);
    g_gen.outline = std::clamp(GetInt(IDC_GOUT, g_gen.outline), 0, 16);
    g_gen.dot = Checked(IDC_GDOT);
    g_gen.tstyle = Checked(IDC_GT);
    g_gen.color = Col();
    g_gen.outlineColor = g_outlineColor;
    return g_gen;
}

static int FloorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

static void PutSym(int x, int y, uint32_t c) {
    const bool mh = Checked(IDC_SYMH), mv = Checked(IDC_SYMV);
    g_edit.set(x, y, c);
    if (mh) g_edit.set(g_edit.w - 1 - x, y, c);
    if (mv) g_edit.set(x, g_edit.h - 1 - y, c);
    if (mh && mv) g_edit.set(g_edit.w - 1 - x, g_edit.h - 1 - y, c);
}

static void PaintLine(int x0, int y0, int x1, int y1, uint32_t c) {
    const int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        PutSym(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void CanvasGeom(int cw, int ch) {
    if (g_edit.empty()) { g_cz = 1; g_cox = g_coy = 0; return; }
    const int m = 14;  // marge pour les repères du centre
    g_cz = std::max(1, std::min((cw - 2 * m) / g_edit.w, (ch - 2 * m) / g_edit.h));
    g_cox = (cw - g_edit.w * g_cz) / 2;
    g_coy = (ch - g_edit.h * g_cz) / 2;
}

static void CanvasPaint(HWND h, HDC hdc) {
    RECT rc;
    GetClientRect(h, &rc);
    const int cw = rc.right, ch = rc.bottom;
    if (cw <= 0 || ch <= 0) return;
    CanvasGeom(cw, ch);
    std::vector<uint32_t> buf((size_t)cw * ch, 0x00202020);
    const int z = g_cz, ox = g_cox, oy = g_coy;
    for (int iy = 0; iy < g_edit.h; ++iy)
        for (int ix = 0; ix < g_edit.w; ++ix) {
            const uint32_t c = g_edit.get(ix, iy), a = c >> 24;
            for (int sy = 0; sy < z; ++sy) {
                const int py = oy + iy * z + sy;
                if (py < 0 || py >= ch) continue;
                for (int sx = 0; sx < z; ++sx) {
                    const int pxx = ox + ix * z + sx;
                    if (pxx < 0 || pxx >= cw) continue;
                    const uint32_t bg = ((((pxx - ox) >> 3) + ((py - oy) >> 3)) & 1) ? 0x707070 : 0x505050;
                    uint32_t out = 0;
                    for (int sh = 0; sh <= 16; sh += 8) {
                        const uint32_t s = (c >> sh) & 255, b = (bg >> sh) & 255;
                        uint32_t v = (s * a + b * (255 - a)) / 255;
                        if (z >= 6 && (sx == 0 || sy == 0)) v = v * 3 / 4;  // grille
                        out |= v << sh;
                    }
                    buf[(size_t)py * cw + pxx] = out;
                }
            }
        }
    // Repères rouges du centre : pixel central (taille impaire) ou frontière (taille paire).
    auto fill = [&](int x0, int y0, int x1, int y1) {
        for (int y = std::max(0, y0); y < std::min(ch, y1); ++y)
            for (int x = std::max(0, x0); x < std::min(cw, x1); ++x) buf[(size_t)y * cw + x] = 0x00FF4040;
    };
    if (!g_edit.empty()) {
        const int W = g_edit.w * z, H = g_edit.h * z;
        int cx0, cx1, cy0, cy1;
        if (g_edit.w % 2) { cx0 = ox + (g_edit.w / 2) * z; cx1 = cx0 + std::max(z, 2); }
        else { cx0 = ox + W / 2 - 1; cx1 = cx0 + 2; }
        if (g_edit.h % 2) { cy0 = oy + (g_edit.h / 2) * z; cy1 = cy0 + std::max(z, 2); }
        else { cy0 = oy + H / 2 - 1; cy1 = cy0 + 2; }
        fill(cx0, oy - 10, cx1, oy - 3);
        fill(cx0, oy + H + 3, cx1, oy + H + 10);
        fill(ox - 10, cy0, ox - 3, cy1);
        fill(ox + W + 3, cy0, ox + W + 10, cy1);
    }
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = cw;
    bi.bmiHeader.biHeight = -ch;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(hdc, 0, 0, cw, ch, 0, 0, 0, ch, buf.data(), &bi, DIB_RGB_COLORS);
}

static LRESULT CALLBACK CanvasProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(h, &ps);
        CanvasPaint(h, hdc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN: {
        SetFocus(h);
        if (g_edit.empty()) return 0;
        const int ix = FloorDiv(GET_X_LPARAM(l) - g_cox, g_cz), iy = FloorDiv(GET_Y_LPARAM(l) - g_coy, g_cz);
        if (m == WM_LBUTTONDOWN && (w & MK_CONTROL)) {  // pipette
            if (ix >= 0 && iy >= 0 && ix < g_edit.w && iy < g_edit.h && (g_edit.get(ix, iy) >> 24)) {
                Col() = g_edit.get(ix, iy);
                SetInt(IDC_ALPHA, (int)(Col() >> 24));
                RefreshSwatches();
                SaveConfig();
            }
            return 0;
        }
        SetCapture(h);
        PushUndo();
        g_paintMode = (m == WM_LBUTTONDOWN) ? 1 : 2;
        g_lastIX = ix;
        g_lastIY = iy;
        PaintLine(ix, iy, ix, iy, g_paintMode == 1 ? Col() : 0);
        EditorChanged(false);
        return 0;
    }
    case WM_MOUSEMOVE: {
        const int ix = FloorDiv(GET_X_LPARAM(l) - g_cox, g_cz), iy = FloorDiv(GET_Y_LPARAM(l) - g_coy, g_cz);
        if (g_paintMode && (ix != g_lastIX || iy != g_lastIY)) {
            PaintLine(g_lastIX, g_lastIY, ix, iy, g_paintMode == 1 ? Col() : 0);
            g_lastIX = ix;
            g_lastIY = iy;
            EditorChanged(false);
        }
        if (ix >= 0 && iy >= 0 && ix < g_edit.w && iy < g_edit.h) UpdateInfo(ix, iy);
        else UpdateInfo();
        return 0;
    }
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
        if (g_paintMode) { g_paintMode = 0; ReleaseCapture(); }
        return 0;
    case WM_CAPTURECHANGED: g_paintMode = 0; return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// ---------------------------------------------------------------- bibliothèque de crosshairs (crosshairs\presets)
// Vignette opaque sur damier sombre : agrandie d'un facteur entier (pixels nets) ou réduite si trop grande.
static HBITMAP MakeThumb(const Image* img, int T) {
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = T;
    bi.bmiHeader.biHeight = -T;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP b = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!b || !bits) return b;
    uint32_t* d = (uint32_t*)bits;
    const int cell = std::max(2, T / 8);
    for (int y = 0; y < T; ++y)
        for (int x = 0; x < T; ++x) d[y * T + x] = (((x / cell) + (y / cell)) & 1) ? 0xFF3A3A3A : 0xFF2C2C2C;
    if (img && !img->empty()) {
        double s = std::min((double)T / img->w, (double)T / img->h);
        if (s >= 1) s = std::floor(s);
        const int dw = std::max(1, (int)(img->w * s)), dh = std::max(1, (int)(img->h * s));
        const int ox = (T - dw) / 2, oy = (T - dh) / 2;
        for (int y = 0; y < dh; ++y)
            for (int x = 0; x < dw; ++x) {
                const uint32_t c = img->get(std::min(img->w - 1, (int)(x / s)), std::min(img->h - 1, (int)(y / s)));
                const uint32_t a = c >> 24;
                uint32_t& dst = d[(oy + y) * T + ox + x];
                uint32_t out = 0xFF000000;
                for (int sh = 0; sh <= 16; sh += 8)
                    out |= ((((c >> sh) & 255) * a + ((dst >> sh) & 255) * (255 - a)) / 255) << sh;
                dst = out;
            }
    }
    return b;
}

static bool IsImageExt(const std::wstring& f) {
    const size_t d = f.find_last_of(L'.');
    if (d == std::wstring::npos) return false;
    const std::wstring e = f.substr(d);
    for (const wchar_t* x : {L".bmp", L".png", L".gif", L".ico", L".tif", L".tiff", L".jpg", L".jpeg"})
        if (IEq(e, x)) return true;
    return false;
}

// Premier lancement : quelques crosshairs prêts à l'emploi (tailles impaires = centre exact).
static void SeedPresets() {
    if (FileExists(g_presetDir)) return;
    CreateDirectoryW(g_chDir.c_str(), nullptr);
    if (!CreateDirectoryW(g_presetDir.c_str(), nullptr)) return;
    struct P { StrId name; int len, th, gap, out; bool dot, t; uint32_t col; };
    static const P ps[] = {
        {sPClassic, 6, 1, 3, 1, false, false, 0xFF00FF00},
        {sPThick, 7, 3, 3, 1, false, false, 0xFF00FF00},
        {sPDot, 5, 1, 3, 1, true, false, 0xFFFF3030},
        {sPCyan, 0, 3, 0, 1, true, false, 0xFF00FFFF},
        {sPT, 7, 1, 3, 1, false, true, 0xFFFFFF00},
        {sPThin, 4, 1, 2, 0, false, false, 0xFFFFFFFF},
    };
    for (const P& p : ps) {
        GenParams g;
        g.length = p.len; g.thickness = p.th; g.gap = p.gap; g.outline = p.out;
        g.dot = p.dot; g.tstyle = p.t; g.color = p.col; g.outlineColor = 0xFF000000;
        Image im;
        GenerateCrosshair(g, im);
        ImageSave(g_presetDir + L"\\" + T(p.name) + L".bmp", im);
    }
    // Cercle + point (dessiné à la main, le générateur ne fait que des croix).
    Image c;
    c.create(17, 17);
    for (int y = 0; y < 17; ++y)
        for (int x = 0; x < 17; ++x) {
            const double r = std::sqrt((double)(x - 8) * (x - 8) + (double)(y - 8) * (y - 8));
            if (r >= 6.5 && r < 7.5) c.set(x, y, 0xFF00FF00);
            else if ((r >= 5.5 && r < 6.5) || (r >= 7.5 && r < 8.5)) c.set(x, y, 0xC0000000);
        }
    c.set(8, 8, 0xFF00FF00);
    ImageSave(g_presetDir + L"\\" + T(sPCircle) + L".bmp", c);
}

static void RefreshGameCrosshair();

static void ReloadLibrary() {
    g_presets.clear();
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((g_presetDir + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && IsImageExt(fd.cFileName))
                g_presets.push_back({Stem(fd.cFileName), g_presetDir + L"\\" + fd.cFileName});
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    std::sort(g_presets.begin(), g_presets.end(),
              [](const Preset& a, const Preset& b) { return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0; });

    g_thumb = S(kThumbDip);
    HIMAGELIST il = ImageList_Create(g_thumb, g_thumb, ILC_COLOR32, (int)g_presets.size() + 1, 4);
    for (const auto& p : g_presets) {
        Image im;
        const bool ok = ImageLoad(p.path, im);
        HBITMAP b = MakeThumb(ok ? &im : nullptr, g_thumb);
        ImageList_Add(il, b, nullptr);
        DeleteObject(b);
    }

    // Même bibliothèque dans les deux onglets : Général (choix du crosshair du jeu) et Éditeur (ouvrir).
    {
        UILock l;
        for (int id : {IDC_LIBRARY, IDC_GAMELIB}) {
            HWND lv = Ctl(id);
            ListView_SetImageList(lv, il, LVSIL_NORMAL);
            ListView_DeleteAllItems(lv);
            for (size_t i = 0; i < g_presets.size(); ++i) {
                LVITEMW it{};
                it.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
                it.iItem = (int)i;
                it.pszText = (LPWSTR)g_presets[i].name.c_str();
                it.iImage = (int)i;
                it.lParam = (LPARAM)i;
                ListView_InsertItem(lv, &it);
            }
            ListView_SetIconSpacing(lv, g_thumb + S(48), g_thumb + S(34));
        }
    }
    if (g_il) ImageList_Destroy(g_il);
    g_il = il;
    RefreshGameCrosshair();
}

static int PresetOfPath(const std::wstring& abs) {
    for (size_t i = 0; i < g_presets.size(); ++i)
        if (IEq(g_presets[i].path, abs)) return (int)i;
    return -1;
}

// ---------------------------------------------------------------- profils de jeux
static int SelGame() {
    const int i = (int)SendMessageW(Ctl(IDC_LIST), LB_GETCURSEL, 0, 0);
    return (i >= 0 && i < (int)g_games.size()) ? i : -1;
}

// Onglet Général : aperçu agrandi du crosshair du profil, son nom, et sa sélection dans la bibliothèque
// (aucune sélection si c'est une image hors bibliothèque : fichier personnel, image venue de l'éditeur...).
static void RefreshGameCrosshair() {
    HWND lv = Ctl(IDC_GAMELIB);
    if (!lv) return;
    UILock l;
    const int gi = SelGame();
    const std::wstring cur = gi >= 0 ? ResolvePath(g_games[gi].image) : L"";
    const int sel = cur.empty() ? -1 : PresetOfPath(cur);
    g_gamePrevOk = !cur.empty() && ImageLoad(cur, g_gamePrev) && !g_gamePrev.empty();
    std::wstring name;
    if (gi >= 0) {
        if (cur.empty()) name = T(sNoImage);
        else if (sel >= 0) name = g_presets[sel].name;
        else name = FileName(cur) + (g_gamePrevOk ? L"" : T(sNotFound));
        if (g_gamePrevOk) name += L"\n" + std::to_wstring(g_gamePrev.w) + L" × " + std::to_wstring(g_gamePrev.h) + L" px";
    }
    SetDlgItemTextW(g_hMain, IDC_GNAME, name.c_str());
    InvalidateRect(Ctl(IDC_GPREVIEW), nullptr, FALSE);
    ListView_SetItemState(lv, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    if (sel >= 0) {
        ListView_SetItemState(lv, sel, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(lv, sel, FALSE);
    }
}

static void DrawGamePreview(const DRAWITEMSTRUCT* d) {
    const int W = d->rcItem.right - d->rcItem.left, H = d->rcItem.bottom - d->rcItem.top;
    const int side = std::min(W, H);
    FillRect(d->hDC, &d->rcItem, GetSysColorBrush(COLOR_BTNFACE));
    if (side <= 0) return;
    HBITMAP b = MakeThumb(SelGame() >= 0 && g_gamePrevOk ? &g_gamePrev : nullptr, side);
    if (!b) return;
    HDC mem = CreateCompatibleDC(d->hDC);
    HGDIOBJ old = SelectObject(mem, b);
    BitBlt(d->hDC, d->rcItem.left + (W - side) / 2, d->rcItem.top + (H - side) / 2, side, side, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteDC(mem);
    DeleteObject(b);
}

static void ShowGameDetails() {
    const int i = SelGame();
    const bool has = i >= 0;
    for (int id : std::initializer_list<int>{IDC_REMOVE, IDC_ENABLED, IDC_GAMELIB, IDC_PICKIMG, IDC_USEEDIT, IDC_TOEDIT,
                                             IDC_OFFX, IDC_OFFY, IDC_OFFX + kSpinIdOffset, IDC_OFFY + kSpinIdOffset})
        EnableWindow(Ctl(id), has);
    RefreshGameCrosshair();
    UILock l;
    if (!has) {
        SetDlgItemTextW(g_hMain, IDC_PATH, T(sNoGameSel));
        return;
    }
    const Game& g = g_games[i];
    SetDlgItemTextW(g_hMain, IDC_PATH, g.path.c_str());
    SetCheck(IDC_ENABLED, g.enabled);
    SetInt(IDC_OFFX, g.offX);
    SetInt(IDC_OFFY, g.offY);
}

static void RefreshGameList(int sel) {
    HWND lb = Ctl(IDC_LIST);
    SendMessageW(lb, LB_RESETCONTENT, 0, 0);
    for (const auto& g : g_games) SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)g.exe.c_str());
    SendMessageW(lb, LB_SETCURSEL, sel, 0);
    ShowGameDetails();
}

static void SetGameImage(int gi, const std::wstring& absPath) {
    if (gi < 0 || gi >= (int)g_games.size()) return;
    g_games[gi].image = MakeRel(absPath);
    g_cache.path.clear();  // force le rechargement
    SaveConfig();
    if (gi == SelGame()) RefreshGameCrosshair();
    UpdateOverlay();
}

static bool AssignEditorImage(int i) {
    if (i < 0 || g_edit.empty()) return false;
    CreateDirectoryW(g_chDir.c_str(), nullptr);
    const std::wstring path = g_chDir + L"\\" + Stem(g_games[i].exe) + L".bmp";
    std::wstring err;
    if (!ImageSave(path, g_edit, &err)) { Error(T(sErrSave) + path + L"\n" + err); return false; }
    g_games[i].image = MakeRel(path);
    g_cache.path.clear();
    return true;
}

static bool OpenFileDlg(std::wstring& out, const wchar_t* filter, const std::wstring& initDir, bool save,
                        const wchar_t* defExt = nullptr) {
    wchar_t buf[MAX_PATH * 4] = L"";
    if (!out.empty()) wcsncpy(buf, out.c_str(), ARRAYSIZE(buf) - 1);
    OPENFILENAMEW of{sizeof(of)};
    of.hwndOwner = g_hMain;
    of.lpstrFilter = filter;
    of.lpstrFile = buf;
    of.nMaxFile = ARRAYSIZE(buf);
    of.lpstrInitialDir = initDir.empty() ? nullptr : initDir.c_str();
    of.lpstrDefExt = defExt;
    of.Flags = OFN_NOCHANGEDIR | OFN_EXPLORER | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (!(save ? GetSaveFileNameW(&of) : GetOpenFileNameW(&of))) return false;
    out = buf;
    return true;
}

static void AddGame() {
    std::wstring p;
    if (!OpenFileDlg(p, T(sFilterExe), L"", false)) return;
    const std::wstring exe = FileName(p);
    for (size_t i = 0; i < g_games.size(); ++i)
        if (IEq(g_games[i].exe, exe)) { RefreshGameList((int)i); return; }
    Game g;
    g.exe = exe;
    g.path = p;
    g_games.push_back(g);
    const int i = (int)g_games.size() - 1;
    AssignEditorImage(i);  // par défaut : le crosshair actuellement dans l'éditeur
    SaveConfig();
    RefreshGameList(i);
    Rescan();
}

static void LoadIntoEditor(const std::wstring& path) {
    Image img;
    std::wstring err;
    if (!ImageLoad(path, img, &err)) { Error(path + L"\n" + err); return; }
    if (img.w > kMaxImageSize || img.h > kMaxImageSize) {
        Error(T(sErrTooBig) + std::to_wstring(kMaxImageSize) + L" px).");
        return;
    }
    PushUndo();
    g_edit = std::move(img);
    EditorChanged(true);
}

static void LibraryAdd() {
    if (g_edit.empty()) return;
    CreateDirectoryW(g_chDir.c_str(), nullptr);
    CreateDirectoryW(g_presetDir.c_str(), nullptr);
    std::wstring p;
    if (!OpenFileDlg(p, T(sFilterSave), g_presetDir, true, L"bmp")) return;
    std::wstring err;
    if (!ImageSave(p, g_edit, &err)) { Error(err); return; }
    ReloadLibrary();
}

static void LibraryDelete() {
    HWND lv = Ctl(IDC_LIBRARY);
    const int i = ListView_GetNextItem(lv, -1, LVNI_SELECTED);
    if (i < 0 || i >= (int)g_presets.size()) return;
    std::wstring q = T(sDelQ1) + g_presets[i].name + T(sDelQ2) + g_presets[i].path;
    for (const auto& g : g_games)
        if (IEq(ResolvePath(g.image), g_presets[i].path)) { q += T(sDelUsed) + g.exe + L"."; break; }
    if (MessageBoxW(g_hMain, q.c_str(), L"Crosshair Overlay", MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON2) != IDYES) return;
    if (!DeleteFileW(g_presets[i].path.c_str())) { Error(T(sErrDelete)); return; }
    ReloadLibrary();
}

// ---------------------------------------------------------------- UI (mise en page ancrée, redimensionnable)
enum { AX = 1, AY = 2, SW = 4, SH = 8 };  // suit le bord droit / bas, s'étire en largeur / hauteur
// Tous les contrôles sont enfants directs de la fenêtre principale (WM_COMMAND inchangé) ; chacun appartient
// à un onglet (page) et n'est visible que sur celui-ci. La barre d'onglets n'occupe que la rangée du haut.
struct LItem { HWND h; int x, y, w, hgt, a, page; };
static std::vector<LItem> g_layout;
static int g_anchor = 0, g_buildPage = kAllPages;

static HWND AddCtl(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id,
                   DWORD ex = 0) {
    HWND hw = CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, 0, 0, 0, 0, g_hMain,
                              (HMENU)(INT_PTR)id, g_hInst, nullptr);
    g_layout.push_back({hw, x, y, w, h, g_anchor, g_buildPage});
    return hw;
}
static HWND Group(const wchar_t* t, int x, int y, int w, int h) { return AddCtl(L"BUTTON", t, BS_GROUPBOX, x, y, w, h, -1); }

static void ShowPage(int p) {
    g_page = std::clamp(p, 0, kPageCount - 1);
    HWND tabs = Ctl(IDC_TABS);
    if (tabs && TabCtrl_GetCurSel(tabs) != g_page) TabCtrl_SetCurSel(tabs, g_page);
    for (auto& it : g_layout)
        if (it.page != kAllPages) ShowWindow(it.h, it.page == g_page ? SW_SHOWNA : SW_HIDE);
    HWND f = GetFocus();
    if (!f || !IsWindowVisible(f)) SetFocus(g_page == kPageEditor ? g_hCanvas : tabs);
}
static HWND Label(const wchar_t* t, int x, int y, int w, int h = 18, int id = -1) {
    return AddCtl(L"STATIC", t, SS_NOPREFIX, x, y, w, h, id);
}
static HWND Button(const wchar_t* t, int id, int x, int y, int w, int h = 26) {
    return AddCtl(L"BUTTON", t, WS_TABSTOP | BS_PUSHBUTTON, x, y, w, h, id);
}
static HWND Check(const wchar_t* t, int id, int x, int y, int w) {
    return AddCtl(L"BUTTON", t, WS_TABSTOP | BS_AUTOCHECKBOX, x, y, w, 20, id);
}
static HWND Spin(int id, int x, int y, int w, int mn, int mx, int val) {
    UILock l;
    HWND e = AddCtl(L"EDIT", L"", WS_TABSTOP | ES_RIGHT | ES_AUTOHSCROLL, x, y, w - 18, 22, id, WS_EX_CLIENTEDGE);
    HWND u = AddCtl(UPDOWN_CLASSW, L"", UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_NOTHOUSANDS, x + w - 18, y, 18, 22,
                    id + kSpinIdOffset);
    SendMessageW(u, UDM_SETBUDDY, (WPARAM)e, 0);
    SendMessageW(u, UDM_SETRANGE32, (WPARAM)mn, (LPARAM)mx);
    SendMessageW(u, UDM_SETPOS32, 0, (LPARAM)val);
    SetInt(id, val);
    return e;
}

static void ApplyFont() {
    if (g_font) DeleteObject(g_font);
    g_font = CreateFontW(-MulDiv(9, (int)g_dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                         CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    for (auto& it : g_layout) SendMessageW(it.h, WM_SETFONT, (WPARAM)g_font, FALSE);
}

static void DoLayout() {
    if (g_layout.empty()) return;
    RECT rc;
    GetClientRect(g_hMain, &rc);
    const int dx = std::max(0, MulDiv(rc.right, 96, (int)g_dpi) - kBaseW);
    const int dy = std::max(0, MulDiv(rc.bottom, 96, (int)g_dpi) - kBaseH);
    HDWP dw = BeginDeferWindowPos((int)g_layout.size());
    for (auto& it : g_layout) {
        const int x = it.x + (it.a & AX ? dx : 0), y = it.y + (it.a & AY ? dy : 0);
        const int w = it.w + (it.a & SW ? dx : 0), h = it.hgt + (it.a & SH ? dy : 0);
        if (dw) dw = DeferWindowPos(dw, it.h, nullptr, S(x), S(y), S(w), S(h), SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (dw) EndDeferWindowPos(dw);
    RedrawWindow(g_hMain, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

static HWND g_tip;  // infobulles (bouton [?], carrés de couleur)
static void AddTip(int id, const wchar_t* text) {
    TOOLINFOW ti{};
    ti.cbSize = sizeof(ti);
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = g_hMain;
    ti.uId = (UINT_PTR)Ctl(id);
    ti.lpszText = (LPWSTR)text;
    SendMessageW(g_tip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
}

static void BuildUI() {
    g_tip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0,
                            0, g_hMain, nullptr, g_hInst, nullptr);

    // --- barre d'onglets (rangée du haut uniquement : les pages sont dessinées sur le fond de la fenêtre)
    g_buildPage = kAllPages;
    g_anchor = SW;
    HWND tabs = AddCtl(WC_TABCONTROLW, L"", WS_TABSTOP, 4, 4, 692, 28, IDC_TABS);
    for (int i = 0; i < kPageCount; ++i) {
        TCITEMW ti{};
        ti.mask = TCIF_TEXT;
        ti.pszText = (LPWSTR)T(i == kPageGeneral ? sTabGeneral : i == kPageEditor ? sTabEditor : sTabSettings);
        TabCtrl_InsertItem(tabs, i, &ti);
    }

    // ================================================================ Général
    g_buildPage = kPageGeneral;
    // --- jeux (colonne gauche)
    g_anchor = SH;
    AddCtl(L"LISTBOX", L"", WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 22, 54, 268, 378, IDC_LIST,
           WS_EX_CLIENTEDGE);
    g_anchor = AY;
    Button(T(sAddExe), IDC_ADD, 22, 438, 118);
    Button(T(sRemove), IDC_REMOVE, 144, 438, 110);
    Button(L"?", IDC_ADDHELP, 258, 438, 32);
    AddCtl(L"STATIC", L"", SS_NOPREFIX | SS_PATHELLIPSIS, 22, 472, 268, 18, IDC_PATH);
    Check(T(sEnabled), IDC_ENABLED, 22, 492, 268);
    Label(T(sOffsetX), 22, 521, 70);
    Spin(IDC_OFFX, 94, 518, 64, -999, 999, 0);
    Label(T(sOffsetY), 170, 521, 20);
    Spin(IDC_OFFY, 192, 518, 64, -999, 999, 0);
    Label(T(sOffsetHint), 22, 546, 268);
    Label(L"", 22, 604, 268, 48, IDC_STATUS);

    // --- crosshair du jeu sélectionné (colonne droite) : aperçu + bibliothèque
    g_anchor = 0;
    AddCtl(L"STATIC", L"", SS_OWNERDRAW, 322, 54, 164, 164, IDC_GPREVIEW, WS_EX_STATICEDGE);
    Button(T(sPickFile), IDC_PICKIMG, 498, 108, 180);
    Button(T(sUseEditor), IDC_USEEDIT, 498, 138, 180);
    Button(T(sToEditor), IDC_TOEDIT, 498, 168, 180);
    g_anchor = SW;
    Label(L"", 498, 56, 180, 44, IDC_GNAME);
    Label(T(sLibPick), 322, 228, 356);
    g_anchor = SW | SH;
    HWND glv = AddCtl(WC_LISTVIEWW, L"",
                      WS_TABSTOP | LVS_ICON | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_AUTOARRANGE | LVS_SHAREIMAGELISTS,
                      322, 248, 356, 402, IDC_GAMELIB, WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(glv, LVS_EX_DOUBLEBUFFER);

    // Group boxes créées en dernier sur chaque page : en bas du z-order, elles ne recouvrent pas les contrôles.
    g_anchor = SH;
    Group(T(sGrpGames), 12, 32, 288, 544);
    g_anchor = AY;
    Group(T(sGrpStatus), 12, 584, 288, 76);
    g_anchor = SW | SH;
    Group(T(sGrpCrosshair), 310, 32, 378, 628);

    // ================================================================ Éditeur
    g_buildPage = kPageEditor;
    // --- barres d'outils
    g_anchor = 0;
    Button(T(sNew), IDC_NEW, 22, 40, 74);
    Button(T(sOpen), IDC_OPEN, 100, 40, 74);
    Button(T(sSave), IDC_SAVE, 178, 40, 96);
    Button(T(sUndo), IDC_UNDO, 278, 40, 74);
    Button(T(sClear), IDC_CLEAR, 356, 40, 74);
    Label(T(sSize), 440, 45, 40);
    Spin(IDC_W, 480, 42, 56, 1, kMaxImageSize, 33);
    Label(L"×", 539, 45, 10);
    Spin(IDC_H, 550, 42, 56, 1, kMaxImageSize, 33);
    Button(T(sApplySize), IDC_RESIZE, 612, 40, 60);

    // Couleurs : clic sur le carré = choisir cette couleur et la modifier ; raccourci affiché à côté.
    AddCtl(L"BUTTON", T(sColor1), WS_TABSTOP | BS_RADIOBUTTON, 22, 77, 78, 20, IDC_SLOT1);
    AddCtl(L"STATIC", L"", SS_SUNKEN | SS_NOTIFY, 102, 75, 22, 22, IDC_SWATCH);
    Label(T(sKey1), 128, 79, 52);
    AddCtl(L"BUTTON", T(sColor2), WS_TABSTOP | BS_RADIOBUTTON, 186, 77, 78, 20, IDC_SLOT2);
    AddCtl(L"STATIC", L"", SS_SUNKEN | SS_NOTIFY, 266, 75, 22, 22, IDC_SWATCH2);
    Label(T(sKey2), 292, 79, 52);
    Label(T(sAlpha), 352, 79, 40);
    Spin(IDC_ALPHA, 392, 76, 58, 0, 255, (int)(Col() >> 24));
    Check(T(sMirrorH), IDC_SYMH, 460, 77, 78);
    Check(T(sMirrorV), IDC_SYMV, 542, 77, 78);

    // --- canevas (s'étire) + infos
    g_anchor = SW | SH;
    g_hCanvas = AddCtl(kCanvasClass, L"", WS_TABSTOP, 22, 108, 470, 390, IDC_CANVAS, WS_EX_CLIENTEDGE);
    g_anchor = AY | SW;
    AddCtl(L"STATIC", L"", SS_NOPREFIX, 22, 502, 470, 18, IDC_INFO);
    g_anchor = AX | AY;
    Check(T(sPreview), IDC_PREVIEW, 502, 500, 184);

    // --- générateur (suit le bord droit)
    g_anchor = AX;
    Label(T(sGenerator), 502, 110, 184);
    Label(T(sLength), 502, 136, 80);
    Spin(IDC_GLEN, 586, 133, 70, 0, 200, g_gen.length);
    Label(T(sThickness), 502, 164, 80);
    Spin(IDC_GTHICK, 586, 161, 70, 1, 64, g_gen.thickness);
    Label(T(sGap), 502, 192, 80);
    Spin(IDC_GGAP, 586, 189, 70, 0, 128, g_gen.gap);
    Label(T(sOutline), 502, 220, 80);
    Spin(IDC_GOUT, 586, 217, 70, 0, 16, g_gen.outline);
    Check(T(sCenterDot), IDC_GDOT, 502, 246, 184);
    Check(T(sTStyle), IDC_GT, 502, 268, 184);
    Label(T(sOutlineColor), 502, 297, 110);
    AddCtl(L"STATIC", L"", SS_SUNKEN | SS_NOTIFY, 614, 294, 24, 24, IDC_GOUTSWATCH);
    Button(T(sGenerate), IDC_GEN, 502, 328, 184, 30);
    Label(T(sEditorHelp), 502, 366, 184, 130);

    // --- bibliothèque (en bas, s'étire en largeur)
    g_anchor = AY;
    Label(T(sLibEdit), 22, 527, 420);
    g_anchor = AX | AY;
    Button(T(sLibAdd), IDC_LIBADD, 446, 522, 130, 24);
    Button(T(sLibDir), IDC_LIBDIR, 580, 522, 106, 24);
    g_anchor = AY | SW;
    HWND lv = AddCtl(WC_LISTVIEWW, L"",
                     WS_TABSTOP | LVS_ICON | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_AUTOARRANGE | LVS_SHAREIMAGELISTS,
                     22, 550, 664, 112, IDC_LIBRARY, WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(lv, LVS_EX_DOUBLEBUFFER);

    // ================================================================ Paramètres
    g_buildPage = kPageSettings;
    g_anchor = 0;
    Label(T(sShowHide), 22, 57, 190);
    AddCtl(HOTKEY_CLASSW, L"", WS_TABSTOP, 216, 54, 130, 22, IDC_HOTKEY, WS_EX_CLIENTEDGE);
    Button(T(sApply), IDC_HOTKEYAPPLY, 352, 53, 80, 24);
    g_anchor = SW;
    Label(T(sShortcutsInfo), 22, 86, 656, 76);
    g_anchor = 0;
    Check(T(sStartup), IDC_STARTUP, 22, 202, 400);
    Check(T(sStartMin), IDC_STARTMIN, 22, 226, 400);
    Button(T(sQuit), IDC_QUIT, 22, 250, 300, 22);
    Label(T(sLangLabel), 22, 309, 150);
    HWND lang = AddCtl(WC_COMBOBOXW, L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 176, 306, 160, 200, IDC_LANG);
    for (const wchar_t* n : kLangNames) SendMessageW(lang, CB_ADDSTRING, 0, (LPARAM)n);
    g_anchor = SW;
    Group(T(sGrpShortcuts), 12, 32, 676, 140);
    Group(T(sGrpSystem), 12, 180, 676, 98);
    Group(T(sGrpLanguage), 12, 286, 676, 58);
    g_anchor = 0;
    g_buildPage = kAllPages;

    {
        UILock l;
        SendMessageW(lang, CB_SETCURSEL, g_lang, 0);
    }
    SendMessageW(Ctl(IDC_HOTKEY), HKM_SETHOTKEY, g_hotkey, 0);
    SetCheck(IDC_STARTUP, StartupEnabled());
    SetCheck(IDC_STARTMIN, g_startMin);
    SetCheck(IDC_PREVIEW, g_preview);
    SetCheck(IDC_GDOT, g_gen.dot);
    SetCheck(IDC_GT, g_gen.tstyle);
    SetCheck(IDC_SYMH, true);
    SetCheck(IDC_SYMV, true);
    SelectSlot(g_slot);
    AddTip(IDC_ADDHELP, T(sHelpTip));
    AddTip(IDC_SWATCH, T(sKey1));
    AddTip(IDC_SWATCH2, T(sKey2));
    ApplyFont();
    DoLayout();
    ShowPage(g_page);
}

// Changement de langue : l'interface est recréée en gardant l'état (profil sélectionné, onglet, réglages).
static void RebuildUI() {
    const int sel = SelGame();
    ReadGenParams();
    const bool symH = Checked(IDC_SYMH), symV = Checked(IDC_SYMV);
    for (auto& it : g_layout) DestroyWindow(it.h);
    g_layout.clear();
    if (g_tip) DestroyWindow(g_tip);
    g_tip = nullptr;
    BuildUI();
    SetCheck(IDC_SYMH, symH);
    SetCheck(IDC_SYMV, symV);
    ReloadLibrary();
    EditorChanged(true);
    RefreshGameList(sel);
    g_lastStatus.clear();
    UpdateOverlay();
    SetFocus(g_page == kPageSettings ? Ctl(IDC_LANG) : Ctl(IDC_TABS));
}

static void FitWindowToDpi() {
    RECT r{0, 0, S(kBaseW), S(kBaseH)};
    AdjustWindowRectExForDpi(&r, (DWORD)GetWindowLongPtrW(g_hMain, GWL_STYLE), FALSE, 0, g_dpi);
    SetWindowPos(g_hMain, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

// F11 : plein écran sans bordure sur le moniteur courant, et retour.
static void ToggleFullscreen() {
    const DWORD st = (DWORD)GetWindowLongPtrW(g_hMain, GWL_STYLE);
    if (!g_fullscreen) {
        MONITORINFO mi{sizeof(mi)};
        g_wpPrev.length = sizeof(g_wpPrev);
        if (!GetWindowPlacement(g_hMain, &g_wpPrev) ||
            !GetMonitorInfoW(MonitorFromWindow(g_hMain, MONITOR_DEFAULTTOPRIMARY), &mi))
            return;
        g_fullscreen = true;
        SetWindowLongPtrW(g_hMain, GWL_STYLE, st & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(g_hMain, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    } else {
        g_fullscreen = false;
        SetWindowLongPtrW(g_hMain, GWL_STYLE, st | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(g_hMain, &g_wpPrev);
        SetWindowPos(g_hMain, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
}

// ---------------------------------------------------------------- zone de notification
static void TrayAdd() {
    g_nid = NOTIFYICONDATAW{};
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_hMain;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY;
    g_nid.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_APP));
    wcscpy(g_nid.szTip, L"Crosshair Overlay");
    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

static void ShowMain() {
    static bool shownOnce = false;
    if (!IsWindowVisible(g_hMain)) ShowWindow(g_hMain, !shownOnce && g_winMax ? SW_SHOWMAXIMIZED : SW_SHOW);
    if (IsIconic(g_hMain)) ShowWindow(g_hMain, SW_RESTORE);
    shownOnce = true;
    SetForegroundWindow(g_hMain);
}

static void TrayMenu() {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, IDM_SHOW, T(sTrayOpen));
    const std::wstring tog = T(sTrayShow) + HotkeyText();
    AppendMenuW(m, MF_STRING | (g_ovVisible ? MF_CHECKED : 0), IDM_TOGGLE, tog.c_str());
    // Changement rapide du crosshair du jeu lancé (sinon du profil sélectionné).
    g_trayTarget = -1;
    for (const auto& r : g_running)
        if ((g_trayTarget = FindGame(r.exe)) >= 0) break;
    if (g_trayTarget < 0) g_trayTarget = SelGame();
    if (g_trayTarget >= 0 && !g_presets.empty()) {
        HMENU sub = CreatePopupMenu();
        const int cur = PresetOfPath(ResolvePath(g_games[g_trayTarget].image));
        for (size_t i = 0; i < g_presets.size() && i < 500; ++i)
            AppendMenuW(sub, MF_STRING | ((int)i == cur ? MF_CHECKED : 0), IDM_PRESET + i, g_presets[i].name.c_str());
        const std::wstring t = T(sTrayCrosshairOf) + g_games[g_trayTarget].exe;
        AppendMenuW(m, MF_POPUP, (UINT_PTR)sub, t.c_str());
    }
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, IDM_QUIT, T(sTrayQuit));
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(g_hMain);
    TrackPopupMenu(m, TPM_RIGHTBUTTON, p.x, p.y, 0, g_hMain, nullptr);
    PostMessageW(g_hMain, WM_NULL, 0, 0);
    DestroyMenu(m);
}

// ---------------------------------------------------------------- commandes
static bool PickColor(uint32_t& c) {
    CHOOSECOLORW cc{sizeof(cc)};
    cc.hwndOwner = g_hMain;
    cc.rgbResult = ToColorRef(c);
    cc.lpCustColors = g_customColors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return false;
    c = FromColorRef(cc.rgbResult, c >> 24);
    return true;
}

static void OnCommand(int id, int code) {
    const int gi = SelGame();
    if (code == EN_CHANGE) {
        if (g_uiLock) return;
        if ((id == IDC_OFFX || id == IDC_OFFY) && gi >= 0) {
            (id == IDC_OFFX ? g_games[gi].offX : g_games[gi].offY) = std::clamp(GetInt(id, 0), -999, 999);
            SaveConfig();
            UpdateOverlay();
        } else if (id == IDC_ALPHA) {
            const uint32_t a = (uint32_t)std::clamp(GetInt(IDC_ALPHA, 255), 0, 255);
            Col() = (Col() & 0x00FFFFFF) | (a << 24);
        }
        return;
    }
    if (id == IDC_LIST) {
        if (code == LBN_SELCHANGE) ShowGameDetails();
        return;
    }
    if (id == IDC_LANG) {
        if (code == CBN_SELCHANGE && !g_uiLock) {
            const int k = (int)SendMessageW(Ctl(IDC_LANG), CB_GETCURSEL, 0, 0);
            if (k >= 0 && k < kLangCount && k != g_lang) {
                g_lang = k;
                g_imageLangFr = g_lang == kLangFr;
                SaveConfig();
                PostMessageW(g_hMain, WM_REBUILDUI, 0, 0);  // pas de destruction du combo pendant sa propre notification
            }
        }
        return;
    }
    if (id == IDC_SWATCH || id == IDC_SWATCH2) {  // clic sur le carré : choisir cette couleur et la modifier
        if (code != STN_CLICKED) return;
        SelectSlot(id == IDC_SWATCH2);
        if (PickColor(Col())) RefreshSwatches();
        SaveConfig();
        return;
    }
    if (id == IDC_GOUTSWATCH) {
        if (code == STN_CLICKED && PickColor(g_outlineColor)) {
            g_outlineColor |= 0xFF000000;
            RefreshSwatches();
            SaveConfig();
        }
        return;
    }
    if (code != BN_CLICKED) return;
    switch (id) {
    case IDC_ADD: AddGame(); break;
    case IDC_ADDHELP: MessageBoxW(g_hMain, T(sNotice), T(sNoticeTitle), MB_ICONINFORMATION); break;
    case IDC_REMOVE:
        if (gi >= 0) {
            g_games.erase(g_games.begin() + gi);
            SaveConfig();
            RefreshGameList(std::min(gi, (int)g_games.size() - 1));
            Rescan();
        }
        break;
    case IDC_ENABLED:
        if (gi >= 0) { g_games[gi].enabled = Checked(IDC_ENABLED); SaveConfig(); Rescan(); }
        break;
    case IDC_PICKIMG:
        if (gi >= 0) {
            std::wstring p;
            if (!OpenFileDlg(p, T(sFilterImg), g_presetDir, false)) break;
            Image test;
            std::wstring err;
            if (!ImageLoad(p, test, &err)) { Error(p + L"\n" + err); break; }
            SetGameImage(gi, p);
        }
        break;
    case IDC_USEEDIT:
        if (gi >= 0 && AssignEditorImage(gi)) { SaveConfig(); RefreshGameCrosshair(); UpdateOverlay(); }
        break;
    case IDC_TOEDIT:
        if (gi >= 0 && !g_games[gi].image.empty()) {
            LoadIntoEditor(ResolvePath(g_games[gi].image));
            ShowPage(kPageEditor);
            SaveConfig();
        }
        break;
    case IDC_HOTKEYAPPLY: {
        const WORD old = g_hotkey;
        g_hotkey = (WORD)SendMessageW(Ctl(IDC_HOTKEY), HKM_GETHOTKEY, 0, 0);
        if (!RegisterToggleHotkey()) {
            Error(T(sErrHotkey));
            g_hotkey = old;
            RegisterToggleHotkey();
            SendMessageW(Ctl(IDC_HOTKEY), HKM_SETHOTKEY, g_hotkey, 0);
        }
        SaveConfig();
        g_lastStatus.clear();
        UpdateOverlay();
        break;
    }
    case IDC_STARTUP:
        if (!SetStartup(Checked(IDC_STARTUP))) Error(T(sErrStartup));
        SetCheck(IDC_STARTUP, StartupEnabled());
        break;
    case IDC_STARTMIN: g_startMin = Checked(IDC_STARTMIN); SaveConfig(); break;
    case IDC_PREVIEW: g_preview = Checked(IDC_PREVIEW); UpdateOverlay(); break;
    case IDC_QUIT: DestroyWindow(g_hMain); break;
    case IDC_NEW:
        PushUndo();
        g_edit.create(std::clamp(GetInt(IDC_W, 33), 1, kMaxImageSize), std::clamp(GetInt(IDC_H, 33), 1, kMaxImageSize));
        EditorChanged(true);
        break;
    case IDC_OPEN: {
        std::wstring p;
        if (OpenFileDlg(p, T(sFilterImg), g_presetDir, false)) LoadIntoEditor(p);
        break;
    }
    case IDC_SAVE: {
        CreateDirectoryW(g_chDir.c_str(), nullptr);
        std::wstring p;
        if (!OpenFileDlg(p, T(sFilterSave), g_chDir, true, L"bmp")) break;
        std::wstring err;
        if (!ImageSave(p, g_edit, &err)) Error(err);
        else if (FileExists(g_presetDir) && _wcsnicmp(p.c_str(), g_presetDir.c_str(), g_presetDir.size()) == 0)
            ReloadLibrary();
        break;
    }
    case IDC_UNDO: Undo(); break;
    case IDC_CLEAR:
        PushUndo();
        std::fill(g_edit.px.begin(), g_edit.px.end(), 0u);
        EditorChanged(false);
        break;
    case IDC_RESIZE:
        PushUndo();
        ImageResizeCanvas(g_edit, GetInt(IDC_W, g_edit.w), GetInt(IDC_H, g_edit.h));
        EditorChanged(true);
        break;
    case IDC_SLOT1: SelectSlot(0); SaveConfig(); break;
    case IDC_SLOT2: SelectSlot(1); SaveConfig(); break;
    case IDC_GEN: {
        Image out;
        GenerateCrosshair(ReadGenParams(), out);
        PushUndo();
        g_edit = std::move(out);
        EditorChanged(true);
        SaveConfig();
        break;
    }
    case IDC_LIBADD: LibraryAdd(); break;
    case IDC_LIBDIR:
        CreateDirectoryW(g_chDir.c_str(), nullptr);
        CreateDirectoryW(g_presetDir.c_str(), nullptr);
        ShellExecuteW(g_hMain, L"open", g_presetDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        break;
    }
}

// ---------------------------------------------------------------- fenêtre principale
static LRESULT CALLBACK MainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == g_msgTaskbarCreated && m) { TrayAdd(); return 0; }
    switch (m) {
    case WM_COMMAND:
        if (!l && HIWORD(w) == 0) {  // menu de la zone de notification
            const int id = LOWORD(w);
            switch (id) {
            case IDM_SHOW: ShowMain(); return 0;
            case IDM_TOGGLE: ToggleOverlay(); return 0;
            case IDM_QUIT: DestroyWindow(h); return 0;
            }
            if (id >= IDM_PRESET && id < IDM_PRESET + (int)g_presets.size()) {
                SetGameImage(g_trayTarget, g_presets[id - IDM_PRESET].path);
                return 0;
            }
        }
        OnCommand(LOWORD(w), HIWORD(w));
        return 0;
    case WM_NOTIFY: {
        const NMHDR* nh = (const NMHDR*)l;
        if (nh->idFrom == IDC_TABS && nh->code == TCN_SELCHANGE) {
            ShowPage(TabCtrl_GetCurSel(nh->hwndFrom));
            SaveConfig();
        } else if (nh->idFrom == IDC_GAMELIB) {
            const int gi = SelGame();
            if (nh->code == LVN_ITEMCHANGED && !g_uiLock && gi >= 0) {  // clic ou flèches : crosshair du jeu
                const auto* nv = (const NMLISTVIEW*)l;
                if ((nv->uChanged & LVIF_STATE) && (nv->uNewState & LVIS_SELECTED) && !(nv->uOldState & LVIS_SELECTED) &&
                    nv->iItem >= 0 && nv->iItem < (int)g_presets.size())
                    SetGameImage(gi, g_presets[nv->iItem].path);
            } else if (nh->code == NM_CLICK && ((const NMITEMACTIVATE*)l)->iItem < 0) {
                RefreshGameCrosshair();  // clic dans le vide : on garde la sélection du crosshair actuel
            }
        } else if (nh->idFrom == IDC_LIBRARY) {
            if (nh->code == NM_CLICK) {
                const int i = ((const NMITEMACTIVATE*)l)->iItem;
                if (i >= 0 && i < (int)g_presets.size()) LoadIntoEditor(g_presets[i].path);
            } else if (nh->code == LVN_KEYDOWN && ((const NMLVKEYDOWN*)l)->wVKey == VK_DELETE) {
                LibraryDelete();
            }
        }
        break;
    }
    case WM_DRAWITEM: {
        const auto* d = (const DRAWITEMSTRUCT*)l;
        if (d->CtlID == IDC_GPREVIEW) { DrawGamePreview(d); return TRUE; }
        break;
    }
    case WM_SETCURSOR: {  // carrés de couleur cliquables
        HWND c = (HWND)w;
        if (c && (c == Ctl(IDC_SWATCH) || c == Ctl(IDC_SWATCH2) || c == Ctl(IDC_GOUTSWATCH))) {
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return TRUE;
        }
        break;
    }
    case WM_REBUILDUI: RebuildUI(); return 0;
    case WM_CTLCOLORSTATIC: {
        HWND c = (HWND)l;
        const int k = c == Ctl(IDC_SWATCH) ? 0 : c == Ctl(IDC_SWATCH2) ? 1 : c == Ctl(IDC_GOUTSWATCH) ? 2 : -1;
        if (k >= 0) {
            if (g_brSwatch[k]) DeleteObject(g_brSwatch[k]);
            g_brSwatch[k] = CreateSolidBrush(ToColorRef(k < 2 ? g_colors[k] : g_outlineColor));
            return (LRESULT)g_brSwatch[k];
        }
        break;
    }
    case WM_GETMINMAXINFO: {
        auto* mm = (MINMAXINFO*)l;
        RECT r{0, 0, S(kBaseW), S(kBaseH)};
        AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, g_dpi);
        MONITORINFO mi{sizeof(mi)};
        GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi);
        // Taille minimale = mise en page de référence, sans dépasser l'écran (petits écrans / gros zoom).
        mm->ptMinTrackSize.x = std::min<LONG>(r.right - r.left, mi.rcWork.right - mi.rcWork.left);
        mm->ptMinTrackSize.y = std::min<LONG>(r.bottom - r.top, mi.rcWork.bottom - mi.rcWork.top);
        return 0;
    }
    case WM_SIZE:
        if (w != SIZE_MINIMIZED) DoLayout();
        return 0;
    case WM_HOTKEY:
        if (w == kHotkeyId) ToggleOverlay();
        return 0;
    case WM_TIMER:
        if (w == kTimerId) {
            if (++g_tick % kScanEvery == 0) ScanProcesses();
            RefreshGameWindow();
            UpdateOverlay();
        }
        return 0;
    case WM_TRAY:
        if (l == WM_LBUTTONDBLCLK || l == WM_LBUTTONUP) ShowMain();
        else if (l == WM_RBUTTONUP) TrayMenu();
        return 0;
    case WM_SHOWME: ShowMain(); return 0;
    case WM_ACTIVATE: UpdateOverlay(); break;
    case WM_DPICHANGED: {
        g_dpi = HIWORD(w);
        ApplyFont();
        ReloadLibrary();  // vignettes à la nouvelle taille
        const RECT* r = (const RECT*)l;
        SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        DoLayout();
        return 0;
    }
    case WM_CLOSE:
        ShowWindow(h, SW_HIDE);
        if (!g_trayHintShown) {
            g_trayHintShown = true;
            g_nid.uFlags = NIF_INFO;
            wcscpy(g_nid.szInfoTitle, L"Crosshair Overlay");
            wcsncpy(g_nid.szInfo, T(sTrayHint), ARRAYSIZE(g_nid.szInfo) - 1);
            g_nid.dwInfoFlags = NIIF_INFO;
            Shell_NotifyIconW(NIM_MODIFY, &g_nid);
        }
        UpdateOverlay();
        return 0;
    case WM_QUERYENDSESSION: return TRUE;
    case WM_ENDSESSION:
        if (w) {
            SaveConfig();
            CreateDirectoryW(g_chDir.c_str(), nullptr);
            if (!g_edit.empty()) ImageSave(g_chDir + L"\\_editeur.bmp", g_edit);
        }
        return 0;
    case WM_DESTROY:
        KillTimer(h, kTimerId);
        if (g_hookFg) UnhookWinEvent(g_hookFg);
        if (g_hookMin) UnhookWinEvent(g_hookMin);
        UnregisterHotKey(h, kHotkeyId);
        g_nid.uFlags = 0;
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        SaveConfig();
        CreateDirectoryW(g_chDir.c_str(), nullptr);
        if (!g_edit.empty()) ImageSave(g_chDir + L"\\_editeur.bmp", g_edit);
        DestroyWindow(g_hOverlay);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static LRESULT CALLBACK OverlayProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(h, m, w, l);
}

// Saisie en cours dans un champ texte / raccourci : les touches 1, 2, Ctrl+Z gardent leur sens normal.
static bool TypingInField() {
    wchar_t cls[32] = L"";
    GetClassNameW(GetFocus(), cls, 32);
    return _wcsicmp(cls, L"Edit") == 0 || _wcsicmp(cls, HOTKEY_CLASSW) == 0;
}

// Raccourcis de la fenêtre. Les touches 1 et 2 sont reconnues par leur position physique (scan code
// de la rangée du haut) et sur le pavé numérique : marche en QWERTY, AZERTY, QWERTZ... sans réglage.
static bool HandleAppKey(const MSG& msg) {
    if (msg.message != WM_KEYDOWN || !(msg.hwnd == g_hMain || IsChild(g_hMain, msg.hwnd))) return false;
    if (msg.wParam == VK_F11) { ToggleFullscreen(); return true; }
    const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0, alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (ctrl && msg.wParam == VK_TAB) {  // Ctrl+Tab / Ctrl+Maj+Tab : onglet suivant / précédent
        const bool back = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        ShowPage((g_page + (back ? kPageCount - 1 : 1)) % kPageCount);
        SaveConfig();
        return true;
    }
    if (g_page != kPageEditor || TypingInField()) return false;  // 1, 2, Ctrl+Z : raccourcis de l'éditeur
    if (ctrl && msg.wParam == 'Z') { Undo(); return true; }
    if (ctrl || alt) return false;
    const UINT sc = (UINT)(msg.lParam >> 16) & 0xFF;
    const bool ext = ((msg.lParam >> 24) & 1) != 0;
    int slot = -1;
    if ((sc == 0x02 && !ext) || msg.wParam == VK_NUMPAD1) slot = 0;
    else if ((sc == 0x03 && !ext) || msg.wParam == VK_NUMPAD2) slot = 1;
    if (slot < 0) return false;
    SelectSlot(slot);
    SaveConfig();
    return true;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR cmdLine, int nShow) {
    g_hInst = hInst;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);  // déjà fait par le manifeste
    const bool trayArg = cmdLine && wcsstr(cmdLine, L"/tray");

    HANDLE mtx = CreateMutexW(nullptr, TRUE, L"Local\\CrosshairOverlay_SingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND other = FindWindowW(kMainClass, nullptr)) PostMessageW(other, WM_SHOWME, 0, 0);
        return 0;
    }

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES | ICC_UPDOWN_CLASS | ICC_HOTKEY_CLASS |
                                              ICC_LISTVIEW_CLASSES | ICC_USEREX_CLASSES | ICC_TAB_CLASSES |
                                              ICC_BAR_CLASSES};
    InitCommonControlsEx(&icc);

    wchar_t mod[MAX_PATH * 4];
    GetModuleFileNameW(nullptr, mod, ARRAYSIZE(mod));
    g_exeDir = mod;
    g_exeDir.resize(g_exeDir.find_last_of(L'\\'));
    g_iniPath = g_exeDir + L"\\crosshair.ini";
    g_chDir = g_exeDir + L"\\crosshairs";
    g_presetDir = g_chDir + L"\\presets";
    LoadConfig();
    SeedPresets();

    for (auto& c : g_customColors) c = RGB(255, 255, 255);
    g_customColors[0] = RGB(0, 255, 0);
    g_customColors[1] = RGB(0, 255, 255);
    g_customColors[2] = RGB(255, 0, 255);
    g_customColors[3] = RGB(255, 255, 0);
    g_customColors[4] = RGB(255, 0, 0);

    HICON icon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP));
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = MainProc;
    wc.hInstance = hInst;
    wc.hIcon = wc.hIconSm = icon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = kMainClass;
    RegisterClassExW(&wc);

    WNDCLASSEXW oc{sizeof(oc)};
    oc.lpfnWndProc = OverlayProc;
    oc.hInstance = hInst;
    oc.lpszClassName = kOverlayClass;
    RegisterClassExW(&oc);

    WNDCLASSEXW cc{sizeof(cc)};
    cc.style = CS_HREDRAW | CS_VREDRAW;
    cc.lpfnWndProc = CanvasProc;
    cc.hInstance = hInst;
    cc.hCursor = LoadCursorW(nullptr, IDC_CROSS);
    cc.lpszClassName = kCanvasClass;
    RegisterClassExW(&cc);

    // Overlay : layered (alpha par pixel), click-through, toujours au-dessus, jamais actif, absent d'Alt+Tab.
    g_hOverlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                 kOverlayClass, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, hInst, nullptr);

    g_hMain = CreateWindowExW(0, kMainClass, L"Crosshair Overlay", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                              kBaseW, kBaseH, nullptr, nullptr, hInst, nullptr);
    if (!g_hMain || !g_hOverlay) return 1;
    g_dpi = GetDpiForWindow(g_hMain);
    FitWindowToDpi();
    // Position / taille de la dernière session, si elle tombe encore sur un écran.
    if (g_hasWinRect && MonitorFromRect(&g_winRect, MONITOR_DEFAULTTONULL)) {
        WINDOWPLACEMENT wp{sizeof(wp)};
        wp.showCmd = SW_HIDE;
        wp.rcNormalPosition = g_winRect;
        SetWindowPlacement(g_hMain, &wp);
        g_dpi = GetDpiForWindow(g_hMain);
    }
    BuildUI();
    ReloadLibrary();

    // Crosshair de l'éditeur : dernière session, sinon un crosshair par défaut.
    if (!ImageLoad(g_chDir + L"\\_editeur.bmp", g_edit) || g_edit.w > kMaxImageSize || g_edit.h > kMaxImageSize)
        GenerateCrosshair(ReadGenParams(), g_edit);
    EditorChanged(true);
    RefreshGameList(g_games.empty() ? -1 : 0);

    g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    TrayAdd();
    if (StartupEnabled()) SetStartup(true);  // l'exe a pu être déplacé : met à jour la cible du raccourci

    // Détection : scan léger des processus (Toolhelp, 1 fois/s) + événements système hors-processus
    // pour suivre le premier plan. Aucune injection, aucun handle ouvert sur le jeu.
    g_hookFg = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, WinEventProc, 0, 0,
                               WINEVENT_OUTOFCONTEXT);
    g_hookMin = SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND, nullptr, WinEventProc, 0, 0,
                                WINEVENT_OUTOFCONTEXT);
    SetTimer(g_hMain, kTimerId, kTimerMs, nullptr);

    if (!g_startMin && !trayArg) ShowMain();
    Rescan();
    if (!RegisterToggleHotkey()) SetStatus(T(sStHotkeyTaken));

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (HandleAppKey(msg)) continue;
        if (IsDialogMessageW(g_hMain, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (g_font) DeleteObject(g_font);
    for (HBRUSH b : g_brSwatch)
        if (b) DeleteObject(b);
    if (g_il) ImageList_Destroy(g_il);
    CoUninitialize();
    if (mtx) CloseHandle(mtx);
    (void)nShow;
    return 0;
}
