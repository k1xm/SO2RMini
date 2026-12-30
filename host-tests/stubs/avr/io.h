#pragma once
#include <stdint.h>
#define _BV(x) (1U << (x))
enum {PB0, PB1, PB2, PB3, PB4, PB5, PB6, PB7};
enum {PD0, PD1, PD2, PD3, PD4, PD5, PD6, PD7};
extern uint8_t PORTB, PORTD, DDRB, DDRD, PINB, PIND;

// EEPROM service is exercised with a host-only byte-write substitute.
#ifdef SO2R_HOST_EEPROM_TEST
enum {EEPE = 1};
extern uint8_t EECR;
#endif
