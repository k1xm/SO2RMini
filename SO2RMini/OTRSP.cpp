// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.

// OTRSP.cpp
// CR-terminated OTRSP parsing, command dispatch and asynchronous state reporting.
// All state in this module belongs to the main loop.

#include "OTRSP.h"
#include "BuildConfig.h"
#include "SpeedPot.h"
#include "Keyer.h"
#include "ManualKeyer.h"
#include "KeyerProtocol.h"
#include "Serial.h"
#include "RadioControl.h"
#include "Watchdog.h"
#include <string.h>
#include <stdlib.h>
#include <avr/pgmspace.h>

// Command storage includes the terminating NUL; response holds one pending line.
static char command[16], response[40];
static uint8_t length;

// Event enables default off. Last-reported values are snapshots, not an event queue.
static bool resetPending, keyerEvents;
static bool discard, pending, footEvents, lastFoot, txEvents, rxEvents;
static uint8_t lastTx = 1, lastRx;
static bool speedEvents;
static uint8_t lastSpeed;
static char lastSpeedSource;

// Index is the logical RX mode, including stereo variants with identical routing.
static const char rxNames[][5] PROGMEM = {"RX1", "RX2", "RX1S", "RX2S", "RX1R", "RX2R"};

// Stage a response until the UART has room for the complete line.
static void Reply(const char* value)
{
    strcpy(response, value);
    pending = true;
}

// Fixed replies reside in flash; unknown queries still use Reply() with SRAM.
static void Reply_P(PGM_P value)
{
    strcpy_P(response, value);
    pending = true;
}

// Unsolicited events use the OTRSP dollar prefix.
static void Event_P(PGM_P value)
{
    response[0] = '$';
    strcpy_P(response + 1, value);
    pending = true;
}

// A fixed two-digit value makes the report compact and unambiguous.
static void ReportSpeed(bool event, uint8_t wpm, char source)
{
    char* out = response;
    if (event)
    {
        *out++ = '$';
    }
    strcpy_P(out, PSTR("VWPM"));
    out[4] = '0' + wpm / 10;
    out[5] = '0' + wpm % 10;
    out[6] = source;
    out[7] = 0;
    pending = true;
}

static int8_t Hex(char c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F')
    {
        return c - 'A' + 10;
    }
    return -1;
}

static char ToHex(uint8_t value)
{
    return value < 10 ? '0' + value : 'A' + value - 10;
}

// Profile queries return the command name followed by its decimal value.
static bool PaddleCommand()
{
    bool query = command[0]=='?';
    const char* input = command + query;
    if (!strcmp_P(input,PSTR("VPROFILE")) && query)
    {
        strcpy_P(response,PSTR("VPROFILE"));
        utoa(SelectedProfile(),response+8,10);
        pending=true;
        return true;
    }
    if (!query && strlen(input)==9 && !strncmp_P(input,PSTR("VPROFILE"),8))
    {
        SelectProfile(input[8]-'0');
        return true;
    }
    if (query && !strcmp_P(input,PSTR("VPSTART")))
    {
        strcpy_P(response,PSTR("VPSTART"));
        utoa(StartupProfile(),response+7,10);
        pending=true;
        return true;
    }
    if (!query && !strcmp_P(input,PSTR("VPSAVE")))
    {
        SaveProfileSelection();
        return true;
    }
    if (!query && strlen(input)==7 && !strncmp_P(input,PSTR("VMSAVE"),6))
    {
        SaveProfile(input[6]-'0');
        return true;
    }
    if (strncmp_P(input,PSTR("VMP"),3)) { return false; }
    const char* suffix=input+3;
    uint8_t n=strlen(suffix);
    if (n<2 || suffix[0]<'0' || suffix[0]>'9' || suffix[1]<'0' || suffix[1]>'9') { return true; }
    uint8_t id=(suffix[0]-'0')*10+suffix[1]-'0';
    if (query)
    {
        int32_t value;
        bool ok=false;
        if (n==2) { ok=ProfileGet(ActiveProfile(),id,value); }
        else if (n==4 && suffix[2]>='0' && suffix[2]<='9' && suffix[3]>='0' && suffix[3]<='9')
        {
            PaddleProfile p;
            ok=StoredProfile(id,p) && ProfileGet(p,(suffix[2]-'0')*10+suffix[3]-'0',value);
        }
        if (ok)
        {
            strcpy(response,input);
            char* out=response+strlen(response);
            if (value<0) { *out++='-'; value=-value; }
            utoa(value,out,10);
            pending=true;
        }
    }
    else if (n>2)
    {
        const char* digits=suffix+2;
        bool negative=*digits=='-';
        digits+=negative;
        if (!*digits) { return true; }
        int32_t value=0;
        while (*digits)
        {
            if (*digits<'0' || *digits>'9' || value>32768) { return true; }
            value=value*10+*digits++-'0';
        }
        EditProfile(id,negative ? -value : value);
    }
    return true;
}

// Operator parameters are RAM-only until VSAVE. Bounds match keyer setters.
static bool OperatorCommand()
{
    static const char names[][9] PROGMEM={"VSPEED","VMODE","VREVERSE","VUPRI","VWEIGHT","VRATIO","VCOMP","VEXT","VPTT","VLEAD","VTAIL","VHANG","VMINSPD","VSPDRNG"};
    static const uint8_t lo[] PROGMEM={5,0,0,0,10,33,0,0,0,0,0,0,5,0};
    static const uint8_t hi[] PROGMEM={99,3,1,3,90,66,255,255,1,255,255,3,99,94};
    bool query=command[0]=='?';
    const char* input=command+query;
    for (uint8_t i=0;i<14;++i)
    {
        uint8_t n=strlen_P(names[i]);
        if (strncmp_P(input,names[i],n)) { continue; }
        Configuration c=ConfigurationGet();
        const char* suffix=input+n;
        if (query && !*suffix)
        {
            strcpy_P(response,names[i]);
            utoa(c.keyer[i],response+n,10);
            pending=true;
        }
        else if (!query && *suffix)
        {
            uint16_t v=0;
            while (*suffix)
            {
                if (*suffix<'0' || *suffix>'9' || v>255) { return true; }
                v=v*10+*suffix++-'0';
            }
            if (v>=pgm_read_byte(lo+i) && v<=pgm_read_byte(hi+i))
            {
                c.keyer[i]=v;
                ConfigurationSet(c);
                KeyerOperatorEdit(i,v);
            }
        }
        return true;
    }
    return false;
}

static void Process()
{
    if (!strncmp_P(command, PSTR("KT"), 2))
    {
        uint8_t n = strlen(command);
        if (n < 4 || (n & 1))
        {
            return;
        }
        for (uint8_t i = 2; i < n; ++i)
        {
            if (Hex(command[i]) < 0)
            {
                return;
            }
        }
        for (uint8_t i = 2; i < n; i += 2)
        {
            KeyerProtocolByte((Hex(command[i]) << 4) | Hex(command[i + 1]));
        }
        return;
    }
    if (!strcmp_P(command, PSTR("TX1")) || !strcmp_P(command, PSTR("TX2")))
    {
        RadioSetTx(command[2] - '0');
        return;
    }

    // Match the full RX command before publishing a new logical mode.
    for (uint8_t i = 0; i < 6; ++i)
    {
        if (!strcmp_P(command, rxNames[i]))
        {
            RadioSetRx(i);
            return;
        }
    }
    if (!strcmp_P(command, PSTR("X0")) || !strcmp_P(command, PSTR("X1")))
    {
        RadioSetPtt(command[1] == '1');
        return;
    }
    if (PaddleCommand() || OperatorCommand()) { return; }
    if (!strcmp_P(command, PSTR("?TX")))
    {
        Reply_P(RadioGetTx() == 1 ? PSTR("TX1") : PSTR("TX2"));
    }
    else if (!strcmp_P(command, PSTR("?RX")))
    {
        Reply_P(rxNames[RadioGetRx()]);
    }
    else if (!strcmp_P(command, PSTR("?NAME")))
    {
        Reply_P(PSTR("SO2R Mini"));
    }
    else if (!strcmp_P(command, PSTR("?FW")))
    {
        Reply_P(PSTR("0.9-dev20"));
    }
    else if (!strcmp_P(command, PSTR("?VWPM")))
    {
        char source;
        uint8_t wpm = KeyerNormalSpeed(source);
        ReportSpeed(false, wpm, source);
    }
    else if (!strcmp_P(command, PSTR("?EVWPM")))
    {
        Reply_P(speedEvents ? PSTR("EVWPM1") : PSTR("EVWPM0"));
    }
    else if (!strcmp_P(command, PSTR("EVWPM1")) || !strcmp_P(command, PSTR("EVWPM0")))
    {
        speedEvents = command[5] == '1';
        lastSpeed = 0; // Request a fresh snapshot at the next reporting opportunity.
    }
    else if (!strcmp_P(command, PSTR("?VAPI")))
    {
        Reply_P(PSTR("VAPI1"));
    }
    else if (!strcmp_P(command, PSTR("?VCAP")))
    {
        // Capabilities describe compiled hardware, not operator settings.
        constexpr uint32_t CAP_SPEED_POT = 0x00000001UL;
        constexpr uint32_t capabilities = ENABLE_SPEED_POT ? CAP_SPEED_POT : 0UL;
        strcpy_P(response, PSTR("VCAP"));
        for (uint8_t i = 0; i < 8; ++i)
        {
            response[4 + i] = ToHex((capabilities >> (28 - 4 * i)) & 15);
        }
        response[12] = 0;
        pending = true;
    }
#if ENABLE_DEBUG
    else if (!strcmp_P(command, PSTR("?VDBG")))
    {
        strcpy_P(response, PSTR("VDBG"));
        utoa(debugValue, response + 4, 10);
        pending = true;
    }
    else if (!strncmp_P(command, PSTR("VDBG"), 4))
    {
        const char* suffix = command + 4;
        if (!*suffix)
        {
            return;
        }
        uint16_t value = 0;
        for (; *suffix; ++suffix)
        {
            if (*suffix < '0' || *suffix > '9')
            {
                return;
            }
            value = value * 10 + (*suffix - '0');
            if (value > 255)
            {
                return;
            }
        }
        debugValue = value;
    }
#endif
    else if (!strcmp_P(command, PSTR("?KT")))
    {
        Reply_P(PSTR("KT"));
    }
    else if (!strcmp_P(command, PSTR("?EKT")))
    {
        Reply_P(keyerEvents ? PSTR("EKT1") : PSTR("EKT0"));
    }
    else if (!strcmp_P(command, PSTR("EKT1")) || !strcmp_P(command, PSTR("EKT0")))
    {
        keyerEvents = command[3] == '1';
        KeyerEventsEnable(keyerEvents);
    }
    else if (!strcmp_P(command, PSTR("?VECHO")))
    {
        Reply_P(ConfigurationGet().earlyEcho ? PSTR("VECHO1") : PSTR("VECHO0"));
    }
    else if (!strcmp_P(command, PSTR("VECHO1")) || !strcmp_P(command, PSTR("VECHO0")))
    {
        Configuration value = ConfigurationGet();
        value.earlyEcho = command[5] - '0';
        RadioSetConfiguration(value, false);
    }
    else if (!strcmp_P(command, PSTR("?X")))
    {
        Reply_P(RadioGetPtt() ? PSTR("X1") : PSTR("X0"));
    }
    else if (!strcmp_P(command, PSTR("?MAP1")) || !strcmp_P(command, PSTR("?MAP2")))
    {
        Configuration value = ConfigurationGet();
        Reply_P(command[4] == '1' ? (value.map1 == 1 ? PSTR("MAP11") : PSTR("MAP12")) : (value.map2 == 1 ? PSTR("MAP21") : PSTR("MAP22")));
    }
    else if (strlen(command) == 5 && !strncmp_P(command, PSTR("MAP"), 3) &&
        (command[3] == '1' || command[3] == '2') && (command[4] == '1' || command[4] == '2'))
    {
        Configuration value = ConfigurationGet();
        if (command[3] == '1')
        {
            value.map1 = command[4] - '0';
        }
        else
        {
            value.map2 = command[4] - '0';
        }
        RadioSetConfiguration(value, true);
    }
    else if (!strcmp_P(command, PSTR("?VLATCH")))
    {
        Reply_P(ConfigurationGet().vlatch ? PSTR("VLATCH1") : PSTR("VLATCH0"));
    }
    else if (!strcmp_P(command, PSTR("VLATCH0")) || !strcmp_P(command, PSTR("VLATCH1")))
    {
        Configuration value = ConfigurationGet();
        value.vlatch = command[6] - '0';
        RadioSetConfiguration(value, false);
    }
    else if (!strcmp_P(command, PSTR("?VINITTX")))
    {
        Reply_P(ConfigurationGet().initTx == 1 ? PSTR("VINITTX1") : PSTR("VINITTX2"));
    }
    else if (!strcmp_P(command, PSTR("VINITTX1")) || !strcmp_P(command, PSTR("VINITTX2")))
    {
        Configuration value = ConfigurationGet();
        value.initTx = command[7] - '0';
        ConfigurationSet(value);
    }
    else if (!strcmp_P(command, PSTR("?VINITRX")))
    {
        strcpy_P(response, PSTR("VINIT"));
        strcat_P(response, rxNames[ConfigurationGet().initRx]);
        pending = true;
    }
    else if (!strncmp_P(command, PSTR("VINITRX"), 7))
    {
        for (uint8_t i = 0; i < 4; ++i)
        {
            if (!strcmp_P(command + 5, rxNames[i]))
            {
                Configuration value = ConfigurationGet();
                value.initRx = i;
                ConfigurationSet(value);
                break;
            }
        }
    }
    else if (!strcmp_P(command, PSTR("?VBREAK")))
    {
        Reply_P(ConfigurationGet().breakMode ? PSTR("VBREAK1") : PSTR("VBREAK0"));
    }
    else if (!strcmp_P(command, PSTR("VBREAK0")) || !strcmp_P(command, PSTR("VBREAK1")))
    {
        Configuration value = ConfigurationGet();
        value.breakMode = command[6] == '1';
        KeyerSetBreakMode(value.breakMode);
        ConfigurationSet(value);
    }
    else if (!strcmp_P(command,PSTR("VSAVE")))
    {
        ConfigurationSave();
    }
    else if (!strcmp_P(command,PSTR("VRESTORE")))
    {
        if (RadioSetConfiguration(ConfigurationStored(),true))
        {
            SelectProfile(StartupProfile());
            KeyerOperatorApply();
        }
    }
    else if (!strcmp_P(command,PSTR("?VWKCFG")))
    {
        Reply_P(ConfigurationGet().wkcfg ? PSTR("VWKCFG1") : PSTR("VWKCFG0"));
    }
    else if (!strcmp_P(command,PSTR("VWKCFG0")) || !strcmp_P(command,PSTR("VWKCFG1")))
    {
        Configuration c=ConfigurationGet();
        c.wkcfg=command[6]-'0';
        ConfigurationSet(c);
    }
    else if (!strcmp_P(command, PSTR("?VRESET")))
    {
        Reply_P(PSTR("VRESET"));
    }
    else if (!strcmp_P(command, PSTR("VRESET")))
    {
        resetPending = RadioSetConfiguration(ConfigurationDefaults(), true);
        if (resetPending) { ResetProfiles(); ConfigurationSave(); KeyerOperatorApply(); }
    }
    else if (!strcmp_P(command, PSTR("?CR0")))
    {
        Reply_P(RadioGetFoot() ? PSTR("CR01") : PSTR("CR00"));
    }

    // Enabling an event also reports the current state.
    else if (!strcmp_P(command, PSTR("ECR01")) || !strcmp_P(command, PSTR("ECR00")))
    {
        footEvents = command[4] == '1';
        if (footEvents)
        {
            lastFoot = RadioGetFoot();
            Event_P(lastFoot ? PSTR("CR01") : PSTR("CR00"));
        }
    }
    else if (!strcmp_P(command, PSTR("?ECR0")))
    {
        Reply_P(footEvents ? PSTR("ECR01") : PSTR("ECR00"));
    }
    else if (!strcmp_P(command, PSTR("ETX0")) || !strcmp_P(command, PSTR("ETX1")))
    {
        txEvents = command[3] == '1';
        if (txEvents)
        {
            lastTx = RadioGetTx();
            Event_P(lastTx == 1 ? PSTR("TX1") : PSTR("TX2"));
        }
    }
    else if (!strcmp_P(command, PSTR("ERX0")) || !strcmp_P(command, PSTR("ERX1")))
    {
        rxEvents = command[3] == '1';
        if (rxEvents)
        {
            lastRx = RadioGetRx();
            Event_P(rxNames[lastRx]);
        }
    }
    else if (!strcmp_P(command, PSTR("?ETX")))
    {
        Reply_P(txEvents ? PSTR("ETX1") : PSTR("ETX0"));
    }
    else if (!strcmp_P(command, PSTR("?ERX")))
    {
        Reply_P(rxEvents ? PSTR("ERX1") : PSTR("ERX0"));
    }

    // Unknown queries are echoed; unknown non-query commands are ignored.
    else if (command[0] == '?')
    {
        Reply(command);
    }

}

void OtrspService()
{
    // Backpressure: retain the pending line and do not overwrite it with another.
    if (pending)
    {
        if (!SerialWriteLine(response))
        {
            return;
        }
        pending = false;
    }


    // A lost byte invalidates framing. Discard through CR and cancel host PTT.
    if (SerialFault())
    {
        discard = true;
        length = 0;
        RadioSetPtt(false);
        KeyerAbort();
        KeyerProtocolResetParser();
    }

    // Preserve command order until the reset is durable; UART faults still cancel PTT.
    if (resetPending)
    {
        if (ConfigurationSaved())
        {
            resetPending = false;
            Reply_P(PSTR("VRESET"));
        }
        return;
    }

    // Consume at most one byte per foreground service call.
    uint8_t value;
    bool received = SerialRead(value);
    if (received)
    {
        if (value == '\r')
        {
            if (!discard && length)
            {
                command[length] = 0;
                Process();
            }
            length = 0;
            discard = false;
        }
        else if (value < 32 || value == 127)
        {
            // Ignore ASCII control characters other than CR.
        }
        else if (!discard)
        {
            // Reject overlength or non-ASCII commands in their entirety.
            if (length == 15 || value > 126)
            {
                discard = true;
            }
            else
            {
                command[length++] = value;
            }
        }
    }
    if (pending)
    {
        return;
    }

    uint8_t keyerByte;
    if (KeyerEventRead(keyerByte)
#if ENABLE_SPEED_POT
        || (keyerEvents && SpeedPotReport(keyerByte))
#endif
    )
    {
        response[0] = '$'; response[1] = 'K'; response[2] = 'T';
        response[3] = ToHex(keyerByte >> 4); response[4] = ToHex(keyerByte & 15); response[5] = 0;
        pending = true;
        return;
    }

    // Report at most one changed state per pass. Rapid changes can coalesce.
    bool foot = RadioGetFoot();
    uint8_t tx = RadioGetTx(), rx = RadioGetRx();
    if (footEvents && foot != lastFoot)
    {
        lastFoot = foot;
        Event_P(foot ? PSTR("CR01") : PSTR("CR00"));
    }
    else if (txEvents && tx != lastTx)
    {
        lastTx = tx;
        Event_P(tx == 1 ? PSTR("TX1") : PSTR("TX2"));
    }
    else if (rxEvents && rx != lastRx)
    {
        lastRx = rx;
        Event_P(rxNames[rx]);
    }
    else if (speedEvents && !received && !length && !discard && SerialOutputIdle() &&
             !RadioGetFoot())
    {
        // Normal speed/source is telemetry, not a buffered character's
        // committed timing. Coalesce changes and keep normal WinKey
        // echo/status traffic ahead of an optional speed report.
        char source;
        uint8_t wpm = KeyerNormalSpeed(source);
        if ((wpm != lastSpeed || source != lastSpeedSource) &&
            ((!ManualActive() && !ManualPtt() && !ManualDown() &&
              !KeyerBusy() && !KeyerPtt() && !KeyerDown() && !RadioGetPtt()) ||
             KeyerSpeedReportWindow()))
        {
            ReportSpeed(true, wpm, source);
            // Do not leave a low-priority line pending until a later
            // service pass, which might be too close to an echo.
            if (SerialWriteLine(response))
            {
                lastSpeed = wpm;
                lastSpeedSource = source;
            }
            pending = false;
        }
    }

}
