#include "Hardware.h"
#include <cassert>
#include <cstdio>
uint8_t PORTB, PORTD, DDRB, DDRD, PINB, PIND;
int main()
{
    PORTB = PORTD = 255;
    HardwareInitialize();
    assert((DDRD & 0xfc) == 0x3c);
    assert((DDRB & 0x2f) == 0x2e);
    assert((PORTD & 0xfc) == 0xc0);
    assert((PORTB & 0x2f) == 1);
    PINB = PIND = 255;
    assert(!HardwareFootDown() && !HardwarePaddleDown());
    PINB &= ~1; assert(HardwareFootDown());
    // Ground physical D6 (dit) and D7 (dah), independent of firmware masks.
    PIND = 0xbf; assert(HardwarePaddles() == 1);
    PIND = 0x7f; assert(HardwarePaddles() == 2);
    PIND = 0x3f; assert(HardwarePaddles() == 3);
    for (uint8_t radio = 0; radio <= 2; ++radio)
    {
        HardwareCw(radio); HardwarePtt(radio);
        assert((PORTD & 0x3c) == (radio == 1 ? 0x28 : radio == 2 ? 0x14 : 0));
        assert((PORTD & 0xc0) == 0xc0);
    }
    HardwareTx(2); assert(PORTB & 8);
    HardwareRx(1); assert((PORTB & 6) == (LED_TYPE == LED_RELAY ? 4 : 0));
    HardwareRx(2); assert((PORTB & 6) == 2);
    HardwareRx(3); assert((PORTB & 6) == 6);
    HardwareRxRelaysOff(); assert((PORTB & 15) == 9);
    HardwareTx(1); assert((PORTB & 15) == 1);
    assert(SPEED_POT_ADC_CHANNEL == (HARDWARE_TYPE == HW_MINIPLUS ? 0 : 7));
    assert(ENABLE_SPEED_POT == (HARDWARE_TYPE == HW_MINIPLUS));
    assert(!ENABLE_DEBUG && !ISR_DIAGNOSTIC);
    puts("Production GPIO simulation PASS");
}
