cmake_minimum_required(VERSION 3.16)
project(CrosshairOverlay LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(CrosshairOverlay WIN32 src/main.cpp src/image.cpp src/app.rc)
set_target_properties(CrosshairOverlay PROPERTIES OUTPUT_NAME customCrosshairOverlay)
target_compile_definitions(CrosshairOverlay PRIVATE UNICODE _UNICODE)
target_link_libraries(CrosshairOverlay PRIVATE comctl32 comdlg32 shell32 ole32 windowscodecs uuid gdi32 user32)

if(MSVC)
  # /utf-8 : sources en UTF-8 (accents) ; /MANIFEST:NO : le manifeste est déjà dans app.rc
  target_compile_options(CrosshairOverlay PRIVATE /utf-8 /O1 /W4)
  target_link_options(CrosshairOverlay PRIVATE /MANIFEST:NO)
  set_property(TARGET CrosshairOverlay PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")  # CRT statique, pas de redist
else()
  target_compile_options(CrosshairOverlay PRIVATE -Os -municode -fno-exceptions -fno-rtti)
  target_link_options(CrosshairOverlay PRIVATE -municode -static -s)
  # Certaines toolchains MinGW (WinLibs...) lient un default-manifest.o en conflit avec src/app.manifest :
  # -B fait trouver à gcc un default-manifest.o vide à la place (voir Makefile).
  set(EMPTY_SRC ${CMAKE_BINARY_DIR}/empty.c)
  file(WRITE ${EMPTY_SRC} "")
  add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/nomanifest/default-manifest.o
                     COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/nomanifest
                     COMMAND ${CMAKE_CXX_COMPILER} -x c -c ${EMPTY_SRC} -o ${CMAKE_BINARY_DIR}/nomanifest/default-manifest.o)
  add_custom_target(nomanifest DEPENDS ${CMAKE_BINARY_DIR}/nomanifest/default-manifest.o)
  add_dependencies(CrosshairOverlay nomanifest)
  target_link_options(CrosshairOverlay PRIVATE -B${CMAKE_BINARY_DIR}/nomanifest/)
endif()
