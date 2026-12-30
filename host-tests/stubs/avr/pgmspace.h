#pragma once
#define PROGMEM
#define pgm_read_word(p) (*(p))
#define pgm_read_byte(p) (*(p))
#include <cstring>
#include <cstdio>
#define PSTR(x) (x)
using PGM_P = const char*;
#define strcpy_P strcpy
#define strcat_P strcat
#define strlen_P strlen
#define strcmp_P strcmp
#define strncmp_P strncmp
inline char* utoa(unsigned value, char* out, int base) { if (base == 10) { std::sprintf(out, "%u", value); } return out; }
