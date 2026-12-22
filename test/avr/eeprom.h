// Заглушка EEPROM для збірки на ПК.
#pragma once
#include <stdint.h>
static uint8_t fakeEeprom[1024];
inline uint8_t eeprom_read_byte(const uint8_t* a){ return fakeEeprom[(uintptr_t)a]; }
inline uint32_t eeprom_read_dword(const uint32_t* a){ uint32_t v; memcpy(&v,&fakeEeprom[(uintptr_t)a],4); return v; }
inline void eeprom_update_byte(uint8_t* a, uint8_t v){ fakeEeprom[(uintptr_t)a]=v; }
inline void eeprom_update_dword(uint32_t* a, uint32_t v){ memcpy(&fakeEeprom[(uintptr_t)a],&v,4); }
