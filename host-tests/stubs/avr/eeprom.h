#pragma once
#include <stdint.h>
#include <stddef.h>
void eeprom_read_block(void* dst, const void* src, size_t n);
uint8_t eeprom_read_byte(const uint8_t* src);
void eeprom_update_byte(uint8_t* dst, uint8_t value);
