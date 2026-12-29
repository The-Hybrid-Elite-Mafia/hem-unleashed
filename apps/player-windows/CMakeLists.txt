# HEM Unleashed player for Windows. Built on Linux with MinGW-w64 (see engine/playback/cmake/mingw.cmake).
cmake_minimum_required(VERSION 3.22)
project(hem_player_windows LANGUAGES CXX RC)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

add_library(hem_ui STATIC src/canvas.cpp src/ui.cpp src/screens.cpp)
target_compile_definitions(hem_ui PUBLIC _WIN32_WINNT=0x0A00 NTDDI_VERSION=0x0A000006 NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
target_compile_options(hem_ui PRIVATE -Wall -Wextra -Wshadow -Werror -Wno-unknown-pragmas)
target_link_libraries(hem_ui PUBLIC d2d1 dwrite windowscodecs ole32 uuid user32)

add_executable(hem_ui_pictures tests/pictures.cpp res/fonts.rc)
target_link_libraries(hem_ui_pictures PRIVATE hem_ui)
target_link_options(hem_ui_pictures PRIVATE -municode)
