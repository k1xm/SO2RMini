// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.

#ifndef CONFIGURATION_H
#define CONFIGURATION_H
#include <stdint.h>
#include "PaddleMemory.h"
#include "PaddleProfile.h"
struct Configuration
{
    uint8_t map1, map2, vlatch, earlyEcho, initTx, initRx;
    uint8_t wkcfg;
    uint8_t breakMode;
    uint8_t keyer[14];
};
void ConfigurationInitialize();
Configuration ConfigurationDefaults();
Configuration ConfigurationGet();
void ConfigurationSet(Configuration value);
void ConfigurationSave();
Configuration ConfigurationStored();
void ConfigurationService();
const PaddleProfile& ActiveProfile();
uint8_t SelectedProfile();
uint8_t StartupProfile();
void SaveProfileSelection();
uint16_t ProfileRevision();
bool SelectProfile(uint8_t id);
bool EditProfile(uint8_t id, int32_t value);
bool StoredProfile(uint8_t id, PaddleProfile& p);
bool SaveProfile(uint8_t id);
void ResetProfiles();
bool ConfigurationSaved();
#endif
