// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
#include "Configuration.h"
#include <avr/io.h>
#include <avr/eeprom.h>
#include <util/atomic.h>
#include <string.h>

static Configuration configuration;
static Configuration saved;
static PaddleProfile active;
static uint8_t selected = 2;
static uint16_t revision;
// Desired records are authoritative while asynchronous writes are pending.
static uint8_t records[198];
static uint8_t dirty;
static uint8_t cursor;
static const uint8_t starts[] = {0, 26, 112};
static const uint8_t sizes[] = {26, 86, 86};
static uint16_t Crc(const uint8_t* data, uint8_t length)
{
    uint16_t crc = 0xFFFF;
    for (uint8_t i = 0; i < length; ++i)
    {
        crc ^= static_cast<uint16_t>(data[i]) << 8;
        for (uint8_t bit = 0; bit < 8; ++bit)
        {
            crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
        }
    }
    return crc;
}


Configuration ConfigurationDefaults()
{
    return {1,2,0,0,1,0,0,0,{20,0,0,0,50,50,0,0,1,2,0,0,5,94}};
}

static void Seal(uint8_t slot)
{
    uint8_t* p = records + starts[slot];
    uint8_t n = sizes[slot];
    p[0] = 9;
    uint16_t crc = Crc(p,n-2);
    p[n-2] = crc;
    p[n-1] = crc >> 8;
    dirty |= 1 << slot;
    cursor = 0;
}

static bool Valid(uint8_t slot)
{
    const uint8_t* p = records + starts[slot];
    uint8_t n = sizes[slot];
    uint16_t crc = Crc(p,n-2);
    return p[0]==9 && p[n-2]==uint8_t(crc) && p[n-1]==uint8_t(crc>>8);
}

void ConfigurationSet(Configuration value) { configuration = value; }
Configuration ConfigurationGet() { return configuration; }
Configuration ConfigurationStored() { return saved; }

static void StoreGeneral()
{
    records[1]=saved.map1;
    records[2]=saved.map2;
    records[3]=saved.vlatch;
    records[4]=saved.earlyEcho;
    records[5]=saved.initTx;
    records[6]=saved.initRx;
    records[7]=saved.wkcfg;
    records[8]=saved.breakMode;
    memcpy(records+10,saved.keyer,14);
    Seal(0);
}

void ConfigurationSave()
{
    saved=configuration;
    records[9]=selected;
    StoreGeneral();
}

const PaddleProfile& ActiveProfile() { return active; }
uint8_t SelectedProfile() { return selected; }
uint8_t StartupProfile() { return records[9]; }

void SaveProfileSelection()
{
    if (records[9] != selected)
    {
        records[9] = selected;
        StoreGeneral(); // Use saved general settings, not the live RAM settings.
    }
}
uint16_t ProfileRevision() { return revision; }

bool StoredProfile(uint8_t id, PaddleProfile& p)
{
    if (id<2) { return ProfileDecode(records+starts[id+1]+1,p); }
    return ProfileFactory(id,p);
}

bool SelectProfile(uint8_t id)
{
    PaddleProfile p;
    if (!StoredProfile(id,p)) { return false; }
    active=p;
    PaddleRestoreSwitch(active.switchpoint);
    ++revision;
    selected=id; // Loading a profile only changes RAM.
    return true;
}

bool EditProfile(uint8_t id, int32_t value)
{
    if (!ProfileSet(active,id,value)) { return false; }
    if (!id) { PaddleRestoreSwitch(active.switchpoint); }
    ++revision;
    return true;
}

bool SaveProfile(uint8_t id)
{
    if (id>=2) { return false; }
    ProfileEncode(active,records+starts[id+1]+1);
    Seal(id+1);
    return true;
}

void ResetProfiles()
{
    ProfileFactory(2,active);
    SaveProfile(0);
    SaveProfile(1);
    SelectProfile(2);
}

void ConfigurationInitialize()
{
    selected = 2;
    dirty = cursor = 0;
    eeprom_read_block(records,reinterpret_cast<const void*>(0),sizeof records);
    configuration=ConfigurationDefaults();
    if (Valid(0) && records[1]>=1 && records[1]<=2 && records[2]>=1 && records[2]<=2 && records[3]<=1 && records[4]<=1 && records[5]>=1 && records[5]<=2 && records[6]<=3 && records[7]<=1 && records[8]<=1 && records[9]<=6)
    {
        configuration={records[1],records[2],records[3],records[4],records[5],records[6],records[7],records[8],{}};
        memcpy(configuration.keyer,records+10,14);
        selected=records[9];
    }
    else { ConfigurationSave(); }
    saved=configuration;
    for (uint8_t id=0; id<2; ++id)
    {
        if (!Valid(id+1) || !StoredProfile(id,active))
        {
            ProfileFactory(2,active);
            SaveProfile(id);
        }
    }
    SelectProfile(selected);
}

// Compare one record against EEPROM, launching at most one byte write per pass.
// Never read EEPROM while a write is active; interrupts remain enabled except
// for the hardware's four-cycle write-enable sequence.
void ConfigurationService()
{
    if (EECR & _BV(EEPE)) { return; }
    for (uint8_t slot=0; slot<3; ++slot)
    {
        if (!(dirty & (1<<slot))) { continue; }
        while (cursor<sizes[slot])
        {
            uint8_t address=starts[slot]+cursor++;
            uint8_t value=records[address];
            if (eeprom_read_byte(reinterpret_cast<const uint8_t*>(uint16_t(address)))==value) { continue; }
#ifdef SO2R_HOST_EEPROM_TEST
            eeprom_update_byte(reinterpret_cast<uint8_t*>(uint16_t(address)), value);
#else
            EEAR=address;
            EEDR=value;
            ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
            {
                EECR=0;
                asm volatile("sbi %0, %1\n\tsbi %0, %2" : : "I" (_SFR_IO_ADDR(EECR)), "I" (EEMPE), "I" (EEPE) : "memory");
            }
#endif
            return;
        }
        dirty &= ~(1<<slot);
        cursor=0;
    }
}

bool ConfigurationSaved() { return !dirty && !(EECR & _BV(EEPE)); }
