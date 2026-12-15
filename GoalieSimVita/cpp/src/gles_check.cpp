// The PC check of the Android renderer: platform_gles.cpp drawing through Mesa (EGL, no window: an offscreen 4x MSAA
// framebuffer the size of a 1080p handheld's screen), so its pictures can be compared with the software renderer's.
// Built as chl_glcheck (-DGLCHECK=ON); the test modes are test_main.cpp's, the frames saved with host_shot.
#include "gles_min.h"
#include "gles_plat.h"
#include "platform.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
extern "C" {
typedef void *EGLDisplay, *EGLConfig, *EGLContext, *EGLSurface; typedef int EGLint; typedef unsigned EGLBoolean, EGLenum;
EGLDisplay eglGetDisplay(void *); EGLBoolean eglInitialize(EGLDisplay, EGLint *, EGLint *); EGLBoolean eglBindAPI(EGLenum);
EGLBoolean eglChooseConfig(EGLDisplay, const EGLint *, EGLConfig *, EGLint, EGLint *); EGLContext eglCreateContext(EGLDisplay, EGLConfig, EGLContext, const EGLint *);
EGLBoolean eglMakeCurrent(EGLDisplay, EGLSurface, EGLSurface, EGLContext); void *eglGetProcAddress(const char *); EGLint eglGetError();
}
static const int CW = 1920, CH = 1080; static GLuint g_msFbo = 0, g_rsFbo = 0;
bool gles_check_init() {
  typedef EGLDisplay (*GPD)(EGLenum, void *, const EGLint *); GPD gpd = (GPD)eglGetProcAddress("eglGetPlatformDisplayEXT");
  EGLDisplay d = gpd ? gpd(0x31DD /* EGL_PLATFORM_SURFACELESS_MESA */, nullptr, nullptr) : eglGetDisplay(nullptr);
  EGLint ma, mi; if (!d || !eglInitialize(d, &ma, &mi)) { fprintf(stderr, "egl init failed %x\n", eglGetError()); return false; }
  eglBindAPI(0x30A0 /* EGL_OPENGL_ES_API */);
  const EGLint ca[] = {0x3040 /* RENDERABLE_TYPE */, 0x40 /* ES3 */, 0x3033 /* SURFACE_TYPE */, 1 /* PBUFFER */, 0x3038}; EGLConfig cfg; EGLint n = 0;
  if (!eglChooseConfig(d, ca, &cfg, 1, &n) || !n) { fprintf(stderr, "no config\n"); return false; }
  const EGLint xa[] = {0x3098 /* CONTEXT_MAJOR */, 3, 0x3038}; EGLContext c = eglCreateContext(d, cfg, nullptr, xa);
  if (!c || !eglMakeCurrent(d, nullptr, nullptr, c)) { fprintf(stderr, "context failed %x\n", eglGetError()); return false; }
  GLuint rb[3]; glGenRenderbuffers(3, rb); glGenFramebuffers(1, &g_msFbo); glGenFramebuffers(1, &g_rsFbo);
  glBindRenderbuffer(GL_RENDERBUFFER, rb[0]); glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_RGBA8, CW, CH);
  glBindRenderbuffer(GL_RENDERBUFFER, rb[1]); glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH_COMPONENT24, CW, CH);
  glBindFramebuffer(GL_FRAMEBUFFER, g_msFbo); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb[0]); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb[1]);
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { fprintf(stderr, "ms fbo incomplete\n"); return false; }
  glBindRenderbuffer(GL_RENDERBUFFER, rb[2]); glRenderbufferStorageMultisample(GL_RENDERBUFFER, 0, GL_RGBA8, CW, CH);
  glBindFramebuffer(GL_FRAMEBUFFER, g_rsFbo); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb[2]);
  glBindFramebuffer(GL_FRAMEBUFFER, g_msFbo);
  if (!gles_init()) return false; gles_view(CW, CH); return true; }
void gles_check_shot(const char *path) {
  glBindFramebuffer(GL_READ_FRAMEBUFFER, g_msFbo); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g_rsFbo); glDisable(GL_SCISSOR_TEST);
  glBlitFramebuffer(0, 0, CW, CH, 0, 0, CW, CH, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, g_rsFbo); std::vector<unsigned char> px((size_t)CW * CH * 4); glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, CW, CH, GL_RGBA, GL_UNSIGNED_BYTE, px.data()); glBindFramebuffer(GL_FRAMEBUFFER, g_msFbo);
  FILE *f = fopen(path, "wb"); if (!f) return; fprintf(f, "P6\n%d %d\n255\n", CW, CH);
  for (int y = CH - 1; y >= 0; y--) for (int x = 0; x < CW; x++) fwrite(&px[((size_t)y * CW + x) * 4], 1, 3, f);
  fclose(f); if (GLenum e = glGetError()) fprintf(stderr, "gl error %x\n", e); }
