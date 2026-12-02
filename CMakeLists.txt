cmake_minimum_required(VERSION 3.20)
project(TavrynexoBoot LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")

# The icon is a graphic design made by the developer (Photoshop/Canva).
# Put it at assets/icon.ico and it is embedded automatically.
if(EXISTS "${CMAKE_SOURCE_DIR}/assets/icon.ico")
  set(CMAKE_RC_FLAGS "${CMAKE_RC_FLAGS} /DHAS_ICON")
endif()

add_executable(TavrynexoBoot WIN32 src/main.cpp src/app.rc)
target_compile_definitions(TavrynexoBoot PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(TavrynexoBoot PRIVATE /utf-8 /W3 /EHsc /O2)
target_link_options(TavrynexoBoot PRIVATE /MANIFEST:NO)
target_link_libraries(TavrynexoBoot PRIVATE comctl32 comdlg32 shell32 user32 gdi32 ole32 advapi32)
