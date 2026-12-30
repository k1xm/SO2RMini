// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
#include "ManualKeyer.h"
#include <util/atomic.h>
static ManualTiming published;
static ManualProfileTiming publishedProfile;
static bool profileEnabled, committedProfile;
static ResolvedMemory rules[2];
static uint8_t entryPaddles, cancellation;
static uint16_t committedNominal;
static volatile bool ready, active, down, ptt;
static bool blocked, lastDah, both, first;
static uint8_t memory, previousPaddles, priority;
static bool manualDah;
static uint16_t elapsed;
static uint16_t length;
static uint16_t gap;
static uint16_t hang;
static uint16_t leadLeft;
static uint16_t memoryElapsed;
static PaddleThresholds thresholds;
enum class State : uint8_t { Idle, Lead, Element, Gap, Hang };
static State state;
// Echo tokens: sentinel-coded Morse, 1 = word space. Zero is invalid.
static uint8_t echoPattern, echoCount, echoHead, echoTail, echoQueue[8];
static uint16_t echoIdle, echoDit;
static bool echoWord;
void ManualEchoReset()
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        echoPattern = echoCount = echoHead = echoTail = 0;
        echoIdle = 0;
        echoWord = false;
    }
}
bool ManualEchoRead(uint8_t& token)
{
    bool result = false;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        if (echoHead != echoTail)
        {
            token = echoQueue[echoTail];
            echoTail = (echoTail + 1) & 7;
            result = true;
        }
    }
    return result;
}
static void EchoQueue(uint8_t token)
{
    uint8_t next = (echoHead + 1) & 7;
    if (next != echoTail)
    {
        echoQueue[echoHead] = token;
        echoHead = next;
    }
}
static void EchoElement()
{
    if (echoCount < 7)
    {
        if (lastDah) { echoPattern |= 1U << echoCount; }
        ++echoCount;
    }
    else { echoCount = 8; }
    echoDit = committedNominal;
    echoIdle = 0;
    echoWord = true;
}
static void EchoTick()
{
    if (down || !echoWord) { return; }
    ++echoIdle;
    if (echoIdle == 2U * echoDit)
    {
        if (echoCount && echoCount <= 7) { EchoQueue(echoPattern | (1U << echoCount)); }
        echoCount = echoPattern = 0;
    }
    if (echoIdle >= 7U * echoDit)
    {
        EchoQueue(1);
        echoWord = false;
    }
}
void ManualPublish(const ManualTiming& value)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        published = value;
        profileEnabled = false;
        ready = true;
    }
}
void ManualPublishProfile(const ManualTiming& value, const ManualProfileTiming& profile)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        published = value;
        publishedProfile = profile;
        profileEnabled = ready = true;
    }
}
bool ManualActive() { return active; }
bool ManualDown() { return down; }
bool ManualPtt() { return ptt; }
// Called with interrupts disabled by KeyerSpeedReportWindow. Use the
// committed element timing, not the newly published speed. A bug-mode
// hand-keyed dah has no predictable boundary and is excluded.
bool ManualSpeedReportWindow()
{
    if (echoHead != echoTail || manualDah) { return false; }
    if (state == State::Element) { return length >= elapsed && length - elapsed >= 24; }
    if (state == State::Gap)
    {
        uint16_t end = length + gap;
        // Paddle echo may become due during a long key-up interval.
        if (echoWord && echoIdle < 2U * echoDit && 2U * echoDit - echoIdle < 24) { return false; }
        if (echoWord && echoIdle < 7U * echoDit && 7U * echoDit - echoIdle < 24) { return false; }
        return end >= elapsed && end - elapsed >= 24;
    }
    return false;
}

void ManualStop()
{
    echoCount = echoPattern = 0;
    echoWord = false;
    active = down = ptt = false;
    state = State::Idle;
    memory = previousPaddles = priority = 0;
    manualDah = false;
    blocked = true;
}
static uint16_t HangTicks(uint8_t pinConfig, bool bugDah)
{
    return ((bugDah ? 6U : 7U) + (1U << ((pinConfig >> 4) & 3))) * committedNominal;
}
void ManualAbort(uint8_t pinConfig)
{
    uint16_t left = 0;
    if (ptt)
    {
        if (state == State::Element) { left = HangTicks(pinConfig, manualDah); }
        else if (state == State::Gap)
        {
            uint16_t spent = elapsed - length;
            left = hang > spent ? hang - spent : 0;
        }
        else if (state == State::Hang) { left = hang; }
    }
    ManualStop();
    if (left)
    {
        hang = left;
        active = ptt = true;
        state = State::Hang;
    }
}
void ManualAbortTick()
{
    if (ptt && (!hang || --hang == 0)) { ManualStop(); }
}
void ManualAllowStart() { blocked = false; }
static void Select(uint8_t requests, uint8_t paddles, uint8_t mode, uint8_t pinConfig)
{
    bool previousDah = lastDah;
    both = requests == 3;
    lastDah = both ? !lastDah : requests == 2;
    if ((mode & 0x30) == 0x20 && both)
    {
        uint8_t fixed = pinConfig >> 6;
        if (paddles == 3) { lastDah = fixed ? fixed != 2 : priority == 2; }
        else if (memory & (previousDah ? 1 : 2)) { lastDah = !previousDah; }
        else if (memory) { lastDah = (memory & 2) != 0; }
        else { lastDah = paddles == 2; }
    }
    if ((mode & 0x30) == 0x30) { lastDah = (requests & 2) != 0; }
    memory = 0;
    entryPaddles = paddles;
    if (profileEnabled && publishedProfile.retention && both && (mode & 0x30) <= 0x10 && ((mode & 0x30) == 0 || paddles != 3))
    {
        memory = paddles & (lastDah ? 1 : 2);
    }
}

// Snapshot the selected element at logical start, including during PTT lead.
static void CommitElement(uint8_t mode)
{
    committedNominal = published.nominal;
    thresholds = first ? published.first : published.normal;
    committedProfile = profileEnabled;
    if (committedProfile)
    {
        const ResolvedMemory* source = first ? publishedProfile.first : publishedProfile.normal;
        uint8_t index = lastDah ? 2 : 0;
        rules[0] = source[index];
        rules[1] = source[index + 1];
        cancellation = publishedProfile.cancellation;
    }
    length = (lastDah ? published.dah : published.dit) + (first ? published.extension : 0);
    gap = published.gap;
    manualDah = (mode & 0x30) == 0x30 && lastDah;
    first = false;
    elapsed = 0;
    memoryElapsed = 0;
}

// Physical CW starts only after the lead; committed timing is retained.
static void StartCW(uint8_t mode)
{
    down = true;
    if (mode & 0x40) { EchoElement(); }
    state = State::Element;
}
static void Sample(uint8_t paddles, uint8_t pressed)
{
    if (committedProfile)
    {
        for (uint8_t i = 0; i < 2; ++i)
        {
            const ResolvedMemory& r = rules[i];
            uint8_t mask = 1U << i;
            bool reached = memoryElapsed >= r.ticks;
            if ((r.rule == 1 && reached && (paddles & mask)) ||
                (r.rule == 2 && reached && (pressed & mask)) ||
                (r.rule == 3 && ((reached ? paddles : pressed) & mask)))
            {
                memory |= mask;
            }
        }
        return;
    }
    if ((paddles & 1) && memoryElapsed >= (lastDah ? thresholds.hd : thresholds.dd)) { memory |= 1; }
    if ((paddles & 2) && memoryElapsed >= (lastDah ? thresholds.hh : thresholds.dh)) { memory |= 2; }
}
void ManualTick(uint8_t paddles, bool permitted, uint8_t mode, bool autoPtt, uint8_t lead, uint8_t pinConfig)
{
    if (!permitted)
    {
        ManualStop();
        return;
    }
    if (mode & 0x40) { EchoTick(); }
    else { echoCount = echoPattern = 0; echoWord = false; }
    if (blocked)
    {
        if (!paddles) { blocked = false; }
        return;
    }
    if (mode & 8) { paddles = ((paddles & 1) << 1) | ((paddles & 2) >> 1); }
    uint8_t pressed = paddles & ~previousPaddles;
    if (pressed) { priority = pressed == 2 ? 2 : 1; }
    previousPaddles = paddles;
    if (state == State::Idle)
    {
        if (!ready || !paddles) { return; }
        active = true;
        ptt = autoPtt;
        first = true;
        lastDah = true; // dit first for simultaneous initial requests
        Select(paddles, paddles, mode, pinConfig);
        CommitElement(mode);
        leadLeft = autoPtt ? 40U * lead : 0;
        if (leadLeft) { state = State::Lead; }
        else { StartCW(mode); }
        return;
    }
    if (state == State::Lead)
    {
        // Advance logical memory time without consuming physical CW duration.
        ++memoryElapsed;
        if ((mode & 0x30) == 0x30)
        {
            // Preserve the existing bug-mode lead behavior.
            memory |= paddles & (lastDah ? 1 : 2);
        }
        else
        {
            Sample(paddles, pressed);
        }
        if (--leadLeft == 0)
        {
            StartCW(mode);
        }
        return;
    }
    if (state == State::Element || state == State::Gap)
    {
        if (state == State::Element && manualDah)
        {
            if (paddles & 2) { return; }
            down = false;
            manualDah = false;
            hang = HangTicks(pinConfig, true);
            state = State::Hang;
            memory = 0;
            return;
        }
        ++elapsed;
        ++memoryElapsed;
        if ((mode & 0x30) == 0x30) { memory |= paddles & 2; }
        else { Sample(paddles, pressed); }
        if (state == State::Element && elapsed >= length)
        {
            down = false;
            // Provisional manual hang; final PTT policy belongs to 0.8.0.
            hang = HangTicks(pinConfig, false);
            state = State::Gap;
        }
        if (state == State::Gap && elapsed >= length + gap)
        {
            if ((mode & 0x30) == 0x10)
            {
                if (committedProfile && cancellation == 1)
                {
                    if (entryPaddles == 3) { memory &= paddles; }
                }
                else if (both && !paddles) { memory = 0; }
            }
            if (memory | paddles)
            {
                Select(memory | paddles, paddles, mode, pinConfig);
                CommitElement(mode);
                StartCW(mode);
            }
            else
            {
                hang = hang > gap ? hang - gap : 0;
                state = State::Hang;
            }
        }
        return;
    }
    if (paddles)
    {
        Select(paddles, paddles, mode, pinConfig);
        CommitElement(mode);
        StartCW(mode);
    }
    else if (!hang || --hang == 0)
    {
        active = ptt = false;
        state = State::Idle;
    }
}
