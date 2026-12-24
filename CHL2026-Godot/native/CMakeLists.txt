# CHL 2026 in Godot: the game (GoalieSimVita/cpp/src) as a Godot native library, libchl.
#   PC (to test):  cmake -S CHL2026-Godot/native -B build-chl -DGODOT_CPP=/path/to/godot-cpp -G Ninja && ninja -C build-chl
#   Android:       the same with the NDK's toolchain file, -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-26
# The library lands in CHL2026-Godot/bin/ (chl.gdextension picks the right one).
cmake_minimum_required(VERSION 3.16)
project(chl_godot C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(GODOT_CPP "" CACHE PATH "godot-cpp (branch 4.3)")
set(GODOT_CPP_BUILD "" CACHE PATH "a finished godot-cpp build folder to use (else godot-cpp is built here)")
if(GODOT_CPP_BUILD)
  file(GLOB GCPP_LIB ${GODOT_CPP_BUILD}/bin/libgodot-cpp*.a)
  add_library(godot-cpp STATIC IMPORTED)
  set_target_properties(godot-cpp PROPERTIES IMPORTED_LOCATION ${GCPP_LIB}
    INTERFACE_INCLUDE_DIRECTORIES "${GODOT_CPP}/include;${GODOT_CPP_BUILD}/gen/include;${GODOT_CPP}/gdextension")
else()
  add_subdirectory(${GODOT_CPP} godot-cpp EXCLUDE_FROM_ALL)
endif()

set(G ${CMAKE_CURRENT_SOURCE_DIR}/../../GoalieSimVita/cpp/src)
set(GAME_SRC
  ${G}/canvas.cpp ${G}/audio.cpp ${G}/json.cpp ${G}/data.cpp ${G}/league.cpp ${G}/menu.cpp ${G}/ut.cpp ${G}/ut_draw.cpp ${G}/save.cpp ${G}/pro.cpp ${G}/pro_draw.cpp ${G}/hockeymon.cpp ${G}/emblem.cpp ${G}/logos.cpp ${G}/pack.cpp ${G}/apt.cpp ${G}/music.cpp ${G}/prac.cpp
  ${G}/sk_core.cpp ${G}/sk_play.cpp ${G}/sk_flow.cpp
  ${G}/sk_draw.cpp ${G}/sk_draw3d.cpp ${G}/hud.cpp ${G}/ui.cpp ${G}/gui.cpp ${G}/main.cpp)
add_library(chl SHARED ${GAME_SRC} platform_godot.cpp chl_game.cpp register_types.cpp)
target_include_directories(chl PRIVATE ${G} ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(chl PRIVATE CHL_GODOT)
target_compile_options(chl PRIVATE -O3 -fno-math-errno -ffp-contract=fast -Wno-misleading-indentation -Wno-unused-variable -Wno-unused-function -fvisibility=hidden)
find_package(Threads REQUIRED)
target_link_libraries(chl PRIVATE godot-cpp z Threads::Threads)
if(ANDROID)
  target_link_libraries(chl PRIVATE log mediandk android)
  target_link_options(chl PRIVATE -s)   # (no debug symbols in the APK)
  set(SUFFIX android.arm64)
else()
  set(SUFFIX linux.x86_64)
endif()
set_target_properties(chl PROPERTIES OUTPUT_NAME "chl.${SUFFIX}" PREFIX "lib"
  LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/../bin)
