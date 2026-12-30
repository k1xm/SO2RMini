// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.
#include "Keyer.h"
#include "Morse.h"
#include "ManualKeyer.h"
#include "Configuration.h"
#include <string.h>
#include <util/atomic.h>
#include <avr/pgmspace.h>

// ISR consumes raw bytes; foreground publishes complete entries atomically.
static uint8_t buffer[128];
static volatile uint16_t readIndex, writeIndex, endIndex;
static bool overwrite, pointerValid = true, originValid = true;
// Effective message origin, not a physical ring slot. The ISR advances it
// for the executed two-byte controls observed to count as one in WK3.
static volatile uint16_t origin;
struct ElementTiming
{
    uint16_t dit, dah, gap, extension;
};
static volatile uint16_t ditTicks = 240;
static volatile ElementTiming timing = {240, 720, 240, 0};
static ElementTiming characterTiming;
static uint8_t weight = 50, ratio = 50, compensation, extension;
static uint8_t programmedSpeed = 20;
static bool timingDirty = true;
static uint8_t bufferedSpeed;
static uint8_t minimumSpeed = 5, maximumSpeed = 99;
static bool firstElement;
static volatile uint8_t mode = 4, lead, tail, manualPinConfig = 1;
static volatile bool autoPtt = true, earlyEcho = false;
static volatile bool busy, ptt, down, latch, xoff, breaking;
// A TX-change notification is not a physical paddle lockout.
static volatile bool txAbortNotice;
// Ordinary manual activity owns the host lockout independently of the
// computer-to-paddle takeover state and the physical PTT output.
static volatile bool manualOwner, manualBreak, manualBusy;
static volatile bool paused, tuning;
static volatile bool bufferedPtt, waiting, timedDown;
static bool mergePending, characterMerge;
static uint8_t secondsRemaining;
static uint16_t secondTicks, bufferedLead;
static volatile bool tuneSession;
static uint32_t tuneTicks;
static uint16_t remaining, characterDit, tailRemaining;
static uint8_t character, pattern;
static bool characterEarly, characterEcho;
enum class Phase : uint8_t
{
    Idle, Lead, Element, Gap, EchoGap, LetterGap, Space, TuneLead, Tune, TimedLead, Timed, Wait
};
static Phase phase;
// Physical paddle recovery is independent of TX handoff notification.
static volatile uint8_t breakMode;
static volatile bool physical, manualTimingFresh;
static bool takeover, releaseRequired, finishElement, carrierGapPending;
static uint8_t initiatingPaddles;
static uint16_t physicalGap, recovery, manualNominal = 240, manualGap = 240;


// Both producers serialize through interrupt exclusion. Foreground consumes.
static uint8_t events[64];
static volatile uint8_t eventHead, eventTail;
static volatile bool eventEnabled, eventOverflow, manualEchoHost;
static uint8_t lastStatus = 0xc0;

static uint8_t Status()
{
    return 0xc0 | ((busy || manualBusy) ? 4 : 0) | ((paused || waiting) ? 0x10 : 0) | (timedDown ? 8 : 0) | ((breaking || manualBreak || txAbortNotice) ? 2 : 0) | (xoff ? 1 : 0);
}

void KeyerEvent(uint8_t value)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        if (eventEnabled)
        {
            uint8_t next = (eventHead + 1) & 63;
            if (next != eventTail)
            {
                events[eventHead] = value;
                eventHead = next;
            }
            else
            {
                eventOverflow = true;
            }
        }
    }
}

static void Report()
{
    uint8_t status = Status();
    if (status != lastStatus)
    {
        lastStatus = status;
        KeyerEvent(status);
    }
}

void KeyerEventsEnable(bool enabled)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        ManualEchoReset();
        eventEnabled = enabled;
        eventHead = eventTail = 0;
        eventOverflow = false;
    }
}

bool KeyerEventRead(uint8_t& value)
{
    bool result = false;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        if (eventHead != eventTail)
        {
            value = events[eventTail];
            eventTail = (eventTail + 1) & 63;
            result = true;
        }
        else if (eventOverflow)
        {
            eventOverflow = false;
            value = Status();
            result = true;
        }
    }
    return result;
}

void KeyerInitialize()
{
    phase = Phase::Idle;
}

// Timing verified experimentally on a genuine Winkey 2 at 20 WPM.
// D = nominal dit, R = nominal dah/dit ratio, W = weight percent,
// C = compensation, F = first element extension (all times in ticks).
// A = D * (W - 50) / 50 + C
// Dit = D + A; dah = R * D + A; element gap = D - A.
// Letter gap = 3 * D - A; word gap = 7 * D - A.
// The letter gap includes the element gap plus two nominal dits;
// a word space adds four more nominal dits.
// Add F only to the first key-down of a CW session, regardless of PTT.
// Extension does not shorten spacing. Exact WK2 rounding and extreme
// limits are uncharacterized. Clamp A to keep all intervals positive.
// Timing is calculated only in the ISR, normally during key-up spacing.
// The calculation is bounded; verify its worst-case execution time on AVR.
static const uint16_t ditTable[95] PROGMEM =
{
    960, 800, 686, 600, 533, 480, 436, 400, 369, 343,
    320, 300, 282, 267, 253, 240, 229, 218, 209, 200,
    192, 185, 178, 171, 166, 160, 155, 150, 145, 141,
    137, 133, 130, 126, 123, 120, 117, 114, 112, 109,
    107, 104, 102, 100, 98, 96, 94, 92, 91, 89,
    87, 86, 84, 83, 81, 80, 79, 77, 76, 75,
    74, 73, 72, 71, 70, 69, 68, 67, 66, 65,
    64, 63, 62, 62, 61, 60, 59, 59, 58, 57,
    56, 56, 55, 55, 54, 53, 53, 52, 52, 51,
    51, 50, 49, 49, 48
};

static uint16_t DitForSpeed(uint8_t speed)
{
    return pgm_read_word(&ditTable[speed - 5]);
}

// 5243 / 2^18 is slightly greater than 1/50. For our inputs
// (at most 63360), the estimate is exact or one too high.
static uint16_t Divide50(uint16_t n)
{
    // Extract the upper word before shifting the remaining two bits.
    uint32_t product = static_cast<uint32_t>(n) * 5243U;
    uint16_t high = static_cast<uint16_t>(product >> 16);
    uint16_t q = high >> 2;
    if (q * 50U > n)
    {
        --q;
    }
    return q;
}

static ElementTiming CalculateTiming(uint16_t d)
{
    // d * ratio <= 63360. Split before multiplying by three.
    uint16_t product = d * ratio;
    uint16_t q = Divide50(product);
    uint8_t r = product - q * 50U;
    uint16_t dah = 3U * q + (r >= 9) + (r >= 25) + (r >= 42);
    uint8_t magnitude = weight >= 50 ? weight - 50 : 50 - weight;
    int16_t adjustment = Divide50(d * magnitude + 25U);
    if (weight < 50)
    {
        adjustment = -adjustment;
    }
    adjustment += 4 * static_cast<int16_t>(compensation);
    if (adjustment >= static_cast<int16_t>(d))
    {
        adjustment = d - 1;
    }
    if (adjustment <= -static_cast<int16_t>(d))
    {
        adjustment = 1 - static_cast<int16_t>(d);
    }
    return {static_cast<uint16_t>(d + adjustment), static_cast<uint16_t>(dah + adjustment),
        static_cast<uint16_t>(d - adjustment), static_cast<uint16_t>(4U * extension)};
}

static void PublishTiming(uint16_t d, const ElementTiming& value)
{
    ditTicks = d;
    timing.dit = value.dit;
    timing.dah = value.dah;
    timing.gap = value.gap;
    timing.extension = value.extension;
}

static void RestoreSpeed()
{
    bufferedSpeed = 0;
    timingDirty = true;
}

// Only called from KeyerTick, on mutually exclusive paths.
static void EnsureTiming()
{
    if (timingDirty)
    {
        uint16_t d = DitForSpeed(bufferedSpeed ? bufferedSpeed : programmedSpeed);
        PublishTiming(d, CalculateTiming(d));
        timingDirty = false;
    }
}

// Foreground only: calculate and publish manual timing when inputs change.
void KeyerManualService()
{
    uint8_t token;
    while (ManualEchoRead(token))
    {
        uint8_t value = MorseDecode(token);
        if (value) { KeyerEvent(value); }
    }
    static uint8_t previous[6];
    static uint16_t previousRevision;
    static bool valid;
    uint8_t inputs[6];
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        inputs[0] = bufferedSpeed ? bufferedSpeed : programmedSpeed;
        inputs[1] = weight;
        inputs[2] = ratio;
        inputs[3] = compensation;
        inputs[4] = extension;
    }
    inputs[5] = PaddleCurrentSwitch();
    uint16_t revision = ProfileRevision();
    if (valid && !memcmp(inputs, previous, sizeof inputs) && revision == previousRevision)
    {
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
        {
            manualTimingFresh = !bufferedSpeed && inputs[0] == programmedSpeed;
        }
        return;
    }
    // CalculateTiming reads foreground-owned weighting parameters; speed is snapshotted.
    uint16_t d = DitForSpeed(inputs[0]);
    ElementTiming t = CalculateTiming(d);
    const PaddleProfile& profile = ActiveProfile();
    ManualTiming m = {t.dit, t.dah, t.gap, t.extension, d, {}, {}};
    ManualProfileTiming resolved;
    resolved.cancellation = profile.cancellation;
    resolved.retention = profile.retention;
    for (uint8_t i = 0; i < 4; ++i)
    {
        uint16_t down = i < 2 ? t.dit : t.dah;
        resolved.normal[i] = ProfileResolve(profile, i, inputs[0], inputs[5], d, down, t.gap);
        resolved.first[i] = ProfileResolve(profile, i, inputs[0], inputs[5], d, down+t.extension, t.gap);
    }
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        ManualPublishProfile(m, resolved);
        manualNominal = d;
        manualGap = t.gap;
        manualTimingFresh = !bufferedSpeed && inputs[0] == programmedSpeed;
    }
    memcpy(previous, inputs, sizeof inputs);
    previousRevision = revision;
    valid = true;
}
void KeyerManualTick(uint8_t paddles, bool permitted)
{
    ManualTick(paddles, permitted, (manualEchoHost && eventEnabled) ? mode : (mode & ~0x40), autoPtt, lead, manualPinConfig);
    // ManualActive includes the committed hang even with automatic PTT off.
    // Do not use the physical takeover flag: that path has its own scheduler.
    manualOwner = ManualActive();
    if (manualEchoHost && manualOwner)
    {
        if (!manualBreak)
        {
            manualBreak = manualBusy = true;
            Report();
        }
    }
    else if (manualBreak)
    {
        manualBreak = false;
        if (manualBusy && permitted) { Report(); }
        manualBusy = false;
        Report();
    }
}
void KeyerSetPinConfig(uint8_t value) { manualPinConfig = value; }

void KeyerSetSpeed(uint8_t speed)
{
    if (speed >= 5 && speed <= 99)
    {
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
        {
            manualTimingFresh = false;
            programmedSpeed = speed;
            bufferedSpeed = 0;
            timingDirty = true;
        }
    }
}
void KeyerCancelBufferedSpeed()
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        RestoreSpeed();
    }
}

void KeyerSetSpeedRange(uint8_t minimum, uint8_t maximum)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        minimumSpeed = minimum;
        maximumSpeed = maximum;
        if (bufferedSpeed && (bufferedSpeed < minimum || bufferedSpeed > maximum))
        {
            RestoreSpeed();
        }
    }
}
void KeyerSetWeight(uint8_t value)
{
    if (value >= 10 && value <= 90)
    {
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
        {
            manualTimingFresh = false;
            weight = value;
            timingDirty = true;
        }
    }
}
void KeyerSetRatio(uint8_t value)
{
    if (value >= 33 && value <= 66)
    {
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
        {
            manualTimingFresh = false;
            ratio = value;
            timingDirty = true;
        }
    }
}
void KeyerSetCompensation(uint8_t value)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        manualTimingFresh = false;
        compensation = value;
        timingDirty = true;
    }
}
void KeyerSetExtension(uint8_t value)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        manualTimingFresh = false;
        extension = value;
        timingDirty = true;
    }
}
void KeyerSetMode(uint8_t value)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        if ((mode ^ value) & 0x40) { ManualEchoReset(); }
        mode = value;
    }
}
void KeyerSetManualEchoHost(bool enabled)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        ManualEchoReset();
        manualEchoHost = enabled;
        if (enabled && manualOwner && !manualBreak)
        {
            manualBreak = manualBusy = true;
            Report();
        }
        else if (!enabled && manualBreak)
        {
            manualBreak = manualBusy = false;
            Report();
        }
    }
}
void KeyerSetTiming(uint8_t l, uint8_t t)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        lead = l;
        tail = t;
    }
}
void KeyerSetAutoPtt(bool enabled)
{
    autoPtt = enabled;
}
void KeyerSetEcho(bool early)
{
    earlyEcho = early;
}
bool KeyerBusy()
{
    bool result;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        result = physical || busy || latch || bufferedPtt || tuning || readIndex != endIndex;
    }
    return result;
}
bool KeyerPtt()
{
    return ptt || bufferedPtt;
}
bool KeyerLatch()
{
    return latch;
}
bool KeyerComputerLatch()
{
    return bufferedPtt || (latch && !tuneSession);
}
bool KeyerDown()
{
    return down;
}
uint8_t KeyerStatus()
{
    return Status();
}

static void EditReport()
{
    uint16_t pending = endIndex - readIndex;
    if (pending >= 96)
    {
        xoff = true;
    }
    else if (pending <= 31)
    {
        xoff = false;
    }
    Report();
}

static volatile bool txInhibit;

// At 38400 baud a nine-byte speed event plus two bytes already in
// the UART takes at most 2.865 ms of wire time. Reserve 6 ms before
// the next ordinary boundary, allowing margin for foreground/ISR delays.
// No new work in the timer ISR.
bool KeyerSpeedReportWindow()
{
    bool result;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        result = !physical && !breaking && !txAbortNotice && !txInhibit &&
                 eventHead == eventTail && !eventOverflow &&
                 (ManualActive() ? ManualSpeedReportWindow() :
                  (remaining >= 24 && (phase == Phase::Element || phase == Phase::Gap || phase == Phase::LetterGap)));
    }
    return result;
}

void KeyerTxInhibit(bool enabled) { txInhibit = enabled; }

// Called with interrupts disabled. Each insertion has raw-byte semantics.
static bool InsertByte(uint8_t value)
{
    if (txInhibit || breaking || manualOwner || manualBreak || tuning)
    {
        return false;
    }
    if (readIndex == endIndex)
    {
        writeIndex = endIndex;
        overwrite = false;
        pointerValid = true;
    }
    uint16_t pending = endIndex - readIndex;
    uint16_t offset = writeIndex - readIndex;
    if (!pointerValid || offset > pending || (overwrite && offset == pending))
    {
        return false;
    }
    if (!overwrite && offset == sizeof(buffer))
    {
        KeyerAbort();
        return false;
    }
    buffer[writeIndex++ & 127] = value;
    // Repositioning in append mode may replace bytes, but must not discard
    // the valid suffix. Extend the high-water mark only at the old end.
    if (!overwrite && offset == pending)
    {
        endIndex = writeIndex;
    }
    if (static_cast<uint16_t>(endIndex - origin) > 383)
    {
        originValid = false;
    }
    EditReport();
    return true;
}

bool KeyerAppendCommand(uint8_t value, uint8_t parameter, bool hasParameter)
{
    bool accepted;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        accepted = InsertByte(value);
        // Publish ordinary command pairs together, but apply overflow and
        // editing rules to each byte independently.
        if (hasParameter)
        {
            bool parameterAccepted = InsertByte(parameter);
            accepted = accepted && parameterAccepted;
        }
    }
    return accepted;
}

bool KeyerAppend(uint8_t value)
{
    return KeyerAppendCommand(value, 0, false);
}

void KeyerBackspace()
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        if (readIndex != endIndex)
        {
            --endIndex;
            if (static_cast<uint16_t>(writeIndex - readIndex) > static_cast<uint16_t>(endIndex - readIndex))
            {
                writeIndex = endIndex;
            }
            EditReport();
        }
    }
}

void KeyerPointer(uint8_t operation, uint8_t value)
{
    if (operation == 3)
    {
        // One bounded atomic insertion at a time, not a long interrupt lock.
        while (value--)
        {
            if (!KeyerAppend(0))
            {
                break;
            }
        }
        return;
    }
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        if (operation == 0 && readIndex == endIndex)
        {
            origin = writeIndex = endIndex;
            originValid = pointerValid = true;
            overwrite = false;
        }
        else if (operation == 1 || operation == 2)
        {
            uint16_t target = origin + value;
            // An append beyond the valid end selects the end, never unwritten
            // ring slots. Keep rejecting committed and invalid-origin targets.
            if (originValid && operation == 2 && value > static_cast<uint16_t>(endIndex - origin))
            {
                target = endIndex;
            }
            uint16_t offset = target - readIndex;
            uint16_t pending = endIndex - readIndex;
            pointerValid = originValid && (operation == 2 ? offset <= pending : offset < pending);
            if (pointerValid)
            {
                writeIndex = target;
                overwrite = operation == 1;
            }
        }
    }
}

static void Abort(bool report)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        manualBreak = manualBusy = false;
        if (physical)
        {
            physical = false;
            initiatingPaddles = 0;
            finishElement = false;
            breaking = false;
        }
        readIndex = writeIndex = endIndex = origin = 0;
        overwrite = false;
        originValid = pointerValid = true;
        RestoreSpeed();
        paused = tuning = false;
        bufferedPtt = waiting = timedDown = mergePending = characterMerge = false;
        secondsRemaining = 0;
        secondTicks = bufferedLead = 0;
        tuneTicks = 0;
        if (down)
        {
            tailRemaining = 2U * characterDit + ((phase == Phase::Timed || phase == Phase::Tune) ? 0 : characterTiming.gap) + 40U * tail;
        }
        down = busy = xoff = false;
        phase = Phase::Idle;
        remaining = 0;
        // Preserve the automatic tail after an ordinary clear; radio switching waits for it.
        if (report) { Report(); }
    }
}

void KeyerAbort()
{
    Abort(true);
}

// A host clear during ordinary manual recovery clears BUSY but does
// not stop the manual engine or release the BREAKIN admission gate.
// Existing physical takeover already cleared the computer queue; do not
// cancel its committed element or recovery on a redundant host clear.
void KeyerClearBuffer()
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        if (manualBreak)
        {
            Abort(false);
            manualBreak = true;
            Report();
        }
        else if (physical)
        {
            paused = false;
            Report();
        }
        else
        {
            Abort(true);
        }
    }
}

void KeyerSetBreakMode(uint8_t value) { breakMode = value; }
bool KeyerPhysicalActive() { return physical; }

void KeyerPhysicalStart(uint8_t paddles)
{
    // ISR only. Snapshot committed timing before clearing the computer queue.
    bool ordinary = phase == Phase::Element && down;
    bool carrier = down && (phase == Phase::Tune || phase == Phase::Timed);
    bool ordinarySpacing = phase == Phase::Gap || phase == Phase::EchoGap ||
        (phase == Phase::LetterGap && character != 0x19);
    uint16_t left = remaining;
    uint16_t gap = characterTiming.gap;
    uint16_t spacing = (phase == Phase::Gap || phase == Phase::EchoGap) ? remaining : 0;
    bool heldPtt = KeyerPtt();
    bool leadPending = phase == Phase::Lead || phase == Phase::TuneLead || phase == Phase::TimedLead;
    Abort(false);
    physical = breaking = true;
    takeover = breakMode != 0;
    releaseRequired = !takeover;
    initiatingPaddles = takeover ? paddles : 0;
    finishElement = ordinary;
    remaining = ordinary ? left : 0;
    physicalGap = ordinary ? gap : spacing;
    carrierGapPending = carrier && takeover;
    if (leadPending && takeover)
    {
        physicalGap = left;
        // No computer CW was sent; the remaining lead now belongs to manual CW.
        latch = false;
    }
    down = ordinary;
    if (heldPtt && takeover) { ptt = true; }
    if (ordinary || (ordinarySpacing && tailRemaining))
    {
        if (ordinary) { tailRemaining = 0; }
        // The active element and physicalGap remain committed. Only the
        // interrupted computer tail uses the restored normal speed.
        uint16_t normalDit = DitForSpeed(programmedSpeed);
        if (characterDit != normalDit)
        {
            uint16_t normalGap = CalculateTiming(normalDit).gap;
            if (!ordinary)
            {
                // Adjust the existing tail, preserving elapsed key-up time.
                uint16_t oldBase = 2U * characterDit + characterTiming.gap;
                uint16_t newBase = 2U * normalDit + normalGap;
                if (newBase >= oldBase)
                {
                    tailRemaining += newBase - oldBase;
                }
                else
                {
                    uint16_t reduction = oldBase - newBase;
                    tailRemaining = tailRemaining > reduction ? tailRemaining - reduction : 0;
                }
            }
            characterDit = normalDit;
            characterTiming.gap = normalGap;
        }
    }
    manualTimingFresh = false;
    recovery = 0;
    ManualAllowStart();
    Report();
}

void KeyerPhysicalTick(uint8_t paddles, bool permitted)
{
    // ISR only. Do not run the ordinary computer scheduler during recovery.
    if (!permitted)
    {
        Abort(true);
        ManualStop();
        return;
    }
    if (releaseRequired && !paddles) { releaseRequired = false; }
    if (finishElement)
    {
        if (--remaining == 0)
        {
            finishElement = down = false;
            tailRemaining = 2U * characterDit + characterTiming.gap + 40U * tail;
        }
        return;
    }
    if (tailRemaining) { --tailRemaining; }
    // Wait for foreground publication at the restored, unbuffered speed.
    if (carrierGapPending && manualTimingFresh)
    {
        physicalGap = manualGap;
        carrierGapPending = false;
    }
    if (physicalGap) { --physicalGap; }
    if (ManualActive() || (!releaseRequired && !carrierGapPending && !physicalGap && manualTimingFresh))
    {
        uint8_t requests = initiatingPaddles ? initiatingPaddles : paddles;
        // A remembered request is supplied only on the initial manual tick.
        // Existing automatic PTT is transferred without another lead interval.
        ManualTick(requests, true, (manualEchoHost && eventEnabled) ? mode : (mode & ~0x40), autoPtt, ptt ? 0 : lead, manualPinConfig);
        if (ManualActive())
        {
            initiatingPaddles = 0;
            ptt = latch = tuneSession = false;
            tailRemaining = 0;
        }
    }
    if (!tailRemaining && !initiatingPaddles) { ptt = latch = tuneSession = false; }
    // Provisional recovery anchor: release or final manual key-up, whichever is later.
    if (paddles || ManualDown() || initiatingPaddles || releaseRequired || !manualTimingFresh)
    {
        recovery = 0;
    }
    else
    {
        if (recovery < 65535U) { ++recovery; }
        if (recovery >= (7U + ((manualPinConfig >> 4) & 3)) * manualNominal && !ManualActive())
        {
            physical = breaking = false;
            Report();
        }
    }
}

void KeyerSetPause(bool enabled)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        paused = enabled;
        Report();
    }
}

// Tune is immediate, replaces queued CW, and never uses VLATCH.
// The 100-second safety limit includes PTT lead time.
void KeyerSetTune(bool enabled)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        if (enabled && !txInhibit && !tuning && !breaking && !manualOwner && !manualBreak)
        {
            KeyerAbort();
            tuning = true;
            tuneTicks = 400000UL;
        }
        else if (!enabled && tuning)
        {
            KeyerAbort();
        }
    }
}

static void StartElement()
{
    down = true;
    bool lastDah = pattern & 1;
    remaining = lastDah ? characterTiming.dah : characterTiming.dit;
    if (firstElement)
    {
        remaining += characterTiming.extension;
        firstElement = false;
    }
    pattern >>= 1;
    phase = Phase::Element;
}

// Consume at most one complete buffered control per tick. Never consume
// a printable character early. Parameter entries are published atomically.
static bool ConsumeControl()
{
    if (readIndex == endIndex || breaking || paused)
    {
        return false;
    }
    uint8_t control = buffer[readIndex & 127];
    if (control < 0x1c || control > 0x1f)
    {
        return false;
    }
    ++readIndex;
    if (control == 0x1c || control == 0x1d)
    {
        // An edit may leave a command without its parameter. Discard it.
        bool complete = readIndex != endIndex;
        uint8_t value = complete ? buffer[readIndex++ & 127] : 0;
        if (control == 0x1c && complete)
        {
            // Pending speed occupies two raw bytes; after consumption it
            // counts as one effective pointer position (WK3 NBE3/5/8/15).
            ++origin;
        }
        if (control == 0x1c && value >= minimumSpeed && value <= maximumSpeed)
        {
            bufferedSpeed = value;
            timingDirty = true;
        }
    }
    else if (control == 0x1e)
    {
        RestoreSpeed();
    }
    if (static_cast<uint16_t>(endIndex - readIndex) <= 31)
    {
        xoff = false;
    }
    Report();
    return true;
}

// Prepare only when the next queued item actually needs timing. Current
// character and spacing retain their committed timing. Early consumption
// is intentional: an immediate speed command cancels an already consumed
// override. Future manual CW will commit per element, not per character.
static void PrepareDuringSpacing()
{
    ConsumeControl();
    if (timingDirty && !paused && !breaking && readIndex != endIndex)
    {
        uint8_t next = MorseLookup(buffer[readIndex & 127]);
        if (next > 1)
        {
            EnsureTiming();
        }
    }
}

// Called atomically at the TX command boundary. Clear old work before accepting
// new work. A final character's trailing spacing or PTT hang is not an abort.
void KeyerTxAbort()
{
    bool completedSpacing = phase == Phase::LetterGap ||
        (phase == Phase::EchoGap && (characterEarly || !characterEcho));
    bool interrupted = !physical && (bufferedPtt ||
        (busy && (!completedSpacing || readIndex != endIndex)));
    Abort(false);
    if (interrupted)
    {
        txAbortNotice = true;
    }
    Report();
    if (!ptt || !tailRemaining)
    {
        tailRemaining = 0;
        ptt = latch = tuneSession = false;
    }
    // Old-radio manual recovery must not inhibit work for the new radio.
    manualOwner = false;
    ManualAbort(manualPinConfig);
}

void KeyerTxAbortComplete()
{
    txAbortNotice = false;
    Report();
}

// Service only the old PTT tail, never consume new-radio CW or controls.
void KeyerAbortTick()
{
    if (tailRemaining) { --tailRemaining; }
    if (!ptt || !tailRemaining)
    {
        tailRemaining = 0;
        ptt = latch = tuneSession = false;
    }
    ManualAbortTick();
    Report();
}

void KeyerTick(bool permitted)
{
    if (tuning && tuneTicks && --tuneTicks == 0)
    {
        KeyerAbort();
    }
    if (!permitted)
    {
        return;
    }
    if (tuning && phase == Phase::Idle)
    {
        EnsureTiming();
        characterDit = ditTicks;
        characterTiming.gap = timing.gap;
        bool newPtt = autoPtt && !ptt;
        tuneSession = latch = busy = true;
        ptt = autoPtt;
        Report();
        if (newPtt && lead)
        {
            remaining = 40U * lead;
            phase = Phase::TuneLead;
        }
        else
        {
            down = true;
            phase = Phase::Tune;
        }
        return;
    }
    if (bufferedLead)
    {
        --bufferedLead;
    }
    if (tailRemaining && !down)
    {
        --tailRemaining;
    }
    if (phase == Phase::Timed || phase == Phase::Wait)
    {
        if (--secondTicks)
        {
            return;
        }
        if (--secondsRemaining)
        {
            secondTicks = 4000;
            return;
        }
        if (phase == Phase::Timed)
        {
            // Adjacent nonzero timed commands form one uninterrupted carrier.
            if (!paused && static_cast<uint16_t>(endIndex - readIndex) >= 2 && buffer[readIndex & 127] == 0x19 && buffer[(readIndex + 1) & 127])
            {
                ++readIndex;
                secondsRemaining = buffer[readIndex++ & 127];
                secondTicks = 4000;
                if (static_cast<uint16_t>(endIndex - readIndex) <= 31)
                {
                    xoff = false;
                }
                Report();
                return;
            }
            down = timedDown = false;
            tailRemaining = 2U * characterDit + 40U * tail;
            remaining = 2U * characterDit;
            phase = Phase::LetterGap;
            Report();
            return;
        }
        waiting = false;
        phase = Phase::Idle;
    }
    if (remaining && --remaining)
    {
        if (phase == Phase::EchoGap || phase == Phase::LetterGap || phase == Phase::Space)
        {
            PrepareDuringSpacing();
        }
        return;
    }
    switch (phase)
    {
        case Phase::TimedLead:
            down = timedDown = true;
            secondTicks = 4000;
            phase = Phase::Timed;
            Report();
            return;
        case Phase::TuneLead:
            down = true;
            phase = Phase::Tune;
            return;
        case Phase::Tune:
            return;
        case Phase::Lead:
            if (characterEarly && characterEcho)
            {
                KeyerEvent(character);
            }
            StartElement();
            return;
        case Phase::Element:
            down = false;
            tailRemaining = 2U * characterDit + characterTiming.gap + 40U * tail;
            remaining = characterTiming.gap;
            phase = pattern != 1 ? Phase::Gap : Phase::EchoGap;
            return;
        case Phase::Gap:
            StartElement();
            return;
        case Phase::EchoGap:
            if (!characterEarly && characterEcho)
            {
                KeyerEvent(character);
            }
            if (!characterMerge)
            {
                remaining = 2U * characterDit;
                phase = Phase::LetterGap;
                return;
            }
            break;
        case Phase::Space:
            if (!characterEarly && characterEcho && character != '|')
            {
                KeyerEvent(character);
            }
            break;
        default:
            break;
    }
    phase = Phase::Idle;
    if (ConsumeControl() && readIndex != endIndex && buffer[readIndex & 127] < 32)
    {
        return;
    }
    if (readIndex != endIndex && !breaking && !paused)
    {
        character = buffer[readIndex++ & 127];
        if (static_cast<uint16_t>(endIndex - readIndex) <= 31)
        {
            xoff = false;
        }
        if (character >= 0x18 && character <= 0x1b)
        {
            if (character != 0x1b && readIndex == endIndex)
            {
                // Ignore an orphaned command rather than reading stale data.
                Report();
                return;
            }
            uint8_t value = character == 0x1b || readIndex == endIndex ? 0 : buffer[readIndex++ & 127];
            if (character == 0x1a)
            {
                // A complete timed wait has the same effective pointer
                // adjustment as a buffered speed change (WK3 NBE9).
                ++origin;
            }
            if (static_cast<uint16_t>(endIndex - readIndex) <= 31)
            {
                xoff = false;
            }
            if (character == 0x18)
            {
                if (value && !bufferedPtt && !ptt)
                {
                    bufferedLead = 40U * lead;
                }
                bufferedPtt = value != 0;
                if (!bufferedPtt)
                {
                    bufferedLead = 0;
                }
            }
            else if (character == 0x1b)
            {
                mergePending = true;
            }
            else if (value)
            {
                secondsRemaining = value;
                secondTicks = 4000;
                busy = true;
                if (character == 0x1a)
                {
                    waiting = true;
                    phase = Phase::Wait;
                }
                else
                {
                    EnsureTiming();
                    characterDit = ditTicks;
                    characterTiming.gap = timing.gap;
                    bool newPtt = autoPtt && !ptt && !bufferedPtt;
                    latch = true;
                    tuneSession = false;
                    ptt = autoPtt;
                    remaining = newPtt ? 40U * lead : bufferedLead;
                    if (remaining)
                    {
                        phase = Phase::TimedLead;
                    }
                    else
                    {
                        down = timedDown = true;
                        phase = Phase::Timed;
                    }
                }
            }
            if (phase == Phase::Idle && readIndex == endIndex)
            {
                busy = false;
                if (!tailRemaining)
                {
                    ptt = latch = tuneSession = false;
                }
            }
            Report();
            return;
        }
        pattern = MorseLookup(character);
        if (!pattern || pattern == 1)
        {
            Report();
            return;
        }
        EnsureTiming();
        characterDit = ditTicks;
        characterTiming.dit = timing.dit;
        characterTiming.dah = timing.dah;
        characterTiming.gap = timing.gap;
        characterTiming.extension = timing.extension;
        characterEarly = earlyEcho;
        characterEcho = mode & 4;
        busy = true;
        Report();
        if (pattern >= 0xf0)
        {
            remaining = pattern == 0xf0 ? ((mode & 1) ? 3U : 4U) * characterDit : (pattern & 15) * characterDit / 2;
            if (characterEarly && characterEcho)
            {
                KeyerEvent(character);
            }
            if (latch)
            {
                tailRemaining = remaining + 40U * tail;
            }
            phase = Phase::Space;
            return;
        }
        characterMerge = mergePending;
        mergePending = false;
        bool newPtt = autoPtt && !ptt && !bufferedPtt;
        tuneSession = false;
        firstElement = !latch;
        latch = true;
        ptt = autoPtt;
        remaining = newPtt ? 40U * lead : bufferedLead;
        if (remaining)
        {
            phase = Phase::Lead;
        }
        else
        {
            if (characterEarly && characterEcho)
            {
                KeyerEvent(character);
            }
            StartElement();
        }
        return;
    }
    busy = paused && readIndex != endIndex;
    if (!tailRemaining)
    {
        ptt = latch = tuneSession = false;
    }
    Report();
}
