# Coding standards

PascalCase functions, types and filenames; camelCase variables and parameters;
UPPER_CASE constants. Arduino setup/loop are exceptions. Four spaces, Allman
braces, braces on every control body, single-line signatures where practical.
Use explicit-width integers, bool, typed constexpr constants, static private
symbols and include guards. Explain rationale and interrupt ownership in comments.
No recursion, floating point, heap allocation, String, STL, exceptions, RTTI,
virtual functions, blocking delays or Arduino GPIO/timekeeping functions.
Use direct registers, volatile shared state and ATOMIC_RESTORESTATE for compound
updates. Keep interrupt masking short; never wait for hardware with interrupts
masked. Track flash, SRAM and ISR execution time at each release.

Keep fixed protocol strings and constant lookup tables in AVR program memory
using PSTR or PROGMEM and the corresponding _P functions or pgm_read_byte.
Keep mutable buffers in SRAM.
