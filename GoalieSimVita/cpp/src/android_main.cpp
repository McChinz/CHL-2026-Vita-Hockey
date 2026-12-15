// CHL 2026 native - the Android system layer (built for handhelds like the Retroid Pocket 6): the window and GL
// context (EGL), the gamepad and the touch screen, sound (AAudio), the soundtrack's MP3s (the system's own decoder,
// AMediaCodec), the files packed in the APK and your data folder, and frame pacing. The drawing is platform_gles.cpp.
//
// Your data folder (saves, your own logos, looks.txt, your own music):
//   /storage/emulated/0/CHL2026/   once you allow "All files access" (asked on the first start), so any file manager
//                                  reaches it; until then the app's own folder, Android/data/com.chl2026.game/files/
//                                  (moved over by itself once the shared folder is allowed)
#include "platform.h"
#include "audio.h"
#include "music.h"
#include "gles_plat.h"
#include "game.h"
#include "menu.h"
#include <android_native_app_glue.h>
#include <android/log.h>
#include <android/asset_manager.h>
#include <aaudio/AAudio.h>
#include <media/NdkMediaExtractor.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaFormat.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <dlfcn.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <time.h>
#include <atomic>
#include <thread>
#include <mutex>
#include <vector>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <algorithm>

void appInit();
void frameStep(bool draw);

static android_app *g_app = nullptr;
static EGLDisplay g_dpy = EGL_NO_DISPLAY; static EGLSurface g_surf = EGL_NO_SURFACE; static EGLContext g_ctx = EGL_NO_CONTEXT; static EGLConfig g_cfg = nullptr;
static bool g_focus = false, g_glReady = false, g_gameReady = false;
static std::string g_data;

// ---- time
double plat_now_ms() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000.0 + t.tv_nsec / 1e6; }

// ---- files: "apk:/..." is inside the APK (the assets: music, sound, logos, looks), anything else a real path
void plat_log(const std::string &s) {
  __android_log_print(ANDROID_LOG_INFO, "CHL2026", "%s", s.c_str());
  if (g_data.empty()) return; FILE *f = fopen((g_data + "log.txt").c_str(), "a"); if (f) { fputs(s.c_str(), f); fputc('\n', f); fclose(f); } }
static bool isApk(const std::string &p) { return p.compare(0, 5, "apk:/") == 0; }
bool plat_read_file(const std::string &path, std::string &out) {
  if (isApk(path)) { AAsset *a = AAssetManager_open(g_app->activity->assetManager, path.c_str() + 5, AASSET_MODE_BUFFER); if (!a) return false;
    const off_t n = AAsset_getLength(a); out.resize((size_t)n); int got = n > 0 ? AAsset_read(a, &out[0], (size_t)n) : 0; AAsset_close(a); out.resize(got > 0 ? (size_t)got : 0); return true; }
  FILE *f = fopen(path.c_str(), "rb"); if (!f) return false;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  out.resize(n > 0 ? n : 0); size_t got = n > 0 ? fread(&out[0], 1, n, f) : 0; fclose(f); out.resize(got); return true; }
bool plat_write_file(const std::string &path, const std::string &data) {
  std::string tmp = path + ".tmp"; FILE *f = fopen(tmp.c_str(), "wb"); if (!f) return false;
  bool ok = fwrite(data.data(), 1, data.size(), f) == data.size(); fflush(f); fsync(fileno(f)); fclose(f);
  if (ok) { remove(path.c_str()); ok = rename(tmp.c_str(), path.c_str()) == 0; }
  return ok; }
std::vector<std::string> plat_list_dir(const std::string &dir) {
  std::vector<std::string> o;
  if (isApk(dir)) { std::string d = dir.substr(5); while (!d.empty() && d.back() == '/') d.pop_back();
    if (AAssetDir *ad = AAssetManager_openDir(g_app->activity->assetManager, d.c_str())) { while (const char *n = AAssetDir_getNextFileName(ad)) if (n[0] != '.') o.push_back(n); AAssetDir_close(ad); }
    return o; }
  DIR *d = opendir(dir.c_str()); if (!d) return o;
  while (dirent *e = readdir(d)) { if (e->d_name[0] == '.') continue; struct stat st; if (stat((dir + "/" + e->d_name).c_str(), &st) == 0 && S_ISDIR(st.st_mode)) continue; o.push_back(e->d_name); }
  closedir(d); return o; }
std::string plat_data_dir() { return g_data; }
std::string plat_legacy_dir() { return g_data + "legacy/"; }
std::string plat_asset_dir() { return "apk:/"; }
static bool writable(const std::string &dir) {
  mkdir(dir.c_str(), 0777); std::string p = dir + ".chl_probe"; FILE *f = fopen(p.c_str(), "w"); if (!f) return false; fclose(f); remove(p.c_str()); return true; }
static void copyDir(const std::string &from, const std::string &to) {   // (files and one level of folders: logos/, music/)
  mkdir(to.c_str(), 0777); DIR *d = opendir(from.c_str()); if (!d) return;
  while (dirent *e = readdir(d)) { if (e->d_name[0] == '.') continue; std::string a = from + e->d_name, b = to + e->d_name; struct stat st; if (stat(a.c_str(), &st)) continue;
    if (S_ISDIR(st.st_mode)) { copyDir(a + "/", b + "/"); continue; }
    struct stat sb; if (stat(b.c_str(), &sb) == 0) continue;   // (never over a file that's already there)
    std::string s; if (plat_read_file(a, s)) plat_write_file(b, s); }
  closedir(d); }
// where your files live: the shared folder when it's allowed, else the app's own (and, the first time the shared one
// works, whatever was saved in the app's own folder goes over to it)
static void pickDataDir() {
  const std::string shared = "/storage/emulated/0/CHL2026/";
  std::string own = g_app->activity->externalDataPath ? std::string(g_app->activity->externalDataPath) + "/" : std::string(g_app->activity->internalDataPath) + "/";
  mkdir(own.c_str(), 0777);
  if (writable(shared)) { struct stat st; if (stat((shared + ".moved").c_str(), &st) != 0) { copyDir(own, shared); FILE *f = fopen((shared + ".moved").c_str(), "w"); if (f) fclose(f); } g_data = shared; }
  else g_data = own;
  for (const char *sub : {"logos", "music", "legacy"}) mkdir((g_data + sub).c_str(), 0777);
  plat_log("data folder: " + g_data); }

// ---- the soundtrack's decoder: the system's (AMediaExtractor + AMediaCodec), from the APK or a file
struct MDec { AMediaExtractor *ex = nullptr; AMediaCodec *co = nullptr; int fd = -1; AAsset *as = nullptr; int ch = 2; bool inEnd = false, outEnd = false; std::vector<int16_t> left; size_t lpos = 0; };
void mdec_close(MDec *d) {
  if (!d) return; if (d->co) { AMediaCodec_stop(d->co); AMediaCodec_delete(d->co); } if (d->ex) AMediaExtractor_delete(d->ex);
  if (d->fd >= 0) close(d->fd); if (d->as) AAsset_close(d->as); delete d; }
MDec *mdec_open(const std::string &path, int *rate, std::string *err) {
  MDec *d = new MDec(); off64_t start = 0, len = 0;
  if (isApk(path)) { d->as = AAssetManager_open(g_app->activity->assetManager, path.c_str() + 5, AASSET_MODE_UNKNOWN); if (d->as) d->fd = AAsset_openFileDescriptor64(d->as, &start, &len); }
  else { d->fd = open(path.c_str(), O_RDONLY); if (d->fd >= 0) { struct stat st; fstat(d->fd, &st); len = st.st_size; } }
  if (d->fd < 0) { if (err) *err = "MISSING: " + path; mdec_close(d); return nullptr; }
  d->ex = AMediaExtractor_new();
  if (AMediaExtractor_setDataSourceFd(d->ex, d->fd, start, len) != AMEDIA_OK) { if (err) *err = "CAN'T READ: " + path; mdec_close(d); return nullptr; }
  for (size_t i = 0; i < AMediaExtractor_getTrackCount(d->ex); i++) {
    AMediaFormat *f = AMediaExtractor_getTrackFormat(d->ex, i); const char *mime = nullptr; AMediaFormat_getString(f, AMEDIAFORMAT_KEY_MIME, &mime);
    if (mime && !strncmp(mime, "audio/", 6)) { int32_t r = 44100, c = 2; AMediaFormat_getInt32(f, AMEDIAFORMAT_KEY_SAMPLE_RATE, &r); AMediaFormat_getInt32(f, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &c);
      d->co = AMediaCodec_createDecoderByType(mime);
      if (d->co && AMediaCodec_configure(d->co, f, nullptr, nullptr, 0) == AMEDIA_OK && AMediaCodec_start(d->co) == AMEDIA_OK) { AMediaExtractor_selectTrack(d->ex, i); *rate = r; d->ch = std::max(1, (int)c); AMediaFormat_delete(f); return d; }
      if (d->co) { AMediaCodec_delete(d->co); d->co = nullptr; } }
    AMediaFormat_delete(f); }
  if (err) *err = "NO DECODER: " + path; mdec_close(d); return nullptr; }
int mdec_read(MDec *d, int16_t *out, int maxFrames) {
  int got = 0;
  for (int spins = 0; got < maxFrames && spins < 400; spins++) {
    if (d->lpos < d->left.size()) { const size_t n = std::min((size_t)(maxFrames - got) * 2, d->left.size() - d->lpos); memcpy(out + got * 2, &d->left[d->lpos], n * 2); d->lpos += n; got += (int)(n / 2); continue; }
    if (d->outEnd) break;
    if (!d->inEnd) { ssize_t ib = AMediaCodec_dequeueInputBuffer(d->co, 2000);
      if (ib >= 0) { size_t cap = 0; uint8_t *buf = AMediaCodec_getInputBuffer(d->co, (size_t)ib, &cap); ssize_t n = AMediaExtractor_readSampleData(d->ex, buf, cap);
        if (n < 0) { AMediaCodec_queueInputBuffer(d->co, (size_t)ib, 0, 0, 0, AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM); d->inEnd = true; }
        else { AMediaCodec_queueInputBuffer(d->co, (size_t)ib, 0, (size_t)n, AMediaExtractor_getSampleTime(d->ex), 0); AMediaExtractor_advance(d->ex); } } }
    AMediaCodecBufferInfo info; ssize_t ob = AMediaCodec_dequeueOutputBuffer(d->co, &info, 2000);
    if (ob >= 0) { size_t cap = 0; uint8_t *buf = AMediaCodec_getOutputBuffer(d->co, (size_t)ob, &cap);
      const int16_t *s = (const int16_t *)(buf + info.offset); const size_t ns = (size_t)info.size / 2, fr = ns / (size_t)d->ch;
      d->left.resize(fr * 2); d->lpos = 0;
      for (size_t i = 0; i < fr; i++) { d->left[i * 2] = s[i * d->ch]; d->left[i * 2 + 1] = s[i * d->ch + (d->ch > 1 ? 1 : 0)]; }
      AMediaCodec_releaseOutputBuffer(d->co, (size_t)ob, false);
      if (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) d->outEnd = true; }
    else if (ob == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) { AMediaFormat *f = AMediaCodec_getOutputFormat(d->co); int32_t c = d->ch; AMediaFormat_getInt32(f, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &c); d->ch = std::max(1, (int)c); AMediaFormat_delete(f); } }
  return got; }

// ---- sound: AAudio pulls the mixer; the soundtrack's decoder runs on its own thread
static AAudioStream *g_au = nullptr; static std::atomic<bool> g_auRun{true}, g_auReopen{false}; static std::thread g_muThread, g_synthThread;
static aaudio_data_callback_result_t auCb(AAudioStream *s, void *, void *data, int32_t n) { au_mix((int16_t *)data, n, AAudioStream_getSampleRate(s)); return AAUDIO_CALLBACK_RESULT_CONTINUE; }
static void auErr(AAudioStream *, void *, aaudio_result_t) { g_auReopen = true; }   // (headphones in or out: the stream is opened again)
static void auOpen() {
  if (g_au) { AAudioStream_close(g_au); g_au = nullptr; }
  AAudioStreamBuilder *b = nullptr; if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return;
  AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_I16); AAudioStreamBuilder_setChannelCount(b, 2); AAudioStreamBuilder_setSampleRate(b, 48000);
  AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY); AAudioStreamBuilder_setDataCallback(b, auCb, nullptr); AAudioStreamBuilder_setErrorCallback(b, auErr, nullptr);
  if (AAudioStreamBuilder_openStream(b, &g_au) == AAUDIO_OK) AAudioStream_requestStart(g_au); else g_au = nullptr;
  AAudioStreamBuilder_delete(b); }
int snd_play(int id, float vol, float rate, bool loop) { return au_play(id, vol, rate, loop); }
void snd_set(int v, float vol) { au_set(v, vol); }
void snd_stop(int v) { au_stop(v); }

// ---- input: the gamepad (buttons, sticks, d-pad hat, triggers) and the touch screen
static uint32_t g_keys = 0, g_hat = 0, g_trig = 0; static float g_ax[4] = {0, 0, 0, 0};
static Touch g_touchNow;
static uint32_t keyBit(int32_t k) {
  switch (k) {
    case AKEYCODE_BUTTON_A: case AKEYCODE_DPAD_CENTER: case AKEYCODE_ENTER: return B_CROSS;      // bottom face button
    case AKEYCODE_BUTTON_B: case AKEYCODE_BACK: case AKEYCODE_ESCAPE: return B_CIRCLE;           // right (Back: the same as O, so it never closes the app)
    case AKEYCODE_BUTTON_X: return B_SQUARE;                                                     // left
    case AKEYCODE_BUTTON_Y: return B_TRIANGLE;                                                   // top
    case AKEYCODE_BUTTON_L1: case AKEYCODE_BUTTON_L2: return B_L;
    case AKEYCODE_BUTTON_R1: case AKEYCODE_BUTTON_R2: return B_R;
    case AKEYCODE_BUTTON_START: return B_START;
    case AKEYCODE_BUTTON_SELECT: return B_SELECT;
    case AKEYCODE_DPAD_UP: return B_UP; case AKEYCODE_DPAD_DOWN: return B_DOWN; case AKEYCODE_DPAD_LEFT: return B_LEFT; case AKEYCODE_DPAD_RIGHT: return B_RIGHT;
    default: return 0; } }
static int32_t onInput(android_app *, AInputEvent *e) {
  const int32_t type = AInputEvent_getType(e), src = AInputEvent_getSource(e);
  if (type == AINPUT_EVENT_TYPE_KEY) { const int32_t k = AKeyEvent_getKeyCode(e); if (k == AKEYCODE_VOLUME_UP || k == AKEYCODE_VOLUME_DOWN || k == AKEYCODE_HOME) return 0;
    const uint32_t b = keyBit(k); if (!b) return 0; const int32_t a = AKeyEvent_getAction(e);
    if (a == AKEY_EVENT_ACTION_DOWN) g_keys |= b; else if (a == AKEY_EVENT_ACTION_UP) g_keys &= ~b; return 1; }
  if (type != AINPUT_EVENT_TYPE_MOTION) return 0;
  if ((src & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK || (src & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD) {
    g_ax[0] = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_X, 0); g_ax[1] = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_Y, 0);
    g_ax[2] = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_Z, 0); g_ax[3] = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_RZ, 0);
    const float hx = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_HAT_X, 0), hy = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_HAT_Y, 0);
    g_hat = (hx < -.5f ? B_LEFT : 0) | (hx > .5f ? B_RIGHT : 0) | (hy < -.5f ? B_UP : 0) | (hy > .5f ? B_DOWN : 0);
    const float lt = std::max(AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_LTRIGGER, 0), AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_BRAKE, 0)),
                rt = std::max(AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_RTRIGGER, 0), AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_GAS, 0));
    g_trig = (lt > .5f ? B_L : 0) | (rt > .5f ? B_R : 0); return 1; }
  if ((src & AINPUT_SOURCE_TOUCHSCREEN) == AINPUT_SOURCE_TOUCHSCREEN) {
    const int32_t act = AMotionEvent_getAction(e), am = act & AMOTION_EVENT_ACTION_MASK, upIdx = (act & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    Touch t; if (am != AMOTION_EVENT_ACTION_UP && am != AMOTION_EVENT_ACTION_CANCEL)
      for (size_t i = 0; i < AMotionEvent_getPointerCount(e) && t.n < 6; i++) { if (am == AMOTION_EVENT_ACTION_POINTER_UP && (int32_t)i == upIdx) continue;
        float gx, gy; gles_to_game(AMotionEvent_getX(e, i), AMotionEvent_getY(e, i), gx, gy); t.p[t.n++] = {(int)AMotionEvent_getPointerId(e, i), gx, gy}; }
    g_touchNow = t; return 1; }
  return 0; }
static int stick(float v) { if (std::fabs(v) < .08f) v = 0; return std::max(0, std::min(255, (int)std::lround(128 + v * 127))); }
void plat_input(Pad &pad, Touch &touch) {
  pad.btn = g_keys | g_hat | g_trig; pad.lx = stick(g_ax[0]); pad.ly = stick(g_ax[1]); pad.rx = stick(g_ax[2]); pad.ry = stick(g_ax[3]); touch = g_touchNow; }

// ---- the window: EGL (OpenGL ES 3, 4x MSAA when the GPU offers it)
static bool eglUp() {
  if (g_dpy == EGL_NO_DISPLAY) { g_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(g_dpy, nullptr, nullptr); }
  if (!g_cfg) { const EGLint ms[] = {EGL_RENDERABLE_TYPE, 0x40 /* ES3 */, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_SAMPLE_BUFFERS, 1, EGL_SAMPLES, 4, EGL_NONE};
    const EGLint pl[] = {EGL_RENDERABLE_TYPE, 0x40, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
    EGLint n = 0; if (!eglChooseConfig(g_dpy, ms, &g_cfg, 1, &n) || n < 1) { n = 0; if (!eglChooseConfig(g_dpy, pl, &g_cfg, 1, &n) || n < 1) { plat_log("no EGL config"); return false; } } }
  if (g_ctx == EGL_NO_CONTEXT) { const EGLint ca[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE}; g_ctx = eglCreateContext(g_dpy, g_cfg, EGL_NO_CONTEXT, ca); if (g_ctx == EGL_NO_CONTEXT) { plat_log("no GL ES 3 context"); return false; } g_glReady = false; }
  g_surf = eglCreateWindowSurface(g_dpy, g_cfg, g_app->window, nullptr);
  if (g_surf == EGL_NO_SURFACE || !eglMakeCurrent(g_dpy, g_surf, g_surf, g_ctx)) { plat_log("no window surface"); return false; }
  eglSwapInterval(g_dpy, 1);
  if (!g_glReady) { gles_lost(); if (!gles_init()) return false; g_glReady = true; }
  EGLint w = 0, h = 0; eglQuerySurface(g_dpy, g_surf, EGL_WIDTH, &w); eglQuerySurface(g_dpy, g_surf, EGL_HEIGHT, &h); gles_view(w, h);
  return true; }
static void surfDown() { if (g_surf != EGL_NO_SURFACE) { eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT); eglDestroySurface(g_dpy, g_surf); g_surf = EGL_NO_SURFACE; } }
// the screen's refresh asked for: 60 with the cap, 120 unlocked (Android 11+; older ones keep theirs)
static void wantRate(int paceN) {
  static int last = -1; if (!g_app->window || paceN == last) return; last = paceN;
  typedef int32_t (*SetRate)(ANativeWindow *, float, int8_t); static SetRate f = (SetRate)dlsym(RTLD_DEFAULT, "ANativeWindow_setFrameRate");
  if (f) f(g_app->window, paceN == 1 ? 120.f : 60.f, 0); }
static void onCmd(android_app *app, int32_t cmd) {
  switch (cmd) {
    case APP_CMD_INIT_WINDOW: if (app->window) { eglUp(); wantRate(-2); wantRate(g_paceN); } break;
    case APP_CMD_TERM_WINDOW: surfDown(); break;
    case APP_CMD_WINDOW_RESIZED: case APP_CMD_CONFIG_CHANGED: if (g_surf != EGL_NO_SURFACE) { EGLint w = 0, h = 0; eglQuerySurface(g_dpy, g_surf, EGL_WIDTH, &w); eglQuerySurface(g_dpy, g_surf, EGL_HEIGHT, &h); gles_view(w, h); } break;
    case APP_CMD_GAINED_FOCUS: g_focus = true; if (g_au) AAudioStream_requestStart(g_au); break;
    case APP_CMD_LOST_FOCUS: g_focus = false; g_keys = g_hat = g_trig = 0; g_touchNow = Touch(); break;
    case APP_CMD_PAUSE: if (g_au) AAudioStream_requestPause(g_au); break;
    case APP_CMD_RESUME: if (g_au) AAudioStream_requestStart(g_au); break;
    default: break; } }

// ---- the frame
bool plat_init() { return true; }
void plat_shutdown() {}
bool plat_running() { return !g_app->destroyRequested; }
void plat_begin_frame(uint32_t clear) { gles_begin(clear); }
// pacing: with the cap a frame shows for at least 1/60 s (the screen is asked for 60 Hz too); unlocked, as fast as the
// screen goes (up to 120)
void plat_end_frame() {
  gles_tick(); wantRate(g_paceN);
  static double last = 0; if (g_paceN != 1) { const double gap = 1000.0 / 60 - 1.2, t = plat_now_ms() - last; if (t < gap && t > 0) { const double w = gap - t; timespec s{0, (long)(w * 1e6)}; nanosleep(&s, nullptr); } }
  if (!eglSwapBuffers(g_dpy, g_surf)) { const EGLint e = eglGetError();
    if (e == EGL_CONTEXT_LOST) { eglDestroyContext(g_dpy, g_ctx); g_ctx = EGL_NO_CONTEXT; surfDown(); if (g_app->window) eglUp(); }
    else if (e == EGL_BAD_SURFACE || e == EGL_BAD_NATIVE_WINDOW) { surfDown(); if (g_app->window) eglUp(); } }
  last = plat_now_ms(); }

extern "C" void android_main(android_app *app) {
  g_app = app; app->onAppCmd = onCmd; app->onInputEvent = onInput;
  pickDataDir();
  g_synthThread = std::thread([] { au_synth_all(); });
  auOpen(); mus_init();
  g_muThread = std::thread([] { while (g_auRun) { mus_pump(); usleep(5000); } });
  bool started = false;
  while (!app->destroyRequested) {
    int events = 0; android_poll_source *src = nullptr;
    const bool live = g_surf != EGL_NO_SURFACE && g_glReady;
    while (ALooper_pollOnce(live ? 0 : 100, nullptr, &events, (void **)&src) >= 0) { if (src) src->process(app, src); if (app->destroyRequested) break; }
    if (app->destroyRequested) break;
    if (g_auReopen.exchange(false)) auOpen();
    if (g_surf == EGL_NO_SURFACE || !g_glReady) continue;
    if (!started) { started = true; g_rng.s ^= (uint64_t)(plat_now_ms() * 1000) | 1; appInit(); }
    { Pad p; Touch t; plat_input(p, t); if ((p.btn & B_START) && (p.btn & B_SELECT)) { ANativeActivity_finish(app->activity); continue; } }   // (hold START + SELECT to quit, as on the Vita)
    frameStep(true);
  }
  g_auRun = false; if (g_au) { AAudioStream_requestStop(g_au); AAudioStream_close(g_au); g_au = nullptr; }
  if (g_muThread.joinable()) g_muThread.join(); if (g_synthThread.joinable()) g_synthThread.join();
  surfDown(); if (g_ctx != EGL_NO_CONTEXT) eglDestroyContext(g_dpy, g_ctx); if (g_dpy != EGL_NO_DISPLAY) eglTerminate(g_dpy);
  g_ctx = EGL_NO_CONTEXT; g_dpy = EGL_NO_DISPLAY;
}
