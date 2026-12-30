// Exercise Configuration.cpp with a simulated EEPROM. No AVR timing claims.
#include "Configuration.h"
#include <avr/eeprom.h>
#include <cassert>
#include <cstdio>
#include <cstring>

static uint8_t eeprom[198];
static unsigned writes;
uint8_t EECR;
void eeprom_read_block(void* dst, const void* src, size_t n)
{
    uintptr_t address = reinterpret_cast<uintptr_t>(src);
    assert(address + n <= sizeof eeprom);
    memcpy(dst, eeprom + address, n);
}
uint8_t eeprom_read_byte(const uint8_t* src)
{
    uintptr_t address = reinterpret_cast<uintptr_t>(src);
    assert(address < sizeof eeprom);
    return eeprom[address];
}
void eeprom_update_byte(uint8_t* dst, uint8_t value)
{
    uintptr_t address = reinterpret_cast<uintptr_t>(dst);
    assert(address < sizeof eeprom);
    eeprom[address] = value;
    ++writes;
}
void PaddleRestoreSwitch(uint8_t) {}

static void FinishWrites()
{
    for (int i = 0; i < 1000 && !ConfigurationSaved(); ++i)
    {
        ConfigurationService();
    }
    assert(ConfigurationSaved());
}

int main()
{
    memset(eeprom, 0xFF, sizeof eeprom);
    ConfigurationInitialize();
    FinishWrites();
    assert(SelectedProfile() == 2 && StartupProfile() == 2);
    assert(ConfigurationGet().keyer[9] == 2);
    // A saved zero lead remains valid across initialization.
    Configuration old = ConfigurationGet();
    old.keyer[9] = 0;
    ConfigurationSet(old);
    ConfigurationSave();
    FinishWrites();
    ConfigurationInitialize();
    assert(ConfigurationGet().keyer[9] == 0);
    unsigned before = writes;
    assert(SelectProfile(4));
    FinishWrites();
    assert(writes == before && SelectedProfile() == 4 && StartupProfile() == 2);
    assert(ActiveProfile().transition[0].speed[0] == 21);
    assert(ActiveProfile().transition[0].speed[1] == 42);
    assert(ActiveProfile().transition[3].speed[0] == 40);
    assert(ActiveProfile().transition[3].speed[1] == 44);
    assert(EditProfile(10, 23));
    FinishWrites();
    assert(writes == before);
    assert(SelectProfile(4));
    assert(ActiveProfile().transition[0].speed[0] == 21);
    assert(writes == before);
    ConfigurationInitialize();
    assert(SelectedProfile() == 2 && StartupProfile() == 2);

    assert(SelectProfile(4));
    Configuration c = ConfigurationGet();
    c.keyer[4] = 55;
    ConfigurationSet(c);
    SaveProfileSelection();
    FinishWrites();
    ConfigurationInitialize();
    assert(SelectedProfile() == 4 && StartupProfile() == 4);
    assert(ConfigurationGet().keyer[4] == 50); // Profile-only save must not save general RAM.
    before = writes;
    SaveProfileSelection();
    FinishWrites();
    assert(writes == before);

    assert(EditProfile(10, 23));
    assert(SaveProfile(1));
    FinishWrites();
    assert(SelectedProfile() == 4 && StartupProfile() == 4);
    ConfigurationInitialize();
    assert(ActiveProfile().transition[0].speed[0] == 21);
    assert(SelectProfile(1));
    assert(ActiveProfile().transition[0].speed[0] == 23);
    assert(StartupProfile() == 4);
    c = ConfigurationGet();
    c.keyer[4] = 55;
    ConfigurationSet(c);
    ConfigurationSave();
    FinishWrites();
    ConfigurationInitialize();
    assert(SelectedProfile() == 1 && StartupProfile() == 1);
    assert(ActiveProfile().transition[0].speed[0] == 23);
    assert(ConfigurationGet().keyer[4] == 55);

    ResetProfiles();
    ConfigurationSave();
    FinishWrites();
    ConfigurationInitialize();
    assert(SelectedProfile() == 2 && StartupProfile() == 2);
    printf("profile persistence PASS (actual record logic, simulated EEPROM)\n");
}
