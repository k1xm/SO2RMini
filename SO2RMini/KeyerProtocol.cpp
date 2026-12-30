// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.
#include "KeyerProtocol.h"
#include "Keyer.h"
#include "BuildConfig.h"
#include "PaddleMemory.h"
#include "Configuration.h"
#include <avr/pgmspace.h>
// Foreground parser survives arbitrary KT packet boundaries.
static uint8_t command, count, needed, parameters[15];
static bool hostOpen;
static uint16_t discardBytes;
static uint8_t speed = 20, minimum = 5, range = 94;
static uint8_t mode = 4, pinConfig = 1;
static uint8_t leadSetting;
static uint8_t tailSetting;
#if ENABLE_SPEED_POT
static uint16_t filtered;
static bool sampled;
static uint8_t potOffset, announced;
static uint8_t PotSpan()
{
    uint8_t span = range > 99 - minimum ? 99 - minimum : range;
    // WinKey speed reports contain only six offset bits. Keep the entire
    // configured range for standalone use and fixed host speeds.
    return hostOpen && span > 63 ? 63 : span;
}
static uint8_t NormalSpeed()
{
    return (!hostOpen || !speed) ? minimum + potOffset : speed;
}
static void RemapPot()
{
    potOffset = (static_cast<uint32_t>(filtered) * PotSpan() + 8184) / 16368;
}
void KeyerPotSample(uint16_t adc)
{
    uint8_t old = potOffset;
    bool first = !sampled;
    if (!sampled)
    {
        filtered = adc * 16U;
        sampled = true;
        RemapPot();
    }
    else
    {
        filtered = (3UL * filtered + adc * 16UL + 2) / 4;
        // Quarter-WPM hysteresis around rounded WPM boundaries.
        int32_t scaled = static_cast<int32_t>(filtered) * PotSpan();
        int32_t center = static_cast<int32_t>(potOffset) * 16368;
        if (scaled > center + 12276 || scaled < center - 12276)
        {
            RemapPot();
        }
    }
    if ((first || old != potOffset) && (!hostOpen || !speed))
    {
        KeyerSetSpeed(NormalSpeed());
    }
}
bool KeyerPotReport(uint8_t& value)
{
    if (!hostOpen || !sampled || announced == potOffset)
    {
        return false;
    }
    announced = potOffset;
    value = 0x80 | potOffset;
    return true;
}
#else
static uint8_t NormalSpeed() { return speed ? speed : minimum; }
#endif
// Normal operating speed, not a temporary buffered macro speed.
uint8_t KeyerNormalSpeed(char& source)
{
#if ENABLE_SPEED_POT
    if (!hostOpen || !speed)
    {
        source = 'P';
        return NormalSpeed();
    }
#endif
    source = hostOpen ? 'L' : 'M';
    return NormalSpeed();
}

static void ApplySpeed()
{
    KeyerSetSpeed(NormalSpeed());
}
void KeyerProtocolResetParser()
{
    count = needed = 0;
    discardBytes = 0;
}
static void ClampSpeed()
{
    // Zero selects the pot (or the minimum on hardware without one).
    if (speed && speed < minimum)
    {
        speed = minimum;
    }
    uint16_t maximum = static_cast<uint16_t>(minimum) + range;
    if (speed > maximum)
    {
        speed = maximum;
    }
}

static void UpdateSpeedRange()
{
    uint16_t maximum = static_cast<uint16_t>(minimum) + range;
    KeyerSetSpeedRange(minimum, maximum > 99 ? 99 : maximum);
#if ENABLE_SPEED_POT
    RemapPot();
#endif
}
// Restore operator settings, retaining the negotiated range if a host is open.
void KeyerOperatorApply()
{
    Configuration c=ConfigurationGet();
    const uint8_t* k=c.keyer;
    speed=k[0];
    // A connected host must continue to interpret pot reports relative to
    // its negotiated minimum, even if the operator restores saved settings.
    if (!hostOpen)
    {
        minimum=k[12];
        range=k[13];
    }
    else
    {
        ClampSpeed();
    }
    mode=(mode & 0x45) | (k[1]<<4) | (k[2]<<3);
    pinConfig=k[8] | (k[11]<<4) | (k[3]<<6);
    UpdateSpeedRange();
    ApplySpeed();
    KeyerSetWeight(k[4]);
    KeyerSetRatio(k[5]);
    KeyerSetCompensation(k[6]);
    KeyerSetExtension(k[7]);
    KeyerSetMode(mode);
    KeyerSetAutoPtt(k[8]);
    KeyerSetPinConfig(pinConfig);
    leadSetting=k[9];
    tailSetting=k[10];
    KeyerSetTiming(leadSetting,tailSetting);
    PaddleRestoreSwitch(ActiveProfile().switchpoint);
}

// Apply only the edited operator field. Keep unrelated live host settings,
// including buffered speed and the other half of paired protocol fields.
void KeyerOperatorEdit(uint8_t field, uint8_t value)
{
    switch (field)
    {
        case 0:
            speed=value;
            if (hostOpen) { ClampSpeed(); }
            ApplySpeed();
            break;
        case 1: mode=(mode & ~0x30) | (value<<4); KeyerSetMode(mode); break;
        case 2: mode=(mode & ~0x08) | (value<<3); KeyerSetMode(mode); break;
        case 3: pinConfig=(pinConfig & ~0xc0) | (value<<6); KeyerSetPinConfig(pinConfig); break;
        case 4: KeyerSetWeight(value); break;
        case 5: KeyerSetRatio(value); break;
        case 6: KeyerSetCompensation(value); break;
        case 7: KeyerSetExtension(value); break;
        case 8: pinConfig=(pinConfig & ~1) | value; KeyerSetAutoPtt(value); KeyerSetPinConfig(pinConfig); break;
        case 9: leadSetting=value; KeyerSetTiming(leadSetting,tailSetting); break;
        case 10: tailSetting=value; KeyerSetTiming(leadSetting,tailSetting); break;
        case 11: pinConfig=(pinConfig & ~0x30) | (value<<4); KeyerSetPinConfig(pinConfig); break;
        case 12:
        case 13:
        {
            // OTRSP has already stored the new standalone value in RAM.
            // Do not silently change the offset base expected by WinKey.
            if (hostOpen) { break; }
            if (field==12) { minimum=value; }
            else { range=value; }
            ClampSpeed();
            UpdateSpeedRange();
            ApplySpeed();
            break;
        }
    }
}

static void Reset()
{
    KeyerAbort();
    hostOpen=false;
    KeyerSetManualEchoHost(false);
    mode=4;
    KeyerOperatorApply();
}

static void Execute()
{
    uint8_t value = parameters[0];
    switch (command)
    {
        case 0:
            switch (value)
            {
                case 1: Reset(); break;
                case 2:
                    hostOpen = true;
#if ENABLE_SPEED_POT
                    RemapPot();
                    announced = potOffset;
                    ApplySpeed();
#endif
                    // Queue the revision before any status for already-active
                    // standalone paddle CW when a host opens mid-element.
                    KeyerEvent(10);
                    KeyerSetManualEchoHost(true);
                    break;
                case 3: Reset(); hostOpen = false;
                    KeyerSetManualEchoHost(false);
                    PaddleRestoreSwitch(ActiveProfile().switchpoint);
#if ENABLE_SPEED_POT
                    ApplySpeed();
#endif
                    break;
                case 4: KeyerEvent(parameters[1]); break;
                case 5: case 9: KeyerEvent(0); break;
                case 6: KeyerEvent(speed); break;
                case 13: discardBytes = 256; break;
                case 10: case 11: break; // Accept mode selection; fixed WK1 protocol.
                default: break;
            }
            break;
        case 2:
            if (!value || (value >= minimum && value <= static_cast<uint16_t>(minimum) + range && value <= 99))
            {
                speed = value;
                ApplySpeed();
            }
            break;
        case 3: if (ConfigurationGet().wkcfg) { KeyerSetWeight(value); } break;
        case 4: if (ConfigurationGet().wkcfg) { leadSetting=value; tailSetting=parameters[1]; KeyerSetTiming(leadSetting,tailSetting); } break;
        case 5:
            // The speed range is part of the WinKey host protocol, not
            // a timing preference protected by VWKCFG.
            if (value >= 5 && value <= 99)
            {
                minimum = value;
                range = parameters[1];
                ClampSpeed();
                UpdateSpeedRange();
                ApplySpeed();
            }
            break;
        case 6: KeyerSetPause(value != 0); break;
        case 7:
            // Standalone pot offsets can exceed the six-bit host report range.
            if (!hostOpen)
            {
                break;
            }
#if ENABLE_SPEED_POT
            KeyerEvent(0x80 | potOffset);
#else
            KeyerEvent(0x80);
#endif
            break;
        case 8:
            if (hostOpen)
            {
                KeyerBackspace();
            }
            break;
        case 9: if (ConfigurationGet().wkcfg) { pinConfig = value; KeyerSetAutoPtt(value & 1); KeyerSetPinConfig(value); } break;
        case 10: KeyerClearBuffer(); break;
        case 11: KeyerSetTune(value != 0); break;
        case 14: mode = ConfigurationGet().wkcfg ? value : (mode & 0x38) | (value & 0x45); KeyerSetMode(mode); break;
        case 15:
            // WK1/WK2 Load Defaults: 15 bytes, in protocol order.
            // Apply only supported settings; consume all other fields.
            mode = ConfigurationGet().wkcfg ? parameters[0] : (mode & 0x38) | (parameters[0] & 0x45);
            KeyerSetMode(mode);
            if (parameters[6] >= 5 && parameters[6] <= 99)
            {
                minimum = parameters[6];
                range = parameters[7];
            }
            if (!parameters[1] || (parameters[1] >= 5 && parameters[1] <= 99))
            {
                speed = parameters[1];
            }
            ClampSpeed();
            UpdateSpeedRange();
            ApplySpeed();
            if (!ConfigurationGet().wkcfg) { break; }
            KeyerSetWeight(parameters[3]);
            leadSetting=parameters[4];
            tailSetting=parameters[5];
            KeyerSetTiming(leadSetting,tailSetting);
            KeyerSetExtension(parameters[8]);
            KeyerSetCompensation(parameters[9]);
            if (ConfigurationGet().wkcfg) { PaddleSetSwitch(parameters[11]); }
            KeyerSetRatio(parameters[12]);
            pinConfig = parameters[13];
            KeyerSetAutoPtt(pinConfig & 1);
            KeyerSetPinConfig(pinConfig);
            break;
        case 16: if (ConfigurationGet().wkcfg) { KeyerSetExtension(value); } break;
        case 17: if (ConfigurationGet().wkcfg) { KeyerSetCompensation(value); } break;
        case 18: if (ConfigurationGet().wkcfg) { PaddleSetSwitch(value); } break;
        case 22:
            if (hostOpen)
            {
                KeyerPointer(value, parameters[1]);
            }
            break;
        case 23: if (ConfigurationGet().wkcfg) { KeyerSetRatio(value); } break;
        case 21: KeyerEvent(KeyerStatus()); break;
        case 24: case 25: case 26: case 28: case 29:
            if (hostOpen)
            {
                KeyerAppendCommand(command, value, true);
            }
            break;
        case 27: case 30: case 31:
            if (hostOpen)
            {
                KeyerAppendCommand(command, 0, false);
            }
            break;
        default: break;
    }
}
void KeyerProtocolByte(uint8_t value)
{
    if (discardBytes)
    {
        --discardBytes;
        return;
    }
    if (needed)
    {
        parameters[count++] = value;
        if (command == 0 && count == 1 && (value == 0 || value == 4 || value == 14 || value == 15))
        {
            needed = 2;
        }
        if (command == 22 && count == 1 && value >= 1 && value <= 3)
        {
            needed = 2;
        }
        if (count == needed)
        {
            needed = count = 0;
            Execute();
        }
        return;
    }
    if (value >= 32)
    {
        if (hostOpen)
        {
            KeyerAppend(value);
        }
        return;
    }
    command = value;
    count = 0;
    // Consume parameters even for features deferred in this release.
    static const uint8_t lengths[32] PROGMEM = {1,1,1,1,2,3,1,0,0,1,0,1,1,1,1,15,1,1,1,0,1,0,1,1,1,1,1,0,1,1,0,0};
    needed = pgm_read_byte(lengths + value);
    if (!needed)
    {
        Execute();
    }
}
