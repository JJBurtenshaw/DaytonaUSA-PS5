/* On-screen build progress for the Daytona PS5 installer.
 * Video-out setup and tile layout are adapted from the PS5 SDL port
 * (SDL_ps5video.c / SDL_ps5tilemap.c, (c) 2026 John Tornblom, zlib licence).
 * Altered: reduced to a single fixed 1920x1080 progress screen.
 * Text uses stb_easy_font (public domain / MIT, Sean Barrett). */
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/event.h>
#include "stb_easy_font.h"
#include "progress.h"

typedef struct { void *data; uint64_t junk0[3]; } VBuf;
typedef struct { uint8_t junk0[80]; } VAttr;
int sceSystemServiceHideSplashScreen(void);
int sceKernelAllocateMainDirectMemory(size_t, size_t, int, intptr_t*);
int sceKernelMapDirectMemory(void**, size_t, int, int, intptr_t, size_t);
int sceKernelCreateEqueue(struct kevent **, const char *);
int sceKernelWaitEqueue(struct kevent*, struct kevent*, int, int*, unsigned*);
int sceVideoOutOpen(int, int, int, const void*);
int sceVideoOutAddFlipEvent(struct kevent*, int, void*);
int sceVideoOutSetFlipRate(int, int);
int sceVideoOutSubmitFlip(int, int, uint32_t, int64_t);
void sceVideoOutSetBufferAttribute2(VAttr*, uint64_t, uint32_t, uint32_t, uint32_t, uint64_t, uint32_t, uint64_t);
int sceVideoOutRegisterBuffers2(int, int, int, VBuf*, int, VAttr*, int, void*);

#define W 1920
#define H 1080
#define TW 512
#define TH 128

static uint32_t tile_off(uint32_t x, uint32_t y) {
  return (((x) & 1u) << 0 | ((x >> 1) & 1u) << 1 | ((y >> 0) & 1u) << 2 |
          ((y >> 1) & 1u) << 3 | ((y >> 2) & 1u) << 4 | ((x >> 2) & 1u) << 5 |
          (((x >> 3) ^ (y >> 3)) & 1u) << 6 | (((x >> 4) ^ (y >> 4)) & 1u) << 7 |
          (((x >> 6) ^ (y >> 5)) & 1u) << 8 | (((x >> 5) ^ (y >> 6)) & 1u) << 9 |
          ((y >> 3) & 1u) << 10 | ((x >> 4) & 1u) << 11 | ((y >> 6) & 1u) << 12 |
          ((x >> 6) & 1u) << 13 | ((x >> 7) & 1u) << 14 | ((x >> 8) & 1u) << 15);
}

static uint32_t colb[W], colt[W], rowb[H], rowt[H];
static uint32_t *fb;            /* linear frame */
static VBuf vbuf[2];
static int vh = -1;
static struct kevent *eq;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static char st_title[128] = "Daytona USA", st_stage[160] = "Starting", st_detail[160] = "", st_note[160] = "";
static char st_list[4096] = "";
static double st_frac = 0;
static double sg_lo = 0, sg_hi = 0, sg_exp = 1; static struct timespec sg_t0; static int sg_on = 0;
static int st_state = 0; /* 0 running 1 done 2 failed */
static int st_nobar = 0;  /* message-only screen: no bar, percentage or time */
static double st_total = 70; /* expected seconds for the whole build, for the time-left estimate */
static int st_end_secs = -1; /* elapsed seconds frozen when the build finishes */
static struct timespec t0;
static volatile int running = 0;

#define RGB(r,g,b) (0xFF000000u | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r))

static void rect(int x, int y, int w, int h, uint32_t c) {
  if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
  if (x + w > W) w = W - x; if (y + h > H) h = H - y;
  for (int j = 0; j < h; j++) { uint32_t *p = fb + (size_t)(y + j) * W + x; for (int i = 0; i < w; i++) p[i] = c; }
}

static float qbuf[16 * 4 * 1200 / 4];
static int text_w(const char *s, int scale) { return stb_easy_font_width((char*)s) * scale; }
static void text(int x, int y, const char *s, int scale, uint32_t c) {
  int n = stb_easy_font_print(0, 0, (char*)s, NULL, qbuf, sizeof qbuf);
  for (int q = 0; q < n; q++) {
    float *v = qbuf + q * 16; /* 4 verts x (x,y,z,color) */
    int x0 = (int)v[0], y0 = (int)v[1], x1 = (int)v[8], y1 = (int)v[9];
    rect(x + x0 * scale, y + y0 * scale, (x1 - x0) * scale, (y1 - y0) * scale, c);
  }
}

/* Message screen with a list of rows ("name\tstatus"): up to 19 rows a column, two columns,
 * "and N more" after that. Names and statuses each line up in their own column. */
static int list_row(const char **p, char *name, char *status, size_t cap) {
  if (!**p) return 0;
  const char *e = strchr(*p, '\n'); size_t l = e ? (size_t)(e - *p) : strlen(*p);
  const char *t = memchr(*p, '\t', l); size_t nl = t ? (size_t)(t - *p) : l;
  size_t sl = t ? l - nl - 1 : 0;
  if (nl >= cap) nl = cap - 1; if (sl >= cap) sl = cap - 1;
  memcpy(name, *p, nl); name[nl] = 0; memcpy(status, t ? t + 1 : "", sl); status[sl] = 0;
  *p = e ? e + 1 : *p + l; return 1;
}
static void draw_list_screen(const char *title, const char *stage, const char *detail, const char *list, int state) {
  text((W - text_w(title, 5)) / 2, 120, title, 5, RGB(255, 255, 255));
  uint32_t stc = state == 2 ? RGB(255, 120, 120) : state == 1 ? RGB(120, 230, 150) : RGB(200, 210, 230);
  text((W - text_w(stage, 4)) / 2, 230, stage, 4, stc);
  if (detail[0]) text((W - text_w(detail, 3)) / 2, 300, detail, 3, RGB(150, 160, 180));
  enum { ROWS = 19, Y0 = 380, DY = 30, S = 2 };
  char name[96], status[96]; const char *p;
  int n = 0, nw = 0, sw = 0;
  for (p = list; list_row(&p, name, status, sizeof name); n++) {
    int a = text_w(name, S), b = text_w(status, S); if (a > nw) nw = a; if (b > sw) sw = b; }
  int cols = n > ROWS ? 2 : 1, shown = n > 2 * ROWS ? 2 * ROWS - 1 : n;
  int colw = nw + 30 + sw, gap = 80;
  int x0 = (W - (cols * colw + (cols - 1) * gap)) / 2; if (x0 < 40) x0 = 40;
  p = list;
  for (int i = 0; i < shown && list_row(&p, name, status, sizeof name); i++) {
    int x = x0 + (i / ROWS) * (colw + gap), y = Y0 + (i % ROWS) * DY;
    text(x, y, name, S, RGB(255, 255, 255)); text(x + nw + 30, y, status, S, RGB(255, 170, 110)); }
  if (shown < n) { char more[96]; snprintf(more, sizeof more, "and %d more (see /data/daytona-build-log.txt)", n - shown);
    text(x0 + colw + gap, Y0 + (ROWS - 1) * DY, more, S, RGB(150, 160, 180)); }
  if (state != 0) { const char *x = "Press X to close"; text((W - text_w(x, 4)) / 2, Y0 + ROWS * DY + 60, x, 4, RGB(255, 255, 255)); }
}

static void draw(void) {
  char title[128], stage[160], detail[160], note[160]; double f; int state;
  pthread_mutex_lock(&mu);
  memcpy(title, st_title, sizeof title); memcpy(stage, st_stage, sizeof stage);
  memcpy(detail, st_detail, sizeof detail); memcpy(note, st_note, sizeof note); f = st_frac; state = st_state;
  pthread_mutex_unlock(&mu);
  struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
  pthread_mutex_lock(&mu);
  if (sg_on && state == 0) {
    double e = (t.tv_sec - sg_t0.tv_sec) + (t.tv_nsec - sg_t0.tv_nsec) * 1e-9;
    double k = e / sg_exp; if (k > 0.95) k = 0.95;   /* never claim a stage is done early */
    double g = sg_lo + (sg_hi - sg_lo) * k;
    if (g > st_frac) st_frac = g;
    f = st_frac;
  }
  pthread_mutex_unlock(&mu);
  if (f < 0) f = 0; if (f > 1) f = 1;
  double el = (t.tv_sec - t0.tv_sec) + (t.tv_nsec - t0.tv_nsec) * 1e-9;
  int nobar, endsecs; double total;
  pthread_mutex_lock(&mu); nobar = st_nobar; endsecs = st_end_secs; total = st_total; pthread_mutex_unlock(&mu);
  rect(0, 0, W, H, RGB(12, 16, 28));
  static char list[sizeof st_list];
  pthread_mutex_lock(&mu); memcpy(list, st_list, sizeof list); pthread_mutex_unlock(&mu);
  if (list[0] && nobar) { draw_list_screen(title, stage, detail, list, state); return; }
  text((W - text_w(title, 6)) / 2, 260, title, 6, RGB(255, 255, 255));
  uint32_t stc = state == 2 ? RGB(255, 120, 120) : state == 1 ? RGB(120, 230, 150) : RGB(200, 210, 230);
  text((W - text_w(stage, 4)) / 2, 420, stage, 4, stc);
  if (note[0] && state == 0) text((W - text_w(note, 3)) / 2, 470, note, 3, RGB(150, 160, 180));
  int bx = 260, by = 520, bw = W - 520, bh = 56;
  if (!nobar) {
    uint32_t fill = state == 2 ? RGB(220, 60, 60) : state == 1 ? RGB(60, 200, 110) : RGB(255, 170, 30);
    rect(bx - 4, by - 4, bw + 8, bh + 8, RGB(90, 100, 120));
    rect(bx, by, bw, bh, RGB(30, 36, 52));
    rect(bx, by, (int)(bw * f), bh, fill);
    char line[96];
    if (state == 0) {
      /* time left from the measured stage model, scaled by how fast this console is going */
      double left = (1 - f) * total;
      if (f > 0.15 && el > 5) { double k = el / (f * total); if (k < 0.6) k = 0.6; if (k > 2.0) k = 2.0; left *= k; }
      int l = (int)(left + 0.5);
      if (l <= 3) snprintf(line, sizeof line, "%d%%   Almost done", (int)(f * 100));
      else snprintf(line, sizeof line, "%d%%   About %d:%02d left", (int)(f * 100), l / 60, l % 60);
    } else if (state == 1) {
      int e = endsecs >= 0 ? endsecs : (int)el;
      snprintf(line, sizeof line, "100%%   Finished in %d:%02d", e / 60, e % 60);
    } else snprintf(line, sizeof line, "%d%%", (int)(f * 100));
    text((W - text_w(line, 4)) / 2, by + bh + 40, line, 4, RGB(255, 255, 255));
  }
  int dy = nobar ? by : by + bh + 140;
  if (detail[0]) text((W - text_w(detail, 3)) / 2, dy, detail, 3, RGB(150, 160, 180));
  if (state != 0) { const char *x = "Press X to close"; text((W - text_w(x, 4)) / 2, nobar ? by + 160 : by + bh + 240, x, 4, RGB(255, 255, 255)); }
}

static void present(int idx) {
  uint32_t *dst = (uint32_t*)vbuf[idx].data;
  for (int y = 0; y < H; y++) {
    const uint32_t *s = fb + (size_t)y * W; uint32_t rb = rowb[y], rt = rowt[y];
    for (int x = 0; x < W; x++) dst[rb + colb[x] + (colt[x] ^ rt)] = s[x];
  }
}

static void *loop(void *arg) {
  (void)arg; uint32_t frame = 0; struct kevent ev; int n;
  while (running) {
    int idx = frame & 1;
    draw(); present(idx);
    sceVideoOutSubmitFlip(vh, idx, 1, frame++);
    sceKernelWaitEqueue(eq, &ev, 1, &n, 0);
    int st; pthread_mutex_lock(&mu); st = st_state; pthread_mutex_unlock(&mu);
    usleep(st ? 50000 : 250000);
  }
  return 0;
}

int progress_start(const char *title) {
  static uint32_t lin[W * H];
  fb = lin;
  clock_gettime(CLOCK_MONOTONIC, &t0);
  if (title) progress_set_title(title);
  for (uint32_t x = 0; x < W; x++) { colb[x] = (x / TW) * (TW * TH); colt[x] = tile_off(x % TW, 0); }
  for (uint32_t y = 0; y < H; y++) { rowb[y] = (y / TH) * (TH * W); rowt[y] = tile_off(0, y % TH); }
  sceSystemServiceHideSplashScreen();
  vh = sceVideoOutOpen(0xff, 0, 0, NULL);
  if (vh < 0) return -1;
  size_t sz = 0x4000000; intptr_t pa = 0; void *va = 0;
  if (sceKernelAllocateMainDirectMemory(sz, 0x20000, 3, &pa)) return -2;
  if (sceKernelMapDirectMemory(&va, sz, 0x33, 0, pa, 0x20000)) return -3;
  memset(va, 0, sz);
  vbuf[0].data = va; vbuf[1].data = (char*)va + sz / 2;
  if (sceKernelCreateEqueue(&eq, "progress flip")) return -4;
  if (sceVideoOutAddFlipEvent(eq, vh, 0)) return -5;
  sceVideoOutSetFlipRate(vh, 0);
  VAttr a; memset(&a, 0, sizeof a);
  sceVideoOutSetBufferAttribute2(&a, 0x8000000022000000UL, 0, W, H, 0, 0, 0);
  if (sceVideoOutRegisterBuffers2(vh, 0, 0, vbuf, 2, &a, 0, NULL)) return -6;
  running = 1;
  pthread_t th; pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 1 << 20);
  if (pthread_create(&th, &at, loop, 0)) { running = 0; return -7; }
  return 0;
}

void progress_set_title(const char *t) { pthread_mutex_lock(&mu); snprintf(st_title, sizeof st_title, "%s", t); pthread_mutex_unlock(&mu); }
void progress_set(const char *stage, double frac) {
  pthread_mutex_lock(&mu);
  if (stage) snprintf(st_stage, sizeof st_stage, "%s", stage);
  if (frac >= st_frac || frac == 0) st_frac = frac;  /* never move backwards mid-run */
  pthread_mutex_unlock(&mu);
}
void progress_note(const char *d) { pthread_mutex_lock(&mu); snprintf(st_note, sizeof st_note, "%s", d ? d : ""); pthread_mutex_unlock(&mu); }
void progress_list(const char *l) { pthread_mutex_lock(&mu); snprintf(st_list, sizeof st_list, "%s", l ? l : ""); pthread_mutex_unlock(&mu); }
void progress_detail(const char *d) { pthread_mutex_lock(&mu); snprintf(st_detail, sizeof st_detail, "%s", d ? d : ""); pthread_mutex_unlock(&mu); }
void progress_finish(int ok, const char *msg) {
  struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
  pthread_mutex_lock(&mu); st_state = ok ? 1 : 2; if (ok) st_frac = 1; st_end_secs = (int)(t.tv_sec - t0.tv_sec);
  if (msg) snprintf(st_stage, sizeof st_stage, "%s", msg); pthread_mutex_unlock(&mu);
}

void progress_stage(const char *label, double lo, double hi, double expected_secs) {
  pthread_mutex_lock(&mu);
  if (label) snprintf(st_stage, sizeof st_stage, "%s", label);
  if (lo > st_frac) st_frac = lo;
  sg_lo = lo; sg_hi = hi; sg_exp = expected_secs > 0.1 ? expected_secs : 0.1;
  clock_gettime(CLOCK_MONOTONIC, &sg_t0); sg_on = 1;
  pthread_mutex_unlock(&mu);
}

void progress_message_only(int on) { pthread_mutex_lock(&mu); st_nobar = on; pthread_mutex_unlock(&mu); }
void progress_set_total(double secs) { pthread_mutex_lock(&mu); if (secs > 1) st_total = secs; pthread_mutex_unlock(&mu); }

/* Controller: wait for a fresh press of X. Pad layout as in ps5-native-app-boilerplate (GPL-3.0). */
typedef struct { uint32_t buttons; uint8_t sticks[6]; uint8_t r0[66]; int32_t connected; uint64_t ts; uint8_t r1[32]; } PadSample;
int sceUserServiceInitialize(const void *);
int sceUserServiceGetInitialUser(int *);
int scePadInit(void);
int scePadOpen(int, int, int, const void *);
int scePadRead(int, PadSample *, int);
int progress_wait_x(int timeout_secs) {
  static int pad = -2;
  if (pad == -2) { int user = 0; pad = -1; sceUserServiceInitialize(NULL);
    if (sceUserServiceGetInitialUser(&user) == 0 && scePadInit() >= 0) pad = scePadOpen(user, 0, 0, NULL); }
  uint32_t held = 0xFFFFFFFFu; /* ignore a button already down when the wait starts */
  PadSample s[16];
  for (int i = 0; timeout_secs <= 0 || i < timeout_secs * 20; i++) {
    if (pad >= 0) {
      int n = scePadRead(pad, s, 16);
      for (int k = 0; k < n; k++) { uint32_t b = s[k].buttons; if (b & ~held & 0x4000u) return 1; held = b; }
      if (n <= 0 && held == 0xFFFFFFFFu) held = 0;
    }
    usleep(50000);
  }
  return 0;
}
