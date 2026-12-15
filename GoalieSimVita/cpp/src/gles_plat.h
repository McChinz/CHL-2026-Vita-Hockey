// CHL 2026 native - the OpenGL ES 3 renderer (platform_gles.cpp) as the system layer around it sees it (android_main.cpp,
// and the PC check that renders through Mesa, gles_check.cpp)
#pragma once
bool gles_init();                       // the shaders, buffers and the font: once a GL context is current
void gles_view(int winW, int winH);     // the window's size in pixels: the game's 960 x 544 picture is scaled to fit (bars if needed)
void gles_lost();                       // the context is gone (textures, buffers): forget them; gles_init again later
void gles_tick();
void gles_begin(unsigned clear);         // a new frame: bars black, the picture cleared to clear (0xAABBGGRR)                       // once a frame, after drawing (old static batches are freed)
// the screen's point (window pixels) in the game's 960 x 544 picture
void gles_to_game(float wx, float wy, float &gx, float &gy);
