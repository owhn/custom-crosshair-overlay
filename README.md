# Crosshair Overlay

Crosshair overlay for Windows 10/11. It's a single ~320 KB `.exe`, written in pure Win32 and WIC, with no external DLLs.

Direct link to pre-release : https://github.com/owhn/custom-crosshair-overlay/releases


- The image is shown **at its native size, pixel for pixel**, centered on the game area.
- **One profile per `.exe`**, like RTSS: the crosshair **shows up automatically when the game is launched and hides when it closes**. The global ON/OFF hotkey can show or hide it at any time.
- A built-in **crosshair library with previews** lets you switch crosshairs in one click (from the General tab, or from the tray icon menu while playing).
- A **pixel editor** is built in, with a parametric generator (length, thickness, gap, outline, dot, T-style) and two brush colors switched with keys **1** and **2**.
- Supported formats: 24/32-bit BMP (built-in reader), PNG, GIF, ICO, TIFF and JPG via WIC.
- Near-zero resource usage. The image is pushed to the compositor (DWM) only once. After that, a light 250 ms tick follows the game window, and the process list is scanned once per second.

> The interface is in English by default. French is available under **Settings → Language**.

## Usage

The window has three tabs: **General** (games and their crosshair), **Editor** (pixel editor) and **Settings** (hotkey, startup, language).

1. Put `CrosshairOverlay.exe` in a folder you can write to, **not** in `Program Files`. `crosshair.ini` and the `crosshairs\` folder are created next to it. On first launch, `crosshairs\presets\` is filled with a few ready-made crosshairs.
2. In **General**, click **Add an .exe…** and pick the game's executable. The crosshair currently in the editor is assigned to it. The **[?]** button next to it explains how to find a game's `.exe`.
3. Pick the game's crosshair in the **Saved crosshairs** list: the large preview shows it as it will look. **Other file…** picks any image, **Use the editor's crosshair** takes the one you just drew, and **Edit in the editor →** opens it in the Editor tab.
4. Set the game to **borderless windowed** mode and launch it: the crosshair appears. It disappears when the game closes.
5. If the center is off by 1 px compared to the game's own reticle, fix it with **Offset X/Y**.

### Finding a game's `.exe`

This is what the **[?]** button shows. Launch the game, then open Task Manager (**Ctrl+Shift+Esc**). Right-click the game and choose **Go to details**: the highlighted line is the `.exe` name. Right-click that line, then **Open file location**: Explorer opens the folder you need to browse to in **Add an .exe…**.

Some games run several processes (for example `VALORANT.exe` and `VALORANT-Win64-Shipping.exe`). The crosshair follows the one that owns a visible window, so adding both does no harm.

### Show / hide

- The crosshair is shown **while a profiled game is running** (and its window isn't minimized), even if you alt-tab out.
- The global hotkey (**Ctrl+F12** by default, set in **Settings → Shortcuts**) toggles it by hand. With no game running, it shows the selected profile's crosshair in the middle of the screen.
- When a game starts or closes, manual mode is reset and the app goes back to automatic behavior.

### Window and startup

- The window can be resized and maximized. **F11** switches it to full screen and **Ctrl+Tab** moves to the next tab. Its size, position and last tab are remembered.
- **Settings → Launch at Windows startup** creates a shortcut in `shell:startup`, which starts the app straight into the notification area.
- Closing the window minimizes it to the notification area. To quit, right-click the icon and choose **Quit**, or use the **Quit** button in Settings. The same menu can show/hide the crosshair and switch the running game's crosshair.

### Editor

| Action | Input |
|---|---|
| Draw / erase | Left click / right click |
| Eyedropper | Ctrl + click |
| Undo | Ctrl + Z |
| Brush color 1 / 2 | **1** / **2** (top row or numpad), shown next to each color |
| Edit a color | Click its color square (also works for the generator's outline color) |

Keys 1 and 2 are read by their physical position, so they work on any keyboard layout (QWERTY, AZERTY, QWERTZ…) with no setup. They only act while the Editor tab is open. The **Mirror ↔/↕** options draw symmetrically, and **Preview at screen center** shows the drawing as an overlay while you work.

The **Library** row at the bottom shows every crosshair in `crosshairs\presets\`. Click one to open it in the editor. **Save to library…** saves the current drawing into the library. Press **Delete** to remove the selected one. You can also drop your own images into that folder.

### Pixel notes

- **An odd size (e.g. 15×15) gives a true center pixel.** With an even size, the center falls between two pixels and you need to adjust with the offset.
- In 24-bit BMPs, **pure magenta (255,0,255) = transparent**. The 32-bit BMPs saved by the editor contain a real alpha channel (V4 header), which GIMP, Paint.NET, Pillow and ImageMagick read correctly.
- Crosshairs are hot-reloaded: if you edit the profile's image in another program while the game is running, the overlay updates on its own.

## Limitations (read before testing)

- **Exclusive fullscreen does not work.** No external window can be drawn on top of it, so borderless windowed mode is required. Getting around that would mean injecting code into the game like RTSS does, which is deliberately ruled out here to avoid bans.
- **Latency may increase slightly.** A window on top of the game can prevent DWM's "independent flip" mode. The effect has not been measured: compare with PresentMon if it matters to you.
- **Anti-cheat:** no injection, no memory reading, no keyboard hook (only `RegisterHotKey` and out-of-process `SetWinEventHook`). Game detection only lists process names (Toolhelp) and never opens a handle on the game. This greatly reduces the risk but doesn't remove it: some publishers (The Finals, for example) have already banned players for external crosshairs. Check each competitive game's rules.
- DPI is handled as Per-Monitor V2 through the manifest. This is essential: without it, Windows would stretch the overlay at 125/150% and the crosshair would be blurry.

## Building

| Tool | Command |
|---|---|
| MinGW-w64 on Windows (WinLibs, MSYS2) | `mingw32-make` (or `make`) |
| MinGW-w64 cross-compiling from Linux | `make` |
| MSVC without CMake | `build.bat` from the *x64 Native Tools Command Prompt* |
| CMake (MSVC or MinGW) | `cmake -B build && cmake --build build --config Release` |

The quickest native setup is `winget install BrechtSanders.WinLibs.POSIX.UCRT`. Everything is linked statically, so the resulting `.exe` runs on its own with no runtime to install. `make test` runs the unit tests for the generator and BMP I/O.

## Layout

```
src/main.cpp    UI (tabs), layered overlay, game detection, profiles, library, INI config
src/strings.h   UI text, English (default) and French
src/image.cpp   built-in BMP + WIC, generator, canvas resizing
src/app.rc      icon, manifest (DPI PMv2, Common Controls v6), version info
```

## Test status

- **Not yet tested since the tabbed, bilingual UI:** the new layout (General / Editor / Settings), switching language, and click-to-edit color squares. It builds with 0 warnings and the unit tests pass.
- **Tested on Windows 11 (previous UI):** native build (WinLibs GCC 16, 0 warnings), unit tests, the UI (layout, resizing/maximizing, library and previews, colors 1/2, startup shortcut), and automatic show/hide when a profiled `.exe` starts and closes, plus the ON/OFF hotkey.
- **Not yet tested:** in an actual game (center alignment, behavior with anti-cheat), and at DPI scaling other than 100%.
