// Atomic Racer — гра для Arduboy за мотивами Atomic UGround
// (оригінал: Plutonium Software / ANDREW-LVIV, 2004, J2ME).
#include <Arduboy2.h>
#include <avr/eeprom.h>
Arduboy2Base arduboy;               // Base: без тексту/шрифту/логотипу — економія флешу
// Без USB-стека (~2,5 КБ флешу). Щоб залити нову прошивку: увімкнути Arduboy з затиснутою
// кнопкою ВНИЗ (або натиснути ВНИЗ у меню гри) — запуститься завантажувач, і тоді натиснути Upload.
ARDUBOY_NO_USB
#include "game.h"

// ------------------------------------------------------------------ рекорд в EEPROM
#define SAVE_ADDR 736               // довільна адреса поза системною областю Arduboy (0..15)
#define SAVE_MAGIC 0xA7u
static uint32_t best;
static void loadBest() {
  best = eeprom_read_byte((uint8_t*)SAVE_ADDR) == SAVE_MAGIC ? eeprom_read_dword((uint32_t*)(SAVE_ADDR + 1)) : 0;
}
static void saveBest() {
  eeprom_update_byte((uint8_t*)SAVE_ADDR, SAVE_MAGIC);
  eeprom_update_dword((uint32_t*)(SAVE_ADDR + 1), best);
}

// ------------------------------------------------------------------ режими гри
enum { MODE_MENU, MODE_RACE, MODE_OVER };
static uint8_t mode = MODE_MENU, lives;
static int32_t levelScore;          // очки на старті рівня (повертаються, якщо час вийшов)
static bool newBest;
static uint16_t modeT;              // кадрів у поточному режимі
static uint32_t lastMs;             // час попереднього кадру (millis)

static void setMode(uint8_t m) { mode = m; modeT = 0; }
static void newGame() { level = 0; score = levelScore = 0; lives = 3; startLevel(); setMode(MODE_RACE); }

void setup() {
  arduboy.boot();                    // мінімальний старт без заставки
  arduboy.flashlight();              // утримання UP при ввімкненні — безпечний режим для перепрошивки
  arduboy.setFrameRate(30);          // оригінал: 33 мс на кадр
  sbuf = arduboy.getBuffer();
  rngMain = 1 + (analogRead(A0) & 1023);
  loadBest();
  level = 0; startLevel();           // сцена 1-го рівня як фон меню
}

void loop() {
  if (!arduboy.nextFrame()) return;
  arduboy.pollButtons();
  bool pressA = arduboy.justPressed(A_BUTTON);
  modeT++;

  // реальний час кадру (як в оригіналі): швидкість гри не залежить від того, скільки триває малювання
  uint32_t now = millis(); int32_t dt = now - lastMs; lastMs = now;
  if (dt > 100) dt = 100; if (dt < 1) dt = 1;
  if (mode == MODE_RACE) {
    Input in;
    in.left = arduboy.pressed(LEFT_BUTTON);
    in.right = arduboy.pressed(RIGHT_BUTTON);
    in.gas = arduboy.pressed(A_BUTTON);        // газ
    in.fire = arduboy.pressed(B_BUTTON);       // гальмо
    gameStep(dt, in);
  }
  render();
  if (mode == MODE_RACE) drawHUD();

  if (mode == MODE_MENU) {
    centerText(PSTR("ATOMIC"), 4, 3);
    centerText(PSTR("RACER"), 22, 2);
    if (best) centerLabelNum(PSTR("BEST"), best, 38);
    if (modeT & 16) centerText(PSTR("PRESS A"), 52, 1);
    if (pressA) newGame();
    if (arduboy.justPressed(DOWN_BUTTON)) arduboy.exitToBootloader();   // режим прошивки з меню
  } else if (mode == MODE_RACE) {
    if (raceState == 0) {                      // перед стартом: номер рівня
      centerLabelNum(PSTR("LEVEL"), level + 1, 14);
    } else if (raceState == 2 && stateT > 1500) {
      centerText(PSTR("FINISH!"), 6, 2);
      if (modeT & 16) centerText(PSTR("PRESS A"), 52, 1);
      if (pressA) { level++; levelScore = score; startLevel(); setMode(MODE_RACE); }
    } else if (raceState == 4) {
      centerText(PSTR("TIME UP"), 10, 2);
      if (stateT > 1500) {
        centerLabelNum(PSTR("LIVES"), lives - 1, 26);
        if (modeT & 16) centerText(PSTR("PRESS A"), 52, 1);
        if (pressA) {
          if (--lives) { score = levelScore; startLevel(); setMode(MODE_RACE); }
          else {
            newBest = (uint32_t)score > best;
            if (newBest) { best = score; saveBest(); }
            setMode(MODE_OVER);
          }
        }
      }
    }
  } else {                                     // MODE_OVER
    centerText(PSTR("GAME OVER"), 8, 2);
    centerLabelNum(PSTR("SCORE"), score, 26);
    if (newBest && (modeT & 8)) centerText(PSTR("NEW BEST!"), 38, 1);
    if (modeT > 30 && (modeT & 16)) centerText(PSTR("PRESS A"), 52, 1);
    if (modeT > 30 && pressA) { level = 0; startLevel(); setMode(MODE_MENU); }
  }
  arduboy.display();
}
