// your own team logos: see logos.h
#include "logos.h"
#include "platform.h"
#include "music.h"
#include <zlib.h>
#include <map>
#include <vector>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>

static uint32_t be32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
bool pngDecode(const std::string &f, int &w, int &h, std::string &out, std::string *why) {
  auto fail = [&](const char *m) { if (why) *why = m; return false; };
  const unsigned char *d = (const unsigned char *)f.data(); size_t n = f.size();
  if (n < 33 || std::memcmp(d, "\x89PNG\r\n\x1a\n", 8)) return fail("not a PNG");
  int bd = 0, ct = 0, il = 0; std::string idat, plte, trns; size_t p = 8;
  while (p + 12 <= n) { uint32_t L = be32(d + p); if (L > n - p - 12) return fail("cut short"); std::string t((const char *)d + p + 4, 4); const unsigned char *c = d + p + 8;
    if (t == "IHDR" && L >= 13) { w = (int)be32(c); h = (int)be32(c + 4); bd = c[8]; ct = c[9]; il = c[12]; }
    else if (t == "PLTE") plte.assign((const char *)c, L); else if (t == "tRNS") trns.assign((const char *)c, L); else if (t == "IDAT") idat.append((const char *)c, L); else if (t == "IEND") break;
    p += 12 + L; }
  if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return fail("too big (4096 at most)");
  if (il) return fail("interlaced (save it without interlacing)");
  int ch = ct == 0 ? 1 : ct == 2 ? 3 : ct == 3 ? 1 : ct == 4 ? 2 : ct == 6 ? 4 : 0; if (!ch) return fail("unknown colour type");
  if (!(bd == 8 || bd == 16 || ((ct == 0 || ct == 3) && (bd == 1 || bd == 2 || bd == 4)))) return fail("unsupported bit depth");
  size_t bpp = (size_t)std::max(1, ch * bd / 8), stride = ((size_t)w * ch * bd + 7) / 8; uLongf raw = (uLongf)((stride + 1) * h);
  std::vector<unsigned char> r(raw); if (uncompress(r.data(), &raw, (const Bytef *)idat.data(), (uLong)idat.size()) != Z_OK || raw < (stride + 1) * h) return fail("damaged image data");
  std::vector<unsigned char> img(stride * h), prev(stride, 0);
  for (int y = 0; y < h; y++) { unsigned char ft = r[(stride + 1) * y], *s = &r[(stride + 1) * y + 1], *o = &img[stride * y];
    for (size_t i = 0; i < stride; i++) { int a = i >= bpp ? o[i - bpp] : 0, b = prev[i], cc = i >= bpp ? prev[i - bpp] : 0, v = s[i];
      if (ft == 1) v += a; else if (ft == 2) v += b; else if (ft == 3) v += (a + b) / 2;
      else if (ft == 4) { int pp = a + b - cc, pa = std::abs(pp - a), pb = std::abs(pp - b), pc = std::abs(pp - cc); v += pa <= pb && pa <= pc ? a : pb <= pc ? b : cc; }
      o[i] = (unsigned char)v; }
    std::memcpy(prev.data(), o, stride); }
  out.assign((size_t)w * h * 4, '\0'); unsigned char *q = (unsigned char *)&out[0];
  auto sample = [&](const unsigned char *row, int x, int k) -> int {   // channel k of pixel x, as 0-255
    if (bd == 8) return row[x * ch + k]; if (bd == 16) return row[(x * ch + k) * 2];
    int per = 8 / bd, byte = row[x / per], sh = (per - 1 - x % per) * bd, v = (byte >> sh) & ((1 << bd) - 1); return ct == 3 ? v : v * 255 / ((1 << bd) - 1); };
  for (int y = 0; y < h; y++) { const unsigned char *row = &img[stride * y];
    for (int x = 0; x < w; x++, q += 4) {
      if (ct == 3) { int i = sample(row, x, 0); if ((size_t)i * 3 + 2 < plte.size()) { q[0] = plte[i * 3]; q[1] = plte[i * 3 + 1]; q[2] = plte[i * 3 + 2]; } q[3] = (size_t)i < trns.size() ? (unsigned char)trns[i] : 255; }
      else if (ct == 0 || ct == 4) { int g = sample(row, x, 0); q[0] = q[1] = q[2] = (unsigned char)g; q[3] = ct == 4 ? (unsigned char)sample(row, x, 1) : 255;
        if (ct == 0 && trns.size() >= 2 && bd == 8 && g == (unsigned char)trns[1]) q[3] = 0; }
      else { for (int k = 0; k < 3; k++) q[k] = (unsigned char)sample(row, x, k); q[3] = ct == 6 ? (unsigned char)sample(row, x, 3) : 255; } } }
  return true;
}

// the logos as read: each team's file; a 64x64 copy of each for the triangle version (menus, cards)
static std::map<std::string, std::string> g_files; static bool g_loaded = false;
// ...and every team's picture in one texture for the 2D screens (slot 6, 2048 x 1024): 128 px cells (8 x 8, x 0..1023),
// the same at 64 (x 1024..1535) and 32 (x 1536..1791) so a small logo is drawn from a small copy (no shimmer)
static const int AW = 2048, AH = 1024, C0 = 128, NCELL = 64; static std::vector<unsigned char> g_atl; static std::map<std::string, int> g_cellOf; static bool g_atlUp = false;
static unsigned char *atlPx(int lvl, int cell, int x, int y) { const int cs = C0 >> lvl, ox = (lvl == 0 ? 0 : lvl == 1 ? 1024 : 1536) + (cell % 8) * cs, oy = (cell / 8) * cs; return &g_atl[((size_t)(oy + y) * AW + ox + x) * 4]; }
int customLogoCount() { return (int)g_files.size(); }
static std::string upKey(const std::string &key) { std::string k = key; for (auto &c : k) c = (char)std::toupper((unsigned char)c); return k; }
bool customLogoHas(const std::string &key) { customLogosInit(); return g_files.count(upKey(key)) > 0; }

// a picture fitted into an S x S square (keeping its shape, centred, pad clear pixels round it), straight alpha out.
// Bigger than the square: each output pixel the average of the pixels under it. Smaller: smooth (Catmull-Rom) upscaling,
// then a light sharpening so the edges stay crisp instead of going soft. Colours are worked on premultiplied by alpha,
// so clear pixels never bleed a dark fringe; at the end the clear pixels take their neighbours' colour (for filtering)
static std::vector<float> fitSquare(const unsigned char *src, int w, int h, int S, int pad) {
  std::vector<float> o((size_t)S * S * 4, 0.f); const int T = S - 2 * pad; const double sc = std::max(w, h) / (double)T;
  const int dw = std::max(1, (int)std::lround(w / sc)), dh = std::max(1, (int)std::lround(h / sc)), ox = pad + (T - dw) / 2, oy = pad + (T - dh) / 2;
  auto px = [&](int x, int y, int c) { x = std::max(0, std::min(w - 1, x)); y = std::max(0, std::min(h - 1, y)); const unsigned char *p = src + ((size_t)y * w + x) * 4; double a = p[3] / 255.0; return c == 3 ? (double)p[3] : p[c] * a; };
  for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) { double v[4] = {0, 0, 0, 0};
    if (sc >= 1) { int x0 = (int)(x * sc), x1 = std::max(x0 + 1, (int)((x + 1) * sc)), y0 = (int)(y * sc), y1 = std::max(y0 + 1, (int)((y + 1) * sc)); int n = 0;
      for (int yy = y0; yy < std::min(h, y1); yy++) for (int xx = x0; xx < std::min(w, x1); xx++) { for (int c = 0; c < 4; c++) v[c] += px(xx, yy, c); n++; } if (n) for (double &q : v) q /= n; }
    else { double fx = (x + .5) * sc - .5, fy = (y + .5) * sc - .5; int ix = (int)std::floor(fx), iy = (int)std::floor(fy); double tx = fx - ix, ty = fy - iy;
      auto cr = [](double t, double *k) { double t2 = t * t, t3 = t2 * t; k[0] = -.5 * t3 + t2 - .5 * t; k[1] = 1.5 * t3 - 2.5 * t2 + 1; k[2] = -1.5 * t3 + 2 * t2 + .5 * t; k[3] = .5 * t3 - .5 * t2; };
      double kx[4], ky[4]; cr(tx, kx); cr(ty, ky);
      for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { double wgt = kx[i] * ky[j]; for (int c = 0; c < 4; c++) v[c] += px(ix - 1 + i, iy - 1 + j, c) * wgt; } }
    float *q = &o[((size_t)(oy + y) * S + ox + x) * 4]; for (int c = 0; c < 4; c++) q[c] = (float)std::max(0.0, std::min(255.0, v[c])); }
  if (sc < .9) {   // the sharpening: push each pixel away from the average of its neighbours (premultiplied, all four channels)
    std::vector<float> b = o; const float k = sc < .4 ? .7f : .5f;
    for (int y = oy; y < oy + dh; y++) for (int x = ox; x < ox + dw; x++) for (int c = 0; c < 4; c++) { float sum = 0; int n = 0;
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { if (!dx && !dy) continue; sum += b[((size_t)(y + dy) * S + x + dx) * 4 + c]; n++; }
        float v = b[((size_t)y * S + x) * 4 + c]; o[((size_t)y * S + x) * 4 + c] = std::max(0.f, std::min(255.f, v + k * (v - sum / n))); }
    for (int y = oy; y < oy + dh; y++) for (int x = ox; x < ox + dw; x++) { float *q = &o[((size_t)y * S + x) * 4]; for (int c = 0; c < 3; c++) q[c] = std::min(q[c], q[3]); } }
  for (size_t i = 0; i < (size_t)S * S; i++) { float *q = &o[i * 4]; if (q[3] > .5f) for (int c = 0; c < 3; c++) q[c] = q[c] * 255 / q[3]; else q[0] = q[1] = q[2] = 0; }   // (straight alpha again)
  for (int pass = 0; pass < 6; pass++) { std::vector<float> b = o; for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) { float *q = &o[((size_t)y * S + x) * 4]; if (q[3] > .5f || q[0] + q[1] + q[2] > 0) continue;
      float s3[3] = {0, 0, 0}; int n = 0; for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= S || yy >= S) continue;
        const float *r = &b[((size_t)yy * S + xx) * 4]; if (r[3] > .5f || r[0] + r[1] + r[2] > 0) { for (int c = 0; c < 3; c++) s3[c] += r[c]; n++; } }
      if (n) for (int c = 0; c < 3; c++) q[c] = s3[c] / n; } }
  return o; }

// the two logos of the game in hand, side by side at every size, so each is drawn from a copy close to its size on
// screen (crisp, never shimmering): slot 4 (1024 x 1024) at 512 (top) and 256 (below), slot 5 (256 x 256) at 128, 64, 32
static const int HI = 512, LO = 128; static std::string g_slotKey[2]; static unsigned g_slotUse[2] = {0, 0}, g_useN = 0;
static std::vector<unsigned char> g_hiTex((size_t)HI * 2 * HI * 2 * 4, 0), g_loTex((size_t)LO * 2 * LO * 2 * 4, 0);
// one copy at half size: 2 x 2 averages (colours weighted by how solid each pixel is); W: the texture's width
static void down2(std::vector<unsigned char> &T, int W, int sx, int sy, int dx, int dy, int n) {
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { double v[4] = {0, 0, 0, 0}, a = 0;
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) { const unsigned char *q = &T[((size_t)(sy + y * 2 + j) * W + sx + x * 2 + i) * 4]; for (int c = 0; c < 3; c++) v[c] += q[c] * (q[3] + 1.0); a += q[3] + 1.0; v[3] += q[3]; }
    unsigned char *o = &T[((size_t)(dy + y) * W + dx + x) * 4]; for (int c = 0; c < 3; c++) o[c] = (unsigned char)std::lround(v[c] / a); o[3] = (unsigned char)std::lround(v[3] / 4); } }
static void deriveSlot(int s) { down2(g_hiTex, HI * 2, s * HI, 0, s * 256, HI, 256); down2(g_loTex, LO * 2, s * LO, 0, s * 64, LO, 64); down2(g_loTex, LO * 2, s * 64, LO, s * 32, LO + 64, 32); }
static void slotUpload() { plat_tex(4, HI * 2, HI * 2, g_hiTex.data()); plat_tex(5, LO * 2, LO * 2, g_loTex.data()); }
// the finished sharp copies are kept on the memory card (logocache_KEY.bin, next to the save), stamped with a fingerprint of the
// picture's file: the next game with that team loads them in a blink instead of working the upscale out again
static uint32_t fnv(const std::string &b) { uint32_t h = 2166136261u; for (unsigned char c : b) { h ^= c; h *= 16777619u; } return h ^ (uint32_t)b.size(); }
static std::string cachePath(const std::string &k) { return plat_data_dir() + "logocache_" + k + ".bin"; }
static const uint32_t CACHE_VER = 0x4C4F4731u;   // ("LOG1": bump it if the upscale ever changes)
static bool loadSlot(int s, const std::string &k) {
  std::string bytes, rgba, why; int w = 0, h = 0; auto it = g_files.find(k); if (it == g_files.end()) return false;
  if (!plat_read_file(it->second, bytes)) return false; const uint32_t fp = fnv(bytes);
  { std::string c; const size_t nh = (size_t)HI * HI * 4, nl = (size_t)LO * LO * 4;
    if (plat_read_file(cachePath(k), c) && c.size() == 8 + nh + nl) { uint32_t hd[2]; memcpy(hd, c.data(), 8);
      if (hd[0] == CACHE_VER && hd[1] == fp) { const unsigned char *q = (const unsigned char *)c.data() + 8;
        for (int y = 0; y < HI; y++) memcpy(&g_hiTex[((size_t)y * HI * 2 + s * HI) * 4], q + (size_t)y * HI * 4, (size_t)HI * 4); q += nh;
        for (int y = 0; y < LO; y++) memcpy(&g_loTex[((size_t)y * LO * 2 + s * LO) * 4], q + (size_t)y * LO * 4, (size_t)LO * 4);
        deriveSlot(s); g_slotKey[s] = k; return true; } } }
  if (!pngDecode(bytes, w, h, rgba, &why)) return false;
  std::vector<float> hi = fitSquare((const unsigned char *)rgba.data(), w, h, HI, 6);
  for (int y = 0; y < HI; y++) for (int x = 0; x < HI; x++) for (int c = 0; c < 4; c++) g_hiTex[((size_t)y * HI * 2 + s * HI + x) * 4 + c] = (unsigned char)std::lround(hi[((size_t)y * HI + x) * 4 + c]);
  for (int y = 0; y < LO; y++) for (int x = 0; x < LO; x++) { double v[4] = {0, 0, 0, 0}, a = 0;   // (the small one: 4x4 averages of the big one, by alpha)
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { const float *q = &hi[((size_t)(y * 4 + j) * HI + x * 4 + i) * 4]; for (int c = 0; c < 3; c++) v[c] += q[c] * (q[3] + 1); a += q[3] + 1; v[3] += q[3]; }
    unsigned char *o = &g_loTex[((size_t)y * LO * 2 + s * LO + x) * 4]; for (int c = 0; c < 3; c++) o[c] = (unsigned char)std::lround(v[c] / a); o[3] = (unsigned char)std::lround(v[3] / 16); }
  { std::string c(8, '\0'); const uint32_t hd[2] = {CACHE_VER, fp}; memcpy(&c[0], hd, 8); c.reserve(8 + (size_t)(HI * HI + LO * LO) * 4);   // (keep it for next time)
    for (int y = 0; y < HI; y++) c.append((const char *)&g_hiTex[((size_t)y * HI * 2 + s * HI) * 4], (size_t)HI * 4);
    for (int y = 0; y < LO; y++) c.append((const char *)&g_loTex[((size_t)y * LO * 2 + s * LO) * 4], (size_t)LO * 4);
    plat_write_file(cachePath(k), c); }
  deriveSlot(s); g_slotKey[s] = k; return true; }
bool customLogoPixels(const std::string &key, int S, std::vector<unsigned char> &out) {
  customLogosInit(); auto it = g_files.find(upKey(key)); if (it == g_files.end()) return false;
  std::string bytes, rgba; int w = 0, h = 0; if (!plat_read_file(it->second, bytes) || !pngDecode(bytes, w, h, rgba)) return false;
  std::vector<float> sq = fitSquare((const unsigned char *)rgba.data(), w, h, S, std::max(1, S / 40)); out.resize((size_t)S * S * 4);
  for (size_t i = 0; i < out.size(); i++) out[i] = (unsigned char)std::lround(std::max(0.f, std::min(255.f, sq[i])));
  return true; }
// both teams' logos made ready as a game starts (so the work never lands in the middle of play)
void customLogoPreload(const std::string &a, const std::string &b) {
  customLogosInit(); bool up = false;
  for (const std::string &key : {a, b}) { const std::string k = upKey(key); if (!g_files.count(k) || g_slotKey[0] == k || g_slotKey[1] == k) continue;
    const std::string other = upKey(&key == &a ? b : a); int s = g_slotKey[0] == other ? 1 : g_slotKey[1] == other ? 0 : g_slotUse[0] <= g_slotUse[1] ? 0 : 1;
    if (!loadSlot(s, k)) { g_files.erase(k); continue; } g_slotUse[s] = ++g_useN; up = true; }
  if (up) slotUpload(); }
bool customLogo(const std::string &key, float uv[4], double px, int &tex) {
  customLogosInit(); const std::string k = upKey(key); if (!g_files.count(k)) return false;
  int s = g_slotKey[0] == k ? 0 : g_slotKey[1] == k ? 1 : -1;
  if (s < 0) { s = g_slotUse[0] <= g_slotUse[1] ? 0 : 1; if (!loadSlot(s, k)) { g_files.erase(k); return false; } slotUpload(); }
  g_slotUse[s] = ++g_useN;
  // the copy: the smallest with at least a texel per screen pixel (never stretched, so never soft), at most two (bilinear
  // filtering still sees every texel: no sparkle as it moves)
  const int S = px > 240 ? 512 : px > 120 ? 256 : px > 60 ? 128 : px > 30 ? 64 : 32; tex = S >= 256 ? 4 : 5;
  const int W = S >= 256 ? HI * 2 : LO * 2, y0 = S == 512 || S == 128 ? 0 : S == 256 ? HI : S == 64 ? LO : LO + 64; const float P = 6.f * S / 512;
  uv[0] = (s * S + P) / (float)W; uv[2] = ((s + 1) * S - P) / (float)W; uv[1] = (y0 + P) / (float)W; uv[3] = (y0 + S - P) / (float)W; return true; }

static void customLogosLoad();
void customLogosInit() { customLogosLoad(); }
const std::vector<LTri> *customLogoTris(const std::string &key, int g, bool opaque) {
  customLogosLoad(); std::string k = key; for (auto &c : k) c = (char)std::toupper((unsigned char)c);
  auto it = g_cellOf.find(k); if (it == g_cellOf.end()) return nullptr; g = std::max(4, std::min(48, g)); const int cell = it->second;
  static std::map<std::string, std::vector<LTri>> cache; std::string ck = k + "#" + std::to_string(g) + (opaque ? "o" : "");
  auto ct = cache.find(ck); if (ct != cache.end()) return &ct->second;
  std::vector<LTri> &out = cache[ck];
  auto at = [&](double u, double v, float *o) {   // bilinear over the 128 px picture, u v 0..1 (v down)
    double x = u * (C0 - 1), y = v * (C0 - 1); int x0 = std::max(0, std::min(C0 - 2, (int)x)), y0 = std::max(0, std::min(C0 - 2, (int)y)); double fx = x - x0, fy = y - y0;
    for (int c = 0; c < 4; c++) { auto P = [&](int xx, int yy) { return (double)atlPx(0, cell, xx, yy)[c]; };
      o[c] = (float)((P(x0, y0) * (1 - fx) + P(x0 + 1, y0) * fx) * (1 - fy) + (P(x0, y0 + 1) * (1 - fx) + P(x0 + 1, y0 + 1) * fx) * fy); } };
  std::vector<Col> V((size_t)(g + 1) * (g + 1));
  for (int j = 0; j <= g; j++) for (int i = 0; i <= g; i++) { float o[4]; at((double)i / g, (double)j / g, o); V[(size_t)j * (g + 1) + i] = Col(o[0], o[1], o[2], o[3] / 255.f); }
  for (int j = 0; j < g; j++) for (int i = 0; i < g; i++) {
    const Col &a = V[(size_t)j * (g + 1) + i], &b = V[(size_t)j * (g + 1) + i + 1], &c = V[(size_t)(j + 1) * (g + 1) + i + 1], &d = V[(size_t)(j + 1) * (g + 1) + i];
    float mx = std::max(std::max(a.a, b.a), std::max(c.a, d.a)), av = (a.a + b.a + c.a + d.a) / 4; if (mx < .03f || (opaque && av < .5f)) continue;
    float x0 = -1 + 2.f * i / g, x1 = -1 + 2.f * (i + 1) / g, y0 = 1 - 2.f * j / g, y1 = 1 - 2.f * (j + 1) / g;
    auto op = [&](Col q) { if (opaque) q.a = 1; return q; };
    out.push_back({{x0, x1, x1}, {y0, y0, y1}, {op(a), op(b), op(c)}}); out.push_back({{x0, x1, x0}, {y0, y1, y1}, {op(a), op(c), op(d)}}); }
  return &out; }
static void customLogosLoad() {
  if (g_loaded) return; g_loaded = true;
  for (const std::string &dir : {plat_asset_dir() + "logos/", plat_data_dir() + "logos/"}) for (auto &f : plat_list_dir(dir)) {   // (the memory card's folder read last, so it wins)
    if (f.size() < 5) continue; std::string ext = f.substr(f.size() - 4); for (auto &c : ext) c = (char)std::tolower((unsigned char)c); if (ext != ".png") continue;
    g_files[upKey(f.substr(0, f.size() - 4))] = dir + f; }
  for (auto it = g_files.begin(); it != g_files.end();) { std::string bytes, rgba, why; int w = 0, h = 0;
    if (!plat_read_file(it->second, bytes) || !pngDecode(bytes, w, h, rgba, &why)) { plat_log("logo " + it->second + " skipped: " + (why.empty() ? "unreadable" : why)); it = g_files.erase(it); continue; }
    if ((int)g_cellOf.size() >= NCELL) { plat_log("logo " + it->second + ": more than 64 logos, not shown on the menus"); ++it; continue; }
    if (g_atl.empty()) g_atl.assign((size_t)AW * AH * 4, 0);
    const int cell = (int)g_cellOf.size(); g_cellOf[it->first] = cell;
    std::vector<float> sq = fitSquare((const unsigned char *)rgba.data(), w, h, C0, 4);
    for (int y = 0; y < C0; y++) for (int x = 0; x < C0; x++) { const float *q = &sq[((size_t)y * C0 + x) * 4]; unsigned char *o = atlPx(0, cell, x, y); for (int c = 0; c < 4; c++) o[c] = (unsigned char)std::lround(std::max(0.f, std::min(255.f, q[c]))); }
    for (int l = 1; l <= 2; l++) { const int cs = C0 >> l;   // (each smaller copy: 2 x 2 averages of the one above, weighted by how solid each pixel is)
      for (int y = 0; y < cs; y++) for (int x = 0; x < cs; x++) { double v[4] = {0, 0, 0, 0}, a = 0;
        for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) { const unsigned char *q = atlPx(l - 1, cell, x * 2 + i, y * 2 + j); for (int c = 0; c < 3; c++) v[c] += q[c] * (q[3] + 1.0); a += q[3] + 1.0; v[3] += q[3]; }
        unsigned char *o = atlPx(l, cell, x, y); for (int c = 0; c < 3; c++) o[c] = (unsigned char)std::lround(v[c] / a); o[3] = (unsigned char)std::lround(v[3] / 4); } }
    plat_log("logo " + it->first + " from " + it->second); ++it; }
}
// the 2D screens' copy: which part of texture slot 6 to draw, picked by how big it's drawn (px: across, on screen)
bool customLogo2D(const std::string &key, double px, float uv[4], int &tex, bool live) {
  customLogosLoad(); auto it = g_cellOf.find(upKey(key)); if (it == g_cellOf.end()) return false;
  if (px > 128 && live) {   // drawn big: the game's own sharp copies (texture slots 4 and 5) - a new one at most every so often, so
    // a screen with several big logos can't keep swapping them in and out (the rest use the 128 copy meanwhile)
    static double lastLoad = -1e9; const std::string k = upKey(key); const bool in = g_slotKey[0] == k || g_slotKey[1] == k;
    if (in || plat_now_ms() - lastLoad > 400) { if (!in) lastLoad = plat_now_ms(); if (customLogo(key, uv, px, tex)) return true; } }
  if (!g_atlUp) { plat_tex(6, AW, AH, g_atl.data()); g_atlUp = true; }   // (sent the first time one is drawn: the screen is up by then)
  const int l = px > 80 ? 0 : px > 40 ? 1 : 2, cs = C0 >> l, cell = it->second, ox = (l == 0 ? 0 : l == 1 ? 1024 : 1536) + (cell % 8) * cs, oy = (cell / 8) * cs;
  uv[0] = (ox + .5f) / AW; uv[1] = (oy + .5f) / AH; uv[2] = (ox + cs - .5f) / AW; uv[3] = (oy + cs - .5f) / AH; tex = 6; return true; }
