// Мінімальна заглушка Arduboy2 для перевірки на ПК.
#pragma once
#include <stdint.h>
#include <string.h>
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define pgm_read_word(p) (*(const uint16_t*)(p))
#define pgm_read_ptr(p) (*(p))
#define pgm_read_dword(p) (*(const uint32_t*)(p))
#define A0 0
#define UP_BUTTON 1
#define DOWN_BUTTON 2
#define LEFT_BUTTON 4
#define RIGHT_BUTTON 8
#define A_BUTTON 16
#define B_BUTTON 32
inline int analogRead(int){ return 77; }
static uint32_t fakeMs;                       // імітація millis(): +33 мс на кадр
inline uint32_t millis(){ return fakeMs; }
#define ARDUBOY_NO_USB
struct Arduboy2Base {
  void exitToBootloader(){}
  void boot(){ memset(buf,0,sizeof buf);} void flashlight(){}
  uint8_t buf[1024]; uint8_t cur=0, prev=0, now=0;
  void begin(){ memset(buf,0,sizeof buf);} void setFrameRate(int){} bool nextFrame(){ fakeMs += 33; return true; }
  void pollButtons(){ prev=now; now=cur; } bool pressed(uint8_t b){ return (now&b)==b; } bool justPressed(uint8_t b){ return (now&b) && !(prev&b); }
  uint8_t* getBuffer(){ return buf; } void display(){} void clear(){ memset(buf,0,1024);} };
