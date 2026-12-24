cmake_minimum_required(VERSION 3.16)
# CHL 2026 NATIVE - the C++ build of the game (no JavaScript engine). Separate app from the JS build:
# its own title ID and data folder, so both can be installed at the same time.
#
#   Android: Gradle (android/), see .github/workflows/build-apk.yml
#   PC test build (software renderer, scripted input):  cmake -S cpp -B build-host -DHOST=ON && cmake --build build-host

option(HOST "Build the desktop test version" OFF)

#   Android: built by Gradle (android/, see .github/workflows/build-apk.yml), which passes the NDK's toolchain: ANDROID is set

project(CHL2026Native CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(GAME_SRC
  src/canvas.cpp src/audio.cpp src/json.cpp src/data.cpp src/league.cpp src/menu.cpp src/ut.cpp src/ut_draw.cpp src/save.cpp src/pro.cpp src/pro_draw.cpp src/hockeymon.cpp src/emblem.cpp src/logos.cpp src/pack.cpp src/apt.cpp src/music.cpp src/prac.cpp
  src/sk_core.cpp src/sk_play.cpp src/sk_flow.cpp
  src/sk_draw.cpp src/sk_draw3d.cpp src/hud.cpp src/ui.cpp src/gui.cpp src/main.cpp)

if(ANDROID)
  # the Android app: the game as libchl.so, started by the NativeActivity (android_main.cpp), drawn with GL ES 3 (platform_gles.cpp)
  enable_language(C)
  set(GLUE ${ANDROID_NDK}/sources/android/native_app_glue)
  add_library(chl SHARED ${GAME_SRC} src/platform_gles.cpp src/android_main.cpp ${GLUE}/android_native_app_glue.c)
  target_include_directories(chl PRIVATE ${GLUE})
  target_compile_options(chl PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-O3 -fno-math-errno -ffp-contract=fast -Wall -Wno-misleading-indentation -Wno-unused-variable -Wno-unused-function>)
  target_link_options(chl PRIVATE -u ANativeActivity_onCreate)   # (keeps the glue's entry point)
  target_link_libraries(chl android log EGL GLESv3 aaudio mediandk z m)
  return()
endif()
if(HOST AND GLCHECK)
  # the Android renderer (platform_gles.cpp) drawing through Mesa on the PC, offscreen at 1920 x 1080: the same test modes
  add_executable(chl_glcheck ${GAME_SRC} src/platform_host.cpp src/platform_gles.cpp src/gles_check.cpp src/mus_host.cpp src/test_main.cpp)
  target_compile_definitions(chl_glcheck PRIVATE HOST_BUILD CHL_GLES_CHECK)
  target_compile_options(chl_glcheck PRIVATE -O2 -Wall -Wno-misleading-indentation)
  target_link_libraries(chl_glcheck z -l:libGLESv2.so.2 -l:libEGL.so.1)
  return()
endif()
if(HOST)
  add_executable(chl_host ${GAME_SRC} src/platform_host.cpp src/mus_host.cpp src/test_main.cpp)
  target_compile_definitions(chl_host PRIVATE HOST_BUILD)
  target_compile_options(chl_host PRIVATE -O2 -Wall -Wno-misleading-indentation)
  target_link_libraries(chl_host z)   # the textures are stored compressed
  return()
endif()

message(FATAL_ERROR "Build for Android with Gradle (android/), or the PC test build with -DHOST=ON. (The Vita build was retired.)")
