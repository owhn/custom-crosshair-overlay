# MinGW-w64 : natif sous Windows (WinLibs / MSYS2 : mingw32-make ou make) ou cross-compilation depuis Linux
ifeq ($(OS),Windows_NT)
  CROSS ?=
  # mingw32-make sans sh : les commandes passent par cmd.exe (qui développe %OS%, contrairement à sh)
  ifeq ($(shell echo %OS%),Windows_NT)
    CMDSHELL = 1
  endif
endif
CROSS   ?= x86_64-w64-mingw32-
CXX      = $(CROSS)g++
WINDRES  = $(CROSS)windres
CXXFLAGS = -std=c++17 -Os -Wall -Wextra -Wno-missing-field-initializers -municode -DUNICODE -D_UNICODE \
           -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti -fno-asynchronous-unwind-tables
LDFLAGS  = -municode -mwindows -static -s -Wl,--gc-sections
LIBS     = -lcomctl32 -lcomdlg32 -lshell32 -lole32 -lwindowscodecs -luuid -lgdi32 -luser32
OUT      = CrosshairOverlay.exe

ifdef CMDSHELL
  MKBUILD  = if not exist build mkdir build
  CLEANCMD = if exist build rmdir /s /q build & if exist $(OUT) del /q $(OUT)
  RUNTEST  = build\test_image.exe
  NULLDEV  = NUL
else
  MKBUILD  = mkdir -p build
  CLEANCMD = rm -rf build $(OUT)
  RUNTEST  = ./build/test_image
  # Sous Windows avec un shell sh (Git Bash, MSYS2), g++ reste natif : il ne connaît pas /dev/null mais NUL
  ifeq ($(OS),Windows_NT)
    NULLDEV = NUL
  else
    NULLDEV = /dev/null
  endif
endif

all: $(OUT)

build/%.o: src/%.cpp src/image.h src/resource.h src/strings.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/app.res.o: src/app.rc src/app.manifest src/app.ico src/resource.h | build
	$(WINDRES) -I src $< -O coff -o $@

# Certaines toolchains (WinLibs...) lient d'office un default-manifest.o en en-US qui entre en conflit avec
# src/app.manifest (".rsrc merge failure: multiple non-default manifests"). -Bbuild/ fait trouver à gcc
# un default-manifest.o vide à la place.
build/default-manifest.o: | build
	$(CXX) -x c -c $(NULLDEV) -o $@

$(OUT): build/main.o build/image.o build/app.res.o build/default-manifest.o
	$(CXX) -Bbuild/ build/main.o build/image.o build/app.res.o -o $@ $(LDFLAGS) $(LIBS)

build:
	$(MKBUILD)

clean:
	$(CLEANCMD)

# Tests unitaires natifs du générateur et du BMP (cale windows.h minimale, sans WIC)
test: | build
	g++ -std=c++17 -DCH_NATIVE_TEST -Wall -Itests/shim -Isrc tests/test_image.cpp src/image.cpp -o build/test_image
	$(RUNTEST)

.PHONY: all clean test
