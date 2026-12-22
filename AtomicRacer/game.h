// Atomic Racer (Arduboy): ігрова логіка.
// Логіка перенесена з декомпільованого оригіналу (класи Main, p, i, g, q, k, r, t).
// Фіксована точка як в оригіналі: 4096 = 1.0.
#pragma once
#define NOINLINE __attribute__((noinline))
#ifndef TIME_SCALE
#define TIME_SCALE 92      // % від часу оригіналу (100 = як у грі 2004 р.; менше = складніше)
#endif
#ifndef STEER_DEG10
#define STEER_DEG10 145    // макс. кут носа машини відносно дороги, у десятих градуса (чутливість керма)
#endif
#define STEER_LAG_MS 70    // за скільки мс ніс доходить до кута керма, поки кнопка натиснута
#define STEER_BACK_MS 45   // за скільки мс ніс вирівнюється після відпускання (без «допливання»)
#define STEER_RAMP 131072L // швидкість, з якою кермо доходить до упору (за 1024 мс)
#define CAM_YAW 55         // % повороту камери слідом за носом машини
#define CRASH_STUN_MS 2000 // простій після серйозної аварії (в оригіналі 4000)
#ifndef SPEED_FEEL
#define SPEED_FEEL 150     // % швидкості руху світу відносно оригіналу (спідометр не змінюється)
#endif
#include "tracks.h"
#include "gfx.h"

#define SCR_W 128
#define SCR_H 64
#define HALF_H 32          // оригінал: (H+1)/2
#define PROJ 5             // h.D для ширини <= 130 px
#define SEG_LEN 12288L
#define DRAW_DIST 204800L
#define MAX_TRAFFIC 6
#define RING 18          // потрібно >= DRAW_DIST/SEG_LEN + 1

// ------------------------------------------------------------------ дисплей
static uint8_t* sbuf;
static inline void px(int16_t x, int16_t y, bool on) {
  if ((uint16_t)x >= SCR_W || (uint16_t)y >= SCR_H) return;
  uint8_t* b = sbuf + ((y >> 3) << 7) + x; uint8_t m = 1 << (y & 7);
  if (on) *b |= m; else *b &= ~m;
}
// Шаблони заливки (замість кольорів): 0 чорний .. 4 білий
static inline uint8_t patRow(uint8_t p, int16_t y) {   // 8-бітна маска шаблону для рядка
  switch (p) { case 0: return 0; case 2: return (y & 1) ? 0 : ((y & 2) ? 0xAA : 0x55);
               case 3: return (y & 1) ? 0xAA : 0x55; default: return 0xFF; }
}
static const uint8_t BITM[8] PROGMEM = {1, 2, 4, 8, 16, 32, 64, 128};
#define BIT(y) pgm_read_byte(&BITM[(y) & 7])
// заливка рядка візерунком з періодом 2 (pr — маска рядка)
NOINLINE static void fillPat(uint8_t* b, uint8_t x0, uint8_t x1, uint8_t pr, uint8_t m, uint8_t nm) {
  if (x0 >= x1) return;
  uint8_t n = x1 - x0; b += x0;
  if (pr == 0) { do *b++ &= nm; while (--n); return; }
  bool on = (x0 & 1) ? (pr & 2) : (pr & 1);
  if (on) { for (; n >= 2; n -= 2, b += 2) { b[0] |= m; b[1] &= nm; } if (n) *b |= m; }
  else    { for (; n >= 2; n -= 2, b += 2) { b[0] &= nm; b[1] |= m; } if (n) *b &= nm; }
}
static void hspan(int16_t x0, int16_t x1, int16_t y, uint8_t p) {
  if ((uint16_t)y >= SCR_H) return;
  if (x0 < 0) x0 = 0; if (x1 > SCR_W - 1) x1 = SCR_W - 1;
  if (x0 > x1) return;
  uint8_t* b = sbuf + ((y >> 3) << 7); uint8_t m = BIT(y), pr = patRow(p, y);
  if (pr == 0xFF) { b += x0; uint8_t n = x1 - x0 + 1; do *b++ |= m; while (--n); return; }
  if (pr == 0) { b += x0; uint8_t n = x1 - x0 + 1, nm = ~m; do *b++ &= nm; while (--n); return; }
  fillPat(b, x0, x1 + 1, pr, m, ~m);
}
static int16_t clipBottom = SCR_H;
static void frect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t p) {
  if (w <= 0 || h <= 0) return;
  int16_t y1 = y + h; if (y1 > clipBottom) y1 = clipBottom; if (y < 0) y = 0;
  for (int16_t yy = y; yy < y1; yy++) hspan(x, x + w - 1, yy, p);
}
// Спрайт: w, h, рядки (MSB зліва), маска. sx..sw — вирізка для шрифтів.
static bool blitFlip = false;              // дзеркальне відображення по горизонталі
static void blitPart(const uint8_t* s, int16_t dx, int16_t dy, int16_t sx, int16_t sy, int16_t sw, int16_t sh) {
  uint8_t w = pgm_read_byte(s), h = pgm_read_byte(s + 1);
  bool spans = w & 0x80; w &= 0x7F; uint8_t bw = (w + 7) >> 3;   // біт7 ширини: маска задана відрізками рядків
  const uint8_t* pix = s + 2; const uint8_t* msk = pix + bw * h;
  int16_t xa0 = dx < 0 ? -dx : 0, xb0 = sw; if (dx + xb0 > SCR_W) xb0 = SCR_W - dx;
  if (xa0 >= xb0) return;
  for (int16_t y = 0; y < sh; y++) {
    int16_t yy = dy + y; if (yy < 0) continue; if (yy >= clipBottom) break;
    // джерело завжди читаємо зліва направо: стовпці [c0, c1); для дзеркала пишемо на екран справа наліво
    int16_t c0 = blitFlip ? w - xb0 : sx + xa0, c1 = blitFlip ? w - xa0 : sx + xb0;
    if (spans) {
      int16_t m0 = pgm_read_byte(msk + (sy + y) * 2), m1 = pgm_read_byte(msk + (sy + y) * 2 + 1) + 1;
      if (m0 > c0) c0 = m0; if (m1 < c1) c1 = m1;
    }
    if (c0 >= c1) continue;
    int16_t x = blitFlip ? w - 1 - c0 : c0 - sx; int8_t step = blitFlip ? -1 : 1;
    uint8_t* d = sbuf + ((yy >> 3) << 7) + dx + x; uint8_t m = BIT(yy), nm = ~m;
    const uint8_t* pp = pix + (sy + y) * bw + (c0 >> 3); const uint8_t* mp = msk + (sy + y) * bw + (c0 >> 3);
    uint8_t bit = 0x80 >> (c0 & 7), pb = pgm_read_byte(pp), mb = spans ? 0xFF : pgm_read_byte(mp);
    uint8_t n = c1 - c0;
    if (step > 0) do {
      if (mb & bit) { if (pb & bit) *d |= m; else *d &= nm; }
      d++; bit >>= 1;
      if (!bit) { bit = 0x80; pb = pgm_read_byte(++pp); if (!spans) mb = pgm_read_byte(++mp); }
    } while (--n);
    else do {                                       // дзеркальний кадр: на екран справа наліво
      if (mb & bit) { if (pb & bit) *d |= m; else *d &= nm; }
      d--; bit >>= 1;
      if (!bit) { bit = 0x80; pb = pgm_read_byte(++pp); if (!spans) mb = pgm_read_byte(++mp); }
    } while (--n);
  }
}
static void blit(const uint8_t* s, int16_t x, int16_t y) { blitPart(s, x, y, 0, 0, pgm_read_byte(s) & 0x7F, pgm_read_byte(s + 1)); }

// ------------------------------------------------------------------ математика (клас t)
static int32_t fsin(int32_t x) {            // x = градуси << 12
  while (x >= 1474560L) x -= 1474560L;      // без операції % (ділення дороге на AVR)
  while (x < 0) x += 1474560L;
  int32_t v = x;
  if (x >= 368640L && x < 1105920L) v = 737280L - x; else if (x >= 1105920L) v = -(1474560L - x);
  int32_t u = (v * 5825L) >> 19, u2 = (u * u) >> 12;   // v / 90 через множення
  int32_t r = ((-18 * u2) >> 12) + 326; r = ((r * u2) >> 12) - 2646; r = ((r * u2) >> 12) + 6434;
  return (r * u) >> 12;
}
static inline int32_t fcos(int32_t x) { return fsin(368640L - x); }
// atan(x) у радіанах*4096 (оригінал: asin(x/sqrt(1+x^2))). Наближення x/(1+0.28x^2), похибка < 0.3°.
static int32_t fatan(int32_t x) {
  bool neg = x < 0; if (neg) x = -x;
  int32_t r;
  if (x <= 4096) r = (x << 12) / (4096 + ((((x * x) >> 12) * 1147) >> 12));
  else { int32_t y = (4096L << 12) / x; r = 6434 - (y << 12) / (4096 + ((((y * y) >> 12) * 1147) >> 12)); }
  return neg ? -r : r;
}

// ------------------------------------------------------------------ RNG (Main.a та p.b)
static int32_t rngMain = 1234, rngObj = 1;
NOINLINE static int32_t rndMain() { rngMain = ((rngMain * 171) % 30269) + 1; return rngMain & 0x7fffffff; }
NOINLINE static int32_t rndObj() { rngObj = ((rngObj * 171) % 30269) + 1; return rngObj & 0x7fffffff; }

// ------------------------------------------------------------------ траса (класи j/k/q)
// Крива траси (класи j/k): ключові точки з лінійною інтерполяцією між ними, як у пересемплюванні оригіналу.
struct Curve { const uint8_t* k; uint8_t n, last, h; int16_t ci[4]; int32_t cvv[4]; };   // h — підказка пошуку; ci/cvv — кеш точок
static Curve cCX, cWD, cHT;
static int32_t trackLen;
static inline int32_t wrapz(int32_t z) { while (z >= trackLen) z -= trackLen; while (z < 0) z += trackLen; return z; }   // без %
static int32_t cvRaw(Curve& c, int16_t i);
static int32_t cv(Curve& c, int16_t i) {
  uint8_t slot = i & 3;                         // кеш: сплайн бере 4 сусідні точки — вони лягають у 4 різні слоти
  if (c.ci[slot] == i) return c.cvv[slot];
  c.ci[slot] = i;
  return c.cvv[slot] = cvRaw(c, i);
}
static int32_t cvRaw(Curve& c, int16_t i) {
  if (i <= 0) return (int32_t)(int8_t)pgm_read_byte(c.k + c.n) << 12;
  if (i >= c.last) return (int32_t)(int8_t)pgm_read_byte(c.k + 2 * c.n - 1) << 12;
  uint8_t s = c.h;
  while (s > 0 && pgm_read_byte(c.k + s) >= i) s--;
  while (pgm_read_byte(c.k + s + 1) < i) s++;
  c.h = s;
  int16_t k0 = pgm_read_byte(c.k + s), k1 = pgm_read_byte(c.k + s + 1);
  int32_t v0 = (int8_t)pgm_read_byte(c.k + c.n + s), v1 = (int8_t)pgm_read_byte(c.k + c.n + s + 1);
  return (((k1 - i) * v0 + (i - k0) * v1) << 12) / (k1 - k0);
}
static int32_t splineEval(Curve& c, int32_t z, const int16_t T[4][17]) {
  z = wrapz(z);
  int16_t i = z >> 15; int32_t p0 = cv(c, i - 1), p1 = cv(c, i), p2 = cv(c, i + 1), p3 = cv(c, i + 2);
  uint8_t s = (z >> 11) & 15; int32_t f = (z << 1) & 4095;
#define TW(r, k) ((int32_t)(int16_t)pgm_read_word(&T[r][k]))
  int32_t v = (p0 * TW(0, s) + p1 * TW(1, s) + p2 * TW(2, s) + p3 * TW(3, s)) >> 12;
  if (f > 0) { int32_t v2 = (p0 * TW(0, s + 1) + p1 * TW(1, s + 1) + p2 * TW(2, s + 1) + p3 * TW(3, s + 1)) >> 12;
    v = (v * (4096 - f) + v2 * f) >> 12; }
  return v;
}
NOINLINE static int32_t trackX(int32_t z) { return splineEval(cCX, z, SPL_V); }
NOINLINE static int32_t trackXSlope(int32_t z) { return splineEval(cCX, z, SPL_D); }
NOINLINE static int32_t trackY(int32_t z) { return splineEval(cHT, z, SPL_V); }
NOINLINE static int32_t trackYSlope(int32_t z) { return splineEval(cHT, z, SPL_D); }
NOINLINE static int32_t trackW(int32_t z) {
  z = wrapz(z); if (z <= 0) return cv(cWD, 0);
  if (z >= ((int32_t)cWD.last << 15)) return cv(cWD, cWD.last);
  int16_t i = z >> 15; int32_t f = (z >> 3) & 4095;
  return (cv(cWD, i) * (4096 - f) + cv(cWD, i + 1) * f) >> 12;
}

// ------------------------------------------------------------------ рівні
struct LevelDef { uint32_t len; uint8_t laps; };
static const LevelDef LEVELS[5] PROGMEM = { {2883584UL, 3}, {3932160UL, 2}, {1835008UL, 4}, {5505024UL, 2}, {2359296UL, 3} };
static uint8_t level = 0, laps;
#define lapPos(i) ((int32_t)(i) * trackLen)
static inline int32_t raceLen() { return (int32_t)laps * trackLen; }

// ------------------------------------------------------------------ машини (класи g + i)
struct Car {
  int32_t x, y, z, px, pz;           // n, l, B, E, c
  int32_t w, A;                      // швидкість, цільова швидкість
  int32_t heading, J;                // d, J
  int16_t steer, bumpSteer, G;       // k, x, курс у градусах
  int16_t bump, stun;                // q, L
  bool brake : 1, ctrl : 1, holdBrake : 1, isAI : 1, sameDir : 1, ahead : 1, vis : 1, far : 1;   // far — машина далеко, спрощений рух
  int16_t laneOff; int32_t cruise;   // a, o
  int32_t dist; int16_t sx, sy;      // h, D, e
};
static uint16_t frameCountG;
static Car player; static Car traffic[MAX_TRAFFIC]; static uint8_t nTraffic;
static int32_t trafficBase[MAX_TRAFFIC];

NOINLINE static void carReset(Car& c, int32_t x, int32_t y, int32_t z) {
  c.A = 0; c.w = 0; c.brake = false; c.heading = 0; c.G = 0;
  c.px = c.x = x; c.y = y; c.pz = c.z = z;
  c.J = 0; c.steer = 0; c.bump = 0; c.stun = 0; c.bumpSteer = 0; c.vis = true; c.far = false;
}
static int32_t rdC, rdW, rdG, rdOff;          // r, p, g, I поточної машини
NOINLINE static void carRoadInfo(Car& c) {             // i.a()
  rdC = trackX(c.z);
  rdW = (trackW(c.z) * 191) >> 7;
  rdG = trackXSlope(c.z + (c.isAI ? (c.w >> 2) : 0));
  int32_t l = rdC - (rdW >> 1), r = rdC + (rdW >> 1);
  rdOff = (c.x <= l) ? c.x - l : (c.x < r ? 0 : c.x - r);
}
struct Input { bool left, right, gas, fire; };   // fire = гальмо
static const int32_t CAR_H = 2135;            // l.d>>1 (4271>>1)

static void carStep(Car& c, int32_t dt, const Input& in) {   // i.a(int,u)
  int32_t v0 = c.w;
  carRoadInfo(c);
  if (c.isAI) {
    if (c.ctrl) {
      int32_t ch = fcos(c.heading); int32_t tanH = (fsin(c.heading) << 12) / (ch ? ch : 1);
      int32_t target = rdC + ((c.laneOff * (rdW - 5324)) >> 13);
      { int32_t v_ = ((c.w >> 12) * ((target - c.x) + (rdG - tanH) * 15) * 41) >> 10;   // / 25
        c.steer = v_ > 12288 ? 12288 : (v_ < -12288 ? -12288 : v_); }
    } else c.steer = 0;
  } else if (in.left && c.ctrl) {
    { int32_t v_ = c.steer - ((STEER_RAMP * dt) >> 10); c.steer = v_ < -12288 ? -12288 : v_; }
  } else if (in.right && c.ctrl) {
    { int32_t v_ = c.steer + ((STEER_RAMP * dt) >> 10); c.steer = v_ > 12288 ? 12288 : v_; }
  } else {
    if (c.steer > 0) { int32_t v_ = c.steer - ((STEER_RAMP * dt) >> 10); c.steer = v_ < 0 ? 0 : v_; }
    if (c.steer < 0) { int32_t v_ = c.steer + ((STEER_RAMP * dt) >> 10); c.steer = v_ > 0 ? 0 : v_; }
  }
  { int32_t v_ = c.steer; if (c.bump > 0) v_ += c.bumpSteer;
    c.steer = v_ > 12288 ? 12288 : (v_ < -12288 ? -12288 : v_); }
  // газ: автоматична коробка — поки A натиснуто, машина тягне до максимуму;
  // відпущено — накат (лише опір повітря, як на нижчій передачі в оригіналі)
  if (c.ctrl) c.A = c.isAI ? c.cruise : (in.gas ? 102400L : 0);
  // гальмо
  if (c.isAI) c.brake = (c.stun > 0) && (frameCountG & 1);
  else c.brake = c.ctrl ? in.fire : c.holdBrake;
  if (!c.isAI && c.z > raceLen()) c.brake = true;
  int32_t v = c.w;
  if (dt >= 0) {
    int32_t acc = 0;
    if (c.brake && v < 102400L) acc -= 106496L;
    else if (v < c.A) acc += 131072L;
    if (v > 4096) { int32_t s = trackYSlope(c.z) >> 3; if (s < -4096) s = -4096; if (s > 4096) s = 4096; acc -= 13 * s; }
    acc -= v;
    if (c.isAI) { if (v > 0) { c.heading += c.steer; if (c.heading > 327680L) c.heading = 327680L; else if (c.heading < -327680L) c.heading = -327680L; } }
    else {
      // гравець: кермо задає кут носа відносно дороги (до STEER_DEG10/10°), ніс швидко доходить до нього;
      // після відпускання кнопки ніс вирівнюється ще швидше — машина лишається там, де закінчився маневр
      int32_t tgtH = ((int32_t)c.steer * STEER_DEG10) / 30;
      if (v == 0) tgtH = 0;
      bool back = (tgtH >= 0) ? (c.heading > tgtH) == (c.heading > 0) && c.heading > tgtH : c.heading < tgtH;
      if (!in.left && !in.right) back = true;
      int32_t d = ((tgtH - c.heading) * dt) / (back ? STEER_BACK_MS : STEER_LAG_MS);
      if ((d > 0 && c.heading + d > tgtH) || (d < 0 && c.heading + d < tgtH)) c.heading = tgtH; else c.heading += d;
    }
    c.G = c.heading >> 12;
    v += (acc * dt) >> 10; if (v < 0) v = 0; else if (v > 102400L) v = 102400L;
    int16_t gc = c.G; if (gc < -70) gc = -70; if (gc > 70) gc = 70;
    int32_t cosC = fcos((int32_t)gc << 12);
    if (c.bump > 0) { c.w = (c.w * 3687 + v * 409) >> 12; c.bump -= dt; }
    else c.w = (c.w * 2731 + v * 1365) >> 12;
    int32_t dist = (((c.w * dt) >> 10) * SPEED_FEEL) / 100;   // SPEED_FEEL: масштаб руху світу
    int32_t dz = (gc == c.G) ? dist : (dist * fcos((int32_t)c.G << 12)) / cosC;   // при |кут|<=70° cos/cos = 1
    int32_t dx = (c.isAI && c.G) ? (dist * fsin((int32_t)c.G << 12)) / cosC : 0;  // гравцю dx не потрібен
    if (c.isAI && !c.sameDir) c.z -= dz; else c.z += dz;
    if (c.isAI) c.x += dx;
    else {
      // машина їде туди, куди дивиться ніс: бічний зсув = пройдений шлях * sin(кута)
      c.J += (dist * fsin(c.heading)) >> 12;
      c.x = rdC + c.J;
    }
    c.y = trackY(c.z) + CAR_H;                   // машина завжди на дорозі (стрибки прибрано)
    if (!c.isAI) carRoadInfo(c);                 // трафіку вистачає даних дороги з початку кроку
    int32_t ex = (rdOff > 0) ? rdOff - 20480 : -20480 - rdOff;
    if (ex > 0) c.x -= (rdOff > 0) ? ex : -ex;
  }
  if (c.isAI) {
    if (c.sameDir) { if (c.x < rdC + 7986) c.x = rdC + 7986; }
    else { if (c.x > rdC - 7986) c.x = rdC - 7986; }
  }
  int32_t lo = (rdC - rdW / 2) + 5324, hi = (rdC + rdW / 2) - 5324;
  if (c.x < lo) {
    c.x = lo; c.J = c.x - rdC; if (!c.isAI && c.heading < 0) c.heading >>= 1; { int32_t v_ = c.steer + ((65536L * dt) >> 10); c.steer = v_ > 12288 ? 12288 : v_; }
    if (!c.isAI && c.w > 34133) c.w -= (c.w - 34133) >> 1;
  } else if (c.x > hi) {
    c.x = hi; c.J = c.x - rdC; if (!c.isAI && c.heading > 0) c.heading >>= 1; { int32_t v_ = c.steer - ((65536L * dt) >> 10); c.steer = v_ < -12288 ? -12288 : v_; }
    if (!c.isAI && c.w > 34133) c.w -= (c.w - 34133) >> 1;
  }
  if (c.stun > 0) c.stun -= dt;
  (void)v0;
}
#define FAR_AHEAD 230000L    // далі за цю відстань попереду машину трафіку не видно — спрощений рух
#define FAR_BEHIND 20000L
static void carUpdate(Car& c, int32_t dt, const Input& in) {  // i.b(int,u): підкроки по 100 мс
  c.px = c.x; c.pz = c.z;
  if (c.isAI) {
    int32_t d = c.z - player.z;
    if (d > FAR_AHEAD || d < -FAR_BEHIND) {      // далеко: лише рух уперед, без керма й узбіч (економія часу кадру)
      if (!c.far) { c.J = c.x - trackX(c.z); c.far = true; }   // запам'ятати зсув від центру дороги
      c.w += ((c.cruise - c.w) * dt) >> 10;
      int32_t dist = (((c.w * dt) >> 10) * SPEED_FEEL) / 100;
      if (c.sameDir) c.z += dist; else c.z -= dist;
      c.steer = 0; c.heading = 0; c.G = 0;
      if (c.stun > 0) c.stun -= dt;
      if (c.bump > 0) c.bump -= dt;
      return;
    }
    if (c.far) { c.far = false; c.x = c.px = trackX(c.z) + c.J; c.y = trackY(c.z) + CAR_H; }
  }
  while (dt >= 100) { carStep(c, 100, in); dt -= 100; }
  if (dt > 0) carStep(c, dt, in);
}

// ------------------------------------------------------------------ стан гонки (Main)
static int32_t score, scoreShown, scoreShowT, timeLeft, stateT, lapAdd, bonusY, bonus, bonusO, bonusN, lapMsgT;
static uint8_t raceState, lapIdx;   // 0 відлік, 1 гонка, 2 фініш, 4 час вийшов

NOINLINE static void addScore(int32_t n) { score += n; }
NOINLINE static void loseBonus() { if (bonus > 0) { bonusO = -bonus; bonusN = 0; } bonusY = 0; bonus = 0; }

static void carHit(Car& c, Car& other, int32_t kick, int32_t dv) {   // i.a(g,int,int)
  c.bumpSteer = kick; c.w += dv;
  if (!c.isAI && raceState == 1) {
    if (dv < 0) dv = -dv;
    if (dv >= 57344L) c.stun = CRASH_STUN_MS;   // серйозна аварія: машина блимає й не їде
  }
  (void)other;
}
static bool collides(Car& a, Car& b) {                  // g.a(p), пряма перевірка перекриття
  if (&a == &b || !b.vis || b.bump > 0 || a.bump > 0) return false;
  int32_t dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
  if (dx < 0) dx = -dx; if (dy < 0) dy = -dy; if (dz < 0) dz = -dz;
  return dx <= 9283 && dy <= 9283 && dz <= 5324;
}
static void resolve(Car& a, Car& b) {                   // p.a(g,g)
  int32_t dv = b.w - a.w, dx = b.x - a.px;
  int32_t kick = dx > 0 ? -24576 : (dx < 0 ? 24576 : 0);
  carHit(a, b, kick, (dv * 6) >> 3); carHit(b, a, -kick, -((dv * 6) >> 3));
  a.bump = b.bump = 300; loseBonus();
}

// ------------------------------------------------------------------ камера та сегменти (клас p)
// cx, h, hw — центр, висота й півширина дороги (/16), рахуються один раз при створенні сегмента
struct Seg { int32_t z; int16_t cx, h, hw, sy, xl, xr, clip; uint8_t obj, col; int16_t objOff; int16_t objSX; };   // objOff — /4
static Seg ring[RING]; static uint8_t ringHead, ringCount;
static int32_t genZ, prevCX, prevCX2; static bool colToggle; static int8_t lapGate;
static int32_t camZ, camX, camY, pitchF, pitch, yaw;

static void addSegment(int32_t z) {       // p.a(int)
  if (ringCount >= RING) return;
  Seg& s = ring[(ringHead + ringCount) % RING]; ringCount++;
  int32_t cx = trackX(z), w = (trackW(z) * 191) >> 7; s.z = z; s.obj = 0; int32_t objOff = 0;
  s.cx = cx >> 4; s.h = trackY(z) >> 4; s.hw = (w >> 1) >> 4;
  colToggle = !colToggle; s.col = colToggle ? 0 : 1;
  int32_t idx = (z % trackLen) / SEG_LEN;
  if ((idx & 255) > 127 && (idx & 127) <= 10) s.obj = 14;
  else if ((idx & 127) > 30 && (idx & 127) < 70) {
    if ((cx - prevCX) > (prevCX - prevCX2) + 682) { s.obj = 9; objOff -= (w >> 1) + 128; }
    else if ((cx - prevCX) < (prevCX - prevCX2) - 682) { s.obj = 9; objOff += (w >> 1) + 128; }
  }
  if (!s.obj && (idx & 1) == 1 && (rndObj() & 1023) < 730) {   // оригінал: кожен 4-й сегмент; частіше — краще відчуття швидкості
    uint8_t t = 4 + rndObj() % 12;
    bool city = (level % 5 == 0) || (level % 5 == 3);
    if (t == 14) t = 13; else if (t == 9) t = city ? 11 : 15;
    if (!(t == 11 && !city)) {
      int32_t side = ((rndMain() & 1) * 2) - 1; s.obj = t;
      switch (t) {
        case 7: case 8: objOff += side * (((w >> 1) + 128) + ((w * (rndObj() & 127)) >> 8)); break;
        case 12: objOff += side * ((w >> 1) + 128); break;
        case 13: objOff -= (w >> 1); break;
        case 15: objOff += side * (((w >> 1) + 8192) + ((w * (rndObj() & 127)) >> 8)); break;
        case 11: objOff += side * ((w >> 1) + 16384); break;
      }
    }
  }
  s.objOff = objOff >> 2;
  if (lapGate < laps && lapPos(lapGate + 1) <= z) { lapGate++; rngObj = 2091 + level * 213; s.obj = 20; }
  prevCX2 = prevCX; prevCX = cx;
}
static void updateSegments() {
  while (ringCount && ring[ringHead].z - camZ <= 409) { ringHead = (ringHead + 1) % RING; ringCount--; }
  while (genZ - camZ < DRAW_DIST) { genZ += SEG_LEN; addSegment(genZ); }
}
static void cameraUpdate(int32_t dt, int32_t drop) {
  camZ = player.z - SEG_LEN;
  // камера плавно повертається слідом за носом машини (лише частково) і трохи запізнюється вбік
  int32_t yawT = -(fsin(player.heading) * CAM_YAW) / 100;
  yaw += ((yawT - yaw) * dt) / 70;
  camY = drop > 0 ? trackY(0) + 12288 + drop : player.y + 4096;
  camX = player.x - ((409 * yaw) >> 12);           // камера точно за машиною, без бічного запізнення
  int32_t rate = drop != 0 ? 2500 : 25000;
  int32_t tgt = 2048 - trackYSlope(player.z);
  if (tgt > 4096) tgt = 4096; else if (tgt < -4096) tgt = -4096;
  tgt <<= 12;
  if (tgt > pitchF) { pitchF += rate * dt; if (pitchF > tgt) pitchF = tgt; }
  else { pitchF -= rate * dt; if (pitchF < tgt) pitchF = tgt; }
  pitch = pitchF >> 12;
}

// ------------------------------------------------------------------ рендер
static inline int16_t projY(int32_t y, int32_t dz) { int32_t dy = (y - camY) + (((dz - 11879) * pitch) >> 12); return HALF_H - (int16_t)((dy << PROJ) / dz); }
static inline int16_t projX(int32_t x, int32_t dz) { int32_t dx = (x - camX) + (((dz - 11879) * yaw) >> 12); return SCR_W / 2 + (int16_t)((dx << PROJ) / dz); }

static const uint8_t* bgData; static uint8_t bgTop;   // поточний фон (місто / гори)
#define GND_ROW 50                                     // з якого рядка сцени починається земля (візерунок)
static inline uint8_t bgByte(int8_t pg, uint8_t sx) { return (pg >= 0 && pg < 3) ? pgm_read_byte(bgData + pg * 96 + sx) : 0; }
static void drawBackground(int16_t horizon) {        // фон: побайтово, з вертикальним зсувом; лише над горизонтом
  int16_t y0 = HALF_H - 42 - (int16_t)(((int32_t)pitch << PROJ) >> 12);
  int16_t x0 = (int16_t)(((-camX + ((int32_t)yaw << PROJ)) >> 12) % 96); if (x0 < 0) x0 += 96;
  for (uint8_t p = 0; p < 8 && p * 8 < horizon; p++) {
    int16_t r = p * 8 - y0 - bgTop;                      // рядок смуги фону, що потрапляє в біт 0
    int8_t pg = r >= 0 ? (r >> 3) : -((-r + 7) >> 3); uint8_t sh = r - pg * 8;
    int16_t gs = y0 + GND_ROW - p * 8;                   // з якого біта цієї сторінки починається земля
    uint8_t gm = gs <= 0 ? 0xFF : (gs >= 8 ? 0 : (uint8_t)(0xFF << gs));
    uint8_t* dst = sbuf + (p << 7);
    uint8_t sx = (96 - x0) % 96;
    for (uint8_t x = 0; x < SCR_W; x++) {
      uint8_t lo = bgByte(pg, sx), hi = bgByte(pg + 1, sx);
      dst[x] = (sh ? (uint8_t)((lo >> sh) | (hi << (8 - sh))) : lo) | (gm & ((x & 1) ? 0x44 : 0x11));
      if (++sx >= 96) sx = 0;
    }
  }
}
// 65536 / n для n = 1..64: нахил країв дороги без ділення
static const uint16_t RECIP[65] PROGMEM = {0,65535,32768,21845,16384,13107,10923,9362,8192,7282,6554,5958,5461,5041,4681,4369,4096,3855,3641,3449,3277,3121,2979,2849,2731,2621,2521,2427,2341,2260,2185,2114,2048,1986,1928,1872,1820,1771,1725,1680,1638,1598,1560,1524,1489,1456,1425,1394,1365,1337,1311,1285,1260,1237,1214,1192,1170,1150,1130,1111,1092,1074,1057,1040,1024};
static inline int32_t slope8(int16_t d, int16_t span) {   // (d << 8) / span
  return span <= 64 ? ((int32_t)d * pgm_read_word(&RECIP[span])) >> 8 : ((int32_t)d << 8) / span;
}
NOINLINE static void drawBand(Seg& n, Seg& f, int16_t clip) {   // p.a(Graphics,r,r)
  int16_t y0 = f.sy, y1 = n.sy; if (y1 > SCR_H) y1 = SCR_H; if (y1 > clip) y1 = clip;
  int16_t span = n.sy - f.sy; if (span <= 0) return;
  // сегмент ділиться навпіл (у перспективі): смуги узбіччя й розмітка вдвічі частіші — краще відчуття швидкості
  int32_t zn = n.z - camZ, zf = f.z - camZ; if (zn < 409) zn = 409;
  int16_t half = (zn << 8) / (zn + zf);
  int16_t yHalf = f.sy + (int16_t)(((int32_t)half * span + 255) >> 8);   // перший рядок ближньої половини
  int16_t ys = y0 < 0 ? 0 : y0;
  int32_t dl = slope8(n.xl - f.xl, span), dr = slope8(n.xr - f.xr, span);
  int32_t al = ((int32_t)f.xl << 8) + dl * (ys - f.sy) + 128, ar = ((int32_t)f.xr << 8) + dr * (ys - f.sy) + 128;
  for (int16_t y = ys; y < y1; y++, al += dl, ar += dr) {
    int16_t xl = al >> 8, xr = ar >> 8;
    bool nearHalf = y >= yHalf;
    uint8_t gp = (nearHalf == (bool)n.col) ? 2 : 3;      // узбіччя: 25% / 50%
    hspan(0, xl - 1, y, gp); hspan(xl, xr, y, 0); hspan(xr + 1, SCR_W - 1, y, gp);
    // бордюри-«зебри» по краях дороги: смуги, що мелькають, — головний сигнал швидкості
    if (nearHalf != (bool)n.col) { int16_t kw = ((xr - xl) >> 4) + 1; hspan(xl, xl + kw - 1, y, 4); hspan(xr - kw + 1, xr, y, 4); }
    if (nearHalf) { int16_t cm = (xl + xr) >> 1; hspan(cm, cm + 1, y, 4); }   // центральна розмітка
  }
}
// Об'єкти узбіччя (клас r) як таблиця прямокутників в одиницях u = розмір/8:
// {dx, dy (вгору від землі), w, h, заливка}; 0 = чорний, 3 = 50%, 4 = білий.
static const int8_t OBJ_RECTS[][5] PROGMEM = {
  /* 7  синій знак     */ {-3,15,6,7,0}, {-2,14,4,5,4}, {-1,8,2,8,0},
  /* 8  трикутний знак */ {-1,8,2,8,0}, {-3,15,6,7,0}, {-2,14,4,5,4},
  /* 9  стовпчик       */ {-1,8,2,8,0}, {-1,8,2,1,4},
  /* 12 дерево         */ {-5,26,9,2,0}, {-5,26,1,3,0}, {3,26,1,3,0}, {-2,26,3,26,0},
  /* 13 ліхтар         */ {-2,24,2,24,0}, {-2,24,7,1,0}, {3,24,3,3,0}, {3,22,3,1,4},
  /* 15 жовтий об'єкт  */ {-12,11,24,8,0}, {-12,4,2,4,0}, {11,11,2,11,0}, {-10,9,21,4,4},
  /* 11 будинок        */ {-12,40,24,40,0}, {-10,38,20,36,2},
};
// тип -> (перший рядок таблиці, кількість)
static const uint8_t OBJ_INDEX[16][2] PROGMEM = {
  {0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,3},{3,3},{6,2},{0,0},{20,2},{8,4},{12,4},{0,0},{16,4} };
static void drawObject(Seg& s, int32_t dz) {
  int16_t x = s.objSX, y = s.sy;
  if (s.obj == 20) {                          // ворота кола
    int16_t t = (2048L << PROJ) / dz; if (t < 1) t = 1; int16_t hgt = (14336L << PROJ) / dz;
    frect(s.xl - t, y - hgt, t, hgt, 4); frect(s.xr, y - hgt, t, hgt, 4); frect(s.xl, y - hgt, s.xr - s.xl, (t * 3) >> 1, 4);
    return;
  }
  int32_t d8 = dz - 8192; if (d8 < 0 || d8 > 128341L) return;
  int16_t u = ((1024L << (PROJ + 3)) / dz) >> 3; if (u < 1) u = 1;
  if (s.obj == 14) {                          // арка над дорогою
    frect(s.xl - 3 * u, y - 15 * u, 3 * u, 15 * u, 3); frect(s.xr, y - 15 * u, 3 * u, 15 * u, 3);
    frect(s.xl - u, y - 15 * u, (s.xr - s.xl) + 2 * u, 3 * u, 3);
    return;
  }
  uint8_t first = pgm_read_byte(&OBJ_INDEX[s.obj & 15][0]), cnt = pgm_read_byte(&OBJ_INDEX[s.obj & 15][1]);
  for (uint8_t i = first; i < first + cnt; i++) {
    const int8_t* r = OBJ_RECTS[i];
    frect(x + (int8_t)pgm_read_byte(r) * u, y - (int8_t)pgm_read_byte(r + 1) * u,
          (int8_t)pgm_read_byte(r + 2) * u, (int8_t)pgm_read_byte(r + 3) * u, pgm_read_byte(r + 4));
  }
}
NOINLINE static void drawCar(Car& c) {
  const uint8_t* spr; uint8_t idxP = 2;
  if (!c.isAI) {
    // симетричний вибір кадру за модулем керма: 0 — прямо ... 3 — повний поворот
    int32_t a = c.heading < 0 ? -c.heading : c.heading;       // кадр — за реальним кутом носа
    // 3 кадри: 2 — прямо, 1 — легкий поворот, 0 — середній (вправо — дзеркально)
    uint8_t q = (a * 30) / (STEER_DEG10 * 4096L); if (q > 2) q = 2;
    uint8_t idx = 2 - q;
    if (c.heading > 0 && idx < 2) blitFlip = true;          // поворот вправо — дзеркальні кадри
    idxP = idx; spr = (const uint8_t*)pgm_read_ptr(&SPR_PLAYER[idx]);
    if (c.stun > 0 && (frameCountG & 2)) return;       // миготіння після аварії
  } else {
    if (c.dist > 136533L) return;
    // ширина машини на екрані = (10648 << 5) / dist: >=17 px — близько, >=8 — середня, далі — далеко
    uint8_t i = c.dist <= 20000L ? 0 : (c.dist <= 42600L ? 1 : 2);
    spr = (const uint8_t*)pgm_read_ptr(c.sameDir ? &SPR_REAR[i] : &SPR_FRONT[i]);
  }
  // вирівнювання: по центру, низ спрайта на рівні коліс (для гравця — sy + 11, як в оригіналі)
  uint8_t w = pgm_read_byte(spr) & 0x7F, ax = w >> 1;
  if (!c.isAI) { ax = pgm_read_byte(&PLAYER_AX[idxP]); if (blitFlip) ax = w - 1 - ax; }
  blit(spr, c.sx - ax, c.sy + (int16_t)(135168L / c.dist) - pgm_read_byte(spr + 1));
  blitFlip = false;
}
static Car* order[MAX_TRAFFIC + 1];
// v * 32 / dz через один множник: inv = 2^24 / dz (для dz >= 4096), інакше — точне ділення
NOINLINE static int16_t pdiv(int32_t v, int32_t dz, int32_t inv) {
  return inv ? (int16_t)(((v >> 4) * inv) >> 15) : (int16_t)((v << PROJ) / dz);
}
static void projectSeg(Seg* s, int32_t cx, int32_t h, int32_t hw) {
  int32_t dz = s->z - camZ; if (dz < 409) dz = 409;
  int32_t inv = dz >= 4096 ? (1L << 24) / dz : 0;
  int32_t dy = (h - camY) + (((dz - 11879) * pitch) >> 12);
  s->sy = HALF_H - pdiv(dy, dz, inv);
  int32_t dx = (cx - camX) + (((dz - 11879) * yaw) >> 12);
  s->xl = pdiv(dx - hw, dz, inv) + SCR_W / 2; s->xr = pdiv(dx + hw, dz, inv) + SCR_W / 2;
  if (s->obj) s->objSX = pdiv(dx + ((int32_t)s->objOff << 2), dz, inv) + SCR_W / 2;
}
static void render() {
  // 1) проєкція сегментів від ближнього до дальнього (без малювання) — щоб знати лінію горизонту
  Seg nearS; int16_t clip = SCR_H;
  nearS = ring[ringHead]; nearS.z = camZ + 409; nearS.obj = 0;
  projectSeg(&nearS, trackX(nearS.z), trackY(nearS.z), ((trackW(nearS.z) * 191) >> 7) / 2);
  if (nearS.sy < clip) clip = nearS.sy;
  for (uint8_t i = 0; i < ringCount; i++) {
    Seg* s = &ring[(ringHead + i) % RING];
    projectSeg(s, (int32_t)s->cx << 4, (int32_t)s->h << 4, (int32_t)s->hw << 4);
    if (s->sy < clip) clip = s->sy;
  }
  // 2) фон лише над горизонтом, потім смуги дороги
  drawBackground(clip);
  clip = SCR_H; Seg* prev = &nearS;
  if (nearS.sy < SCR_H) for (int16_t y = nearS.sy < 0 ? 0 : nearS.sy; y < SCR_H; y++) hspan(0, SCR_W - 1, y, 0);
  if (nearS.sy < clip) clip = nearS.sy;
  nearS.clip = clip;
  for (uint8_t i = 0; i < ringCount; i++) {
    Seg* s = &ring[(ringHead + i) % RING];
    if (s->sy < clip) { drawBand(*prev, *s, clip); clip = s->sy; }
    s->clip = clip; prev = s;
  }
  // 3) машини та об'єкти узбіччя від дальніх до ближніх
  uint8_t n = 0;
  auto proj = [&](Car& c) {
    int32_t d = wrapz(c.z - camZ); c.dist = d;
    if (d >= DRAW_DIST || d <= 409) { c.vis = false; return; }
    c.vis = true; c.sy = projY(c.y, d); c.sx = projX(c.x, d); order[n++] = &c;
  };
  proj(player); for (uint8_t i = 0; i < nTraffic; i++) proj(traffic[i]);
  for (uint8_t i = 0; i < n; i++) for (uint8_t j = i + 1; j < n; j++) if (order[j]->dist > order[i]->dist) { Car* t = order[i]; order[i] = order[j]; order[j] = t; }
  uint8_t ci = 0;
  for (int8_t i = ringCount - 1; i >= -1; i--) {
    Seg& s = (i < 0) ? nearS : ring[(ringHead + i) % RING];
    int32_t dz = s.z - camZ;
    clipBottom = s.clip;
    while (ci < n && dz + 5324 <= order[ci]->dist) drawCar(*order[ci++]);
    if (i >= 0 && s.obj) drawObject(s, dz);
  }
  clipBottom = SCR_H;
  while (ci < n) drawCar(*order[ci++]);
}

// ------------------------------------------------------------------ HUD (шрифти з n.png / l.png)
NOINLINE static void glyph(uint8_t d, int16_t x, int16_t y) { blitPart(FONT_DIGITS, x, y, (d * 6) % 42, ((d * 6) / 42) * 7, 6, 7); }
static void label(uint8_t i, int16_t x, int16_t y) { blitPart(FONT_LABELS, x, y, 0, i * 9, 23, 9); }   // 0 GO!!, 1 km/h, 2 GEAR:, 3 BONUS
static const uint32_t POW10[8] PROGMEM = {10000000UL, 1000000UL, 100000UL, 10000UL, 1000UL, 100UL, 10UL, 1UL};
NOINLINE static void number(int32_t v, int16_t x, int16_t y) {   // без ділень: віднімання степенів 10
  bool any = false; if (v < 0) v = 0;
  for (uint8_t k = 0; k < 8; k++) {
    uint32_t p = pgm_read_dword(&POW10[k]); uint8_t d = 0;
    while ((uint32_t)v >= p) { v -= p; d++; }
    if (d || any || k == 7) { glyph(d > 9 ? 9 : d, x, y); x += 7; any = true; }
  }
}
static uint8_t digits(int32_t v) { uint8_t n = 8; for (uint8_t k = 0; k < 7 && (uint32_t)v < pgm_read_dword(&POW10[k]); k++) n--; return n; }
NOINLINE static void timeRight(int16_t x, int16_t y, int32_t ms, bool plus) {    // Main.a(Graphics,int,int,int,boolean)
  uint16_t t = ms / 100;                          // десяті частки секунди; далі — без ділень
  uint8_t mn = 0, s1 = 0, gl[7], n = 0;
  while (t >= 600) { t -= 600; mn++; }
  while (t >= 100) { t -= 100; s1++; }
  uint8_t s0 = 0; while (t >= 10) { t -= 10; s0++; }
  gl[n++] = t; gl[n++] = 13; gl[n++] = s0; gl[n++] = s1 > 9 ? 9 : s1;   // справа наліво: д, '.', с, дес. с
  if (mn) { gl[n++] = 12; gl[n++] = mn > 9 ? 9 : mn; }                 // ':' і хвилини
  if (plus) gl[n++] = 11;                                              // '+'
  x -= 6; for (uint8_t i = 0; i < n; i++, x -= 7) glyph(gl[i], x, y);
}
static void drawHUD() {
  const int16_t o = SCR_W / 35, q = o, Q = SCR_W - o, m = o, F = SCR_H - o;
  int16_t bar = (F - m) - 18;
  frect(q, m - 1, o + 2, bar + 2, 0); frect(q + 1, m, o, bar, 4);
  for (uint8_t i = 1; i < laps; i++) frect(q + 1, m + (i * (bar - o)) / laps, o, 1, 0);
  if ((frameCountG % 15) < 8) {
    int32_t tot = raceLen() >> 12, pz = player.z >> 12; if (pz > tot) pz = tot;
    int16_t yy = (m + bar) - o - ((bar - o) * pz) / tot;
    frect(q, yy - 1, o + 2, o + 2, 0); frect(q + 1, yy, o, o, 3);
  }
  int32_t kmh = (player.w * 58) / 40960;
  label(1, Q - 23, F - 7); number(kmh, Q - 23 - 7 * digits(kmh), F - 7);
  label(2, q, F - 7); glyph(player.w ? (player.w * 5 + 102399L) / 102400L : 0, q + 23, F - 7);   // передача за швидкістю
  if (raceState == 1 && stateT <= 1000) { frect((SCR_W - 23) / 2 - 1, (SCR_H - 9) / 2 - 1, 25, 11, 0); label(0, (SCR_W - 23) / 2, (SCR_H - 9) / 2); }
  if (raceState == 0) { int8_t c = 3 - stateT / 1000; if (c < 1) c = 1; frect((SCR_W - 6) / 2 - 1, (SCR_H - 7) / 2 - 1, 8, 9, 0); glyph(c, (SCR_W - 6) / 2, (SCR_H - 7) / 2); }
  if (lapMsgT > 0 && raceState == 1) timeRight(Q, m, lapAdd, true);
  else if (timeLeft > 10000 || !((stateT >> 8) & 1)) timeRight(Q, m, timeLeft, false);
  if (scoreShowT > 0) number(scoreShown >> 8, q, F - 15);
  if (bonus > 0) number(bonus, Q - 7 * digits(bonus), F - 15);
  if (bonusO != 0) {
    int32_t v = bonusO > 0 ? bonusO : -bonusO; int16_t x = Q - 7 * digits(v), y = F - 15;
    if (bonusO > 0) x -= ((int32_t)(x - o) * fsin((368640L * bonusN) / 800)) >> 12;
    else y += ((int32_t)(SCR_H - y) * bonusN) / 800;
    number(v, x, y);
  }
  if (raceState == 2) { frect((SCR_W - 23) / 2 - 21, 19, 23 + 8 + 7 * digits(score) + 2, 11, 0); label(3, (SCR_W - 23) / 2 - 20, 20); number(score, (SCR_W - 23) / 2 + 8, 21); }
}

// ------------------------------------------------------------------ текст 3x5 (меню, екрани)
static void drawChar(char ch, int16_t x, int16_t y, uint8_t sc) {
  int8_t i = ch >= '0' && ch <= '9' ? ch - '0' : (ch >= 'A' && ch <= 'Z' ? ch - 'A' + 10 : (ch == '!' ? 36 : (ch == '-' ? 37 : -1)));
  if (i < 0) return;
  uint16_t v = pgm_read_word(&FONT35[i]);
  for (int8_t r = 4; r >= 0; r--) for (int8_t c = 2; c >= 0; c--, v >>= 1) if (v & 1) frect(x + c * sc, y + r * sc, sc, sc, 4);
}
// s — рядок у PROGMEM (PSTR) або в RAM (ram = true). Повертає ширину.
static int16_t drawText(const char* s, int16_t x, int16_t y, uint8_t sc, bool ram = false) {
  int16_t x0 = x; char ch;
  while ((ch = ram ? *s : pgm_read_byte(s))) { drawChar(ch, x, y, sc); x += 4 * sc; s++; }
  return x - x0 - sc;
}
static uint8_t textLen(const char* s) { uint8_t n = 0; while (pgm_read_byte(s + n)) n++; return n; }
// рядок по центру екрана на чорній плашці
static void centerText(const char* s, int16_t y, uint8_t sc) {
  int16_t w = textLen(s) * 4 * sc - sc, x = (SCR_W - w) / 2;
  frect(x - 2, y - 2, w + 4, 5 * sc + 4, 0); drawText(s, x, y, sc);
}
static char numBuf[11];
NOINLINE static char* numStr(int32_t v) { char* p = numBuf + 10; *p = 0; do { *--p = '0' + v % 10; v /= 10; } while (v); return p; }
// підпис + число по центру: "SCORE 12345"
static void centerLabelNum(const char* s, int32_t v, int16_t y) {
  char* n = numStr(v); uint8_t ln = textLen(s), nn = numBuf + 10 - n;
  int16_t w = (ln + 1 + nn) * 4 - 1, x = (SCR_W - w) / 2;
  frect(x - 2, y - 2, w + 4, 9, 0); x += drawText(s, x, y, 1) + 5; drawText(n, x, y, 1, true);
}

// ------------------------------------------------------------------ старт рівня (Main.h, Main.m)
// Ліміти часу (формула оригіналу) рахуються ще під час компіляції — у грі лише таблиця.
// len — довжина кола (/4096), lv — номер рівня, обмежений cap; результат у пів-секундах.
constexpr int32_t ltBase(int32_t len, int8_t lv, int8_t div) { return 43L * len * (125 + (-22 * lv) / div) / 100; }
constexpr uint16_t ltHalfSec(int32_t ms) { return (uint16_t)((ms * TIME_SCALE / SPEED_FEEL + 250) / 500); }
constexpr uint16_t ltStart(int32_t len, int8_t lv) { return ltHalfSec(ltBase(len, lv, 4) * 132 / 100); }
constexpr uint16_t ltLap(int32_t len, int8_t lv) { return ltHalfSec(ltBase(len, lv, 5)); }
// [перше коло рівнів / повтор після 5-го][траса][старт, +за коло]
static const uint16_t TIME_TAB[2][5][2] PROGMEM = {
  { {ltStart(704, 0), ltLap(704, 0)}, {ltStart(960, 1), ltLap(960, 1)}, {ltStart(448, 2), ltLap(448, 2)},
    {ltStart(1344, 3), ltLap(1344, 3)}, {ltStart(576, 4), ltLap(576, 4)} },
  { {ltStart(704, 4), ltLap(704, 5)}, {ltStart(960, 4), ltLap(960, 5)}, {ltStart(448, 4), ltLap(448, 5)},
    {ltStart(1344, 4), ltLap(1344, 5)}, {ltStart(576, 4), ltLap(576, 5)} } };
static void startLevel() {
  uint8_t L = level % 5;
  Curve* cs[3] = {&cCX, &cWD, &cHT};
  for (uint8_t i = 0; i < 3; i++) {
    Curve& c = *cs[i]; c.k = TRACK_DATA + pgm_read_word(&TRACK_OFS[L * 3 + i]);
    c.n = pgm_read_byte(c.k); c.k++; c.last = pgm_read_byte(c.k + c.n - 1); c.h = 0;
    for (uint8_t j = 0; j < 4; j++) c.ci[j] = -32768;
  }
  { uint8_t bi = (L == 1 || L == 4) ? 1 : 0;           // гори на рівнях 2 і 5, місто на інших
    bgData = (const uint8_t*)pgm_read_ptr(&BG_LIST[bi]); bgTop = pgm_read_byte(&BG_TOP[bi]); }
  trackLen = pgm_read_dword(&LEVELS[L].len); laps = pgm_read_byte(&LEVELS[L].laps);
  nTraffic = (2 + level) < 6 ? 2 + level : 6;
  { const uint16_t* t = TIME_TAB[level >= 5][L]; timeLeft = pgm_read_word(t) * 500L; lapAdd = pgm_read_word(t + 1) * 500L; }
  for (uint8_t i = 0; i < MAX_TRAFFIC; i++) trafficBase[i] = (25600 + (((i + 1) * 76800L) / 6) / 2) + ((rndMain() & 4095) * 2);
  // гравець
  carReset(player, 0, trackY(0), 12288); player.isAI = false; player.ctrl = false; player.holdBrake = true;
  player.J = trackX(0) + ((trackW(0) * 191) >> 9);
  // трафік
  int32_t spread = (204800L / (nTraffic + 1)) / 2;
  for (uint8_t i = 0; i < nTraffic; i++) {
    Car& c = traffic[i]; int32_t z = (512000L * (i + 1)) / (nTraffic + 1) + (rndMain() % spread) - spread / 2;
    c.isAI = true; c.sameDir = i >= nTraffic / 2; c.ahead = false;
    carReset(c, trackX(z) + (((i % 2) * 2) - 1) * 7372, trackY(z), z);
    c.laneOff = ((c.x - trackX(z)) << 13) / (trackW(z) - 5324);
    c.cruise = 102400; c.ctrl = false; c.holdBrake = true;
  }
  // сегменти
  ringHead = ringCount = 0; colToggle = false; lapGate = 0; rngObj = 2091 + level * 213;
  camZ = player.z - SEG_LEN; genZ = -SEG_LEN; prevCX = prevCX2 = trackX(0);
  while (genZ - camZ < DRAW_DIST) { genZ += SEG_LEN; addSegment(genZ); }
  pitchF = 13418496L; yaw = 0; camX = trackX(0); camY = trackY(0) + 122880L;
  raceState = 0; stateT = 0; lapIdx = 1; bonus = bonusY = bonusO = 0; lapMsgT = 0;
  scoreShown = score << 8; scoreShowT = 0;
}

// ------------------------------------------------------------------ крок гри (Main.a(int,u))
NOINLINE static void setRaceCtrl(bool hold) {
  player.ctrl = !hold; player.holdBrake = hold;
  for (uint8_t i = 0; i < nTraffic; i++) { traffic[i].ctrl = !hold; traffic[i].holdBrake = hold; }
}
static void gameStep(int32_t dt, const Input& in) {
  frameCountG++;
  stateT += dt;
  if (bonusO != 0) { bonusN += dt; if (bonusN > 800) bonusO = 0; }
  if (lapMsgT > 0) lapMsgT -= dt;
  if (raceState == 1) { timeLeft -= dt; if (timeLeft < 0) timeLeft = 0; }
  // перемикання станів (Main.p)
  uint8_t old = raceState;
  if (raceState == 0 && stateT >= 3000) raceState = 1;
  else if (raceState == 1) { if (player.z >= lapPos(laps)) raceState = 2; else if (timeLeft <= 0) raceState = 4; }
  if (raceState != old) {
    stateT = 0;
    if (raceState == 1) setRaceCtrl(false);
    if (raceState == 2) { if (bonus > 0) { bonusO = bonus; bonusN = 0; addScore(bonus); } bonus = bonusY = 0; addScore(timeLeft / 10); }
    if (raceState >= 2) { player.ctrl = false; player.holdBrake = true; }
  }
  if (raceState == 1) {
    if (player.stun > 0) { player.ctrl = false; player.holdBrake = true; } else { player.ctrl = true; player.holdBrake = false; }
    if ((rndMain() % 100) < 25) {
      uint8_t k = rndMain() % nTraffic;
      if (traffic[k].sameDir) traffic[k].laneOff = ((rndMain() % 9) * 3584) >> 2;
      else traffic[k].laneOff = ((-(rndMain() % 9)) * 3584) >> 2;
    }
  }
  // лічильник очок
  int32_t target = score << 8;
  if (target > scoreShown) { scoreShowT = 1500; scoreShown += (int32_t)((dt * 400) / 3) > 1 ? (dt * 400) / 3 : 1; if (scoreShown > target) scoreShown = target; }
  else if (scoreShowT > 0) scoreShowT -= dt;
  // рух (p.a(int,u,int,int))
  int32_t drop = raceState == 0 ? 122880L - (stateT * 122880L) / 3000 : 0;
  Input none = {false, false, false, false};
  carUpdate(player, dt, raceState == 1 ? in : none);
  if (drop == 0) for (uint8_t i = 0; i < nTraffic; i++) if (collides(player, traffic[i])) resolve(player, traffic[i]);
  cameraUpdate(dt, drop);
  updateSegments();
  for (uint8_t i = 0; i < nTraffic; i++) {
    carUpdate(traffic[i], dt, none);
    if (drop == 0) for (uint8_t j = 0; j < nTraffic; j++) if (j != i && collides(traffic[i], traffic[j])) resolve(traffic[i], traffic[j]);
  }
  if (raceState != 1) return;
  // трафік: перенесення, обгони, швидкості
  for (uint8_t k = 0; k < nTraffic; k++) {
    Car& c = traffic[k];
    if (c.z < player.z - 32768) {
      int32_t best = -2147483647L; Car* far = &c;
      for (uint8_t j = 0; j < nTraffic; j++) if (traffic[j].sameDir == c.sameDir && traffic[j].z > best) { best = traffic[j].z; far = &traffic[j]; }
      int32_t minZ = player.z + 204800L;
      c.z = far->z < minZ ? minZ : far->z; c.z += rndMain() % 307200L; c.ahead = true;
      int32_t span = (trackW(c.z) * 191) >> 8; if (span < 1) span = 1;
      c.x = trackX(c.z) + (c.sameDir ? 1 : -1) * (rndMain() % span);
      c.y = trackY(c.z) + CAR_H; c.pz = c.z; c.px = c.x; c.far = false;
    } else if (c.z > player.z + 512000L) {
      c.z = player.z - 16384; c.ahead = false;
      c.x = trackX(c.z) + rndMain() % (trackW(c.z) ? trackW(c.z) : 1);
      c.y = trackY(c.z) + CAR_H; c.pz = c.z; c.px = c.x; c.far = false;
    }
    if (c.sameDir) {
      c.cruise = trafficBase[k];
      if (c.ahead) { if (c.z + 5324 <= player.z) { addScore(50); c.ahead = false; } }
      else if (c.z - 10648 > player.z) c.ahead = true;
    } else {
      c.cruise = trafficBase[k] >> 3;
      int32_t v7 = 64 - ((player.w * 64) / 102400L);
      c.cruise += ((51200L - c.cruise) * v7) >> 6;
    }
  }
  // бонус лівої смуги
  if (player.w > 51200L) {
    if (player.x < trackX(player.z)) {
      if (bonusY < 700) bonusY += (dt * player.w) / 102400L;
      else bonus += ((dt * player.w * 100) / 102400L) / 1000;
    } else { if (bonus > 0) { bonusO = bonus; bonusN = 0; addScore(bonus); } bonusY = 0; bonus = 0; }
  } else loseBonus();
  // кола: додатковий час
  while (lapIdx < laps && player.z >= lapPos(lapIdx)) { timeLeft += lapAdd; lapMsgT = 4000; lapIdx++; }
}
