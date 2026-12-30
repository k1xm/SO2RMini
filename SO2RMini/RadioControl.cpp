// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.

// RadioControl.cpp
// Radio routing and PTT arbitration.
// The timer ISR owns normal output changes; the main loop publishes requests and reads status.

#include "RadioControl.h"
#include "Hardware.h"
#include "Keyer.h"
#include "ManualKeyer.h"
#include <util/atomic.h>

// Main loop publishes selections; the ISR retains the old physical PTT owner
// until its tail ends. TX/RX status represents the selected logical mode.
static volatile uint8_t requestedTx = 1, actualTx = 1, requestedRx = 0;

// Host PTT is a request for the selected destination; a TX change cancels it.
static volatile bool hostPtt, footDown;
static volatile bool footBlocked;
static volatile bool paddleBlocked;

// ISR-owned counters, in 250 us ticks.
static uint8_t debounce;
static volatile uint8_t settle = RELAY_SETTLE_TICKS;
static volatile uint8_t map1 = 1, map2 = 2, actualPhysical = 1;
static volatile bool vlatch;
// 0: normal, 1: first output tick of handoff, 2: draining old PTT.
static volatile uint8_t txHandoff;

static uint8_t Physical(uint8_t logical)
{
    return logical == 1 ? map1 : map2;
}

static uint8_t ReceivePhysical()
{
    if (vlatch && ((hostPtt && !txHandoff) || KeyerComputerLatch()) && !footBlocked)
    {
        return Physical(actualTx == 1 ? 2 : 1);
    }
    if (requestedRx < 2)
    {
        return Physical(requestedRx + 1);
    }
    return map1 == map2 ? map1 : 3;
}

void RadioInitialize()
{
    Configuration value = ConfigurationGet();
    map1 = value.map1;
    map2 = value.map2;
    vlatch = value.vlatch;
    KeyerSetEcho(value.earlyEcho);
    KeyerSetBreakMode(value.breakMode);
    requestedTx = actualTx = value.initTx;
    requestedRx = value.initRx;
    actualPhysical = Physical(actualTx);
    HardwareTx(actualPhysical);
    HardwareRx(ReceivePhysical());
    HardwarePtt(0);

    // A footswitch held at startup must be released before it can key a radio.
    footBlocked = HardwareFootDown();
    KeyerTxInhibit(footBlocked);
}

void RadioTick()
{
    // Require consecutive samples different from the accepted state.
    bool raw = HardwareFootDown();
    if (raw == footDown)
    {
        debounce = 0;
    }
    else if (++debounce >= FOOT_DEBOUNCE_TICKS)
    {
        footDown = raw;
        debounce = 0;
    }

    // Release interlock only after both raw and debounced inputs are inactive.
    if (footBlocked && !raw && !footDown)
    {
        footBlocked = false;
        KeyerTxInhibit(false);
    }

    if (txHandoff)
    {
        HardwareCw(0);

        // Any foot closure before the new routing is committed invalidates
        // new-radio work. A held paddle must not break into the new message.
        if (raw || footDown)
        {
            if (!footBlocked)
            {
                hostPtt = false;
                KeyerAbort();
            }
            footBlocked = true;
            KeyerTxInhibit(true);
        }
        if (HardwarePaddles())
        {
            paddleBlocked = true;
        }

        // The request already cleared the old keyer state. The first ISR
        // tick physically drops CW, so do not decrement its tail prematurely.
        if (txHandoff == 1)
        {
            txHandoff = 2;
        }
        else
        {
            KeyerAbortTick();
        }
        if (KeyerPtt() || ManualPtt())
        {
            HardwarePtt(actualPhysical);
            HardwareRx(ReceivePhysical());
            return;
        }
        HardwarePtt(0);
        txHandoff = 0;
        KeyerTxAbortComplete();
    }

    // Commit the new physical route only after the old PTT owner is idle.
    if (requestedTx != actualTx || Physical(requestedTx) != actualPhysical)
    {
        HardwareCw(0);
        HardwarePtt(0);
        if (!footBlocked && (raw || footDown))
        {
            // A press between request and relay operation can invalidate queued work.
            hostPtt = false;
            KeyerAbort();
        }
        footBlocked = raw || footDown;
        KeyerTxInhibit(footBlocked);
        actualPhysical = Physical(requestedTx);
        HardwareTx(actualPhysical);
        actualTx = requestedTx;
        settle = RELAY_SETTLE_TICKS;
    }

    uint8_t paddles = HardwarePaddles();
    if (paddleBlocked)
    {
        if (!paddles)
        {
            paddleBlocked = false;
        }
        paddles = 0;
    }
    bool permitted = !settle && !footBlocked;
    if (KeyerPhysicalActive())
    {
        KeyerPhysicalTick(paddles, permitted);
    }
    else if (ManualActive())
    {
        KeyerManualTick(paddles, permitted);
    }
    else if (KeyerBusy() || (KeyerStatus() & 2))
    {
        if (paddles && KeyerBusy() && !(KeyerStatus() & 2) && permitted)
        {
            KeyerPhysicalStart(paddles);
            KeyerPhysicalTick(paddles, permitted);
        }
        else
        {
            KeyerManualTick(paddles, false);
            KeyerTick(permitted);
        }
    }
    else
    {
        KeyerManualTick(paddles, permitted);
        if (!ManualActive()) { KeyerTick(permitted); }
    }

    // Preserve logical stereo variants for queries; all use the same physical mask.
    HardwareRx(ReceivePhysical());

    // Inhibit PTT throughout relay settling, including startup.
    if (settle)
    {
        --settle;
        HardwarePtt(0);
    }
    else
    {
        HardwarePtt(!footBlocked && (hostPtt || footDown || KeyerPtt() || ManualPtt()) ? actualPhysical : 0);
        HardwareCw(!footBlocked && (KeyerDown() || ManualDown()) ? actualPhysical : 0);
    }

}

void RadioSetTx(uint8_t radio)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        if (radio != requestedTx)
        {
            hostPtt = false;
            footBlocked = footBlocked || footDown || HardwareFootDown();
            paddleBlocked = paddleBlocked || HardwarePaddles();

            if (!txHandoff)
            {
                // Finish the old PTT tail but discard its CW immediately.
                // No new work can enter the queue before this atomic boundary.
                KeyerTxAbort();
                txHandoff = 1;
            }
            else
            {
                // Another destination was selected before the handoff completed.
                // Discard work for that intermediate destination, not the old tail.
                KeyerAbort();
            }
            KeyerTxInhibit(footBlocked);
            requestedTx = radio;
        }
    }
}

void RadioSetRx(uint8_t mode)
{
    requestedRx = mode;
}

void RadioSetPtt(bool on)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        // Check selection and interlock together with the request update.
        hostPtt = on && !footBlocked;
    }

}

uint8_t RadioGetTx()
{
    return requestedTx;
}

uint8_t RadioGetRx()
{
    return requestedRx;
}

bool RadioGetFoot()
{
    return footDown;
}

// Publish mapping and idle decision together; no EEPROM work with interrupts masked.
bool RadioSetConfiguration(Configuration value, bool requireIdle)
{
    bool accepted = false;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        if (!requireIdle || (!txHandoff && !KeyerBusy() && !ManualActive() && !hostPtt && !footDown && !HardwareFootDown() && !settle &&
            requestedTx == actualTx && Physical(requestedTx) == actualPhysical))
        {
            map1 = value.map1;
            map2 = value.map2;
            vlatch = value.vlatch;
            KeyerSetEcho(value.earlyEcho);
            KeyerSetBreakMode(value.breakMode);
            accepted = true;
        }
    }
    if (accepted)
    {
        ConfigurationSet(value);
    }
    return accepted;
}

bool RadioGetPtt()
{
    return hostPtt;
}
