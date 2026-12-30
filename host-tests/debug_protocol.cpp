// Protocol-only tests; no AVR watchdog timing claims.
#include "BuildConfig.h"
#include "Watchdog.h"
#include "OTRSP.h"
#include "Keyer.h"
#include "ManualKeyer.h"
#include "KeyerProtocol.h"
#include "RadioControl.h"
#include <cassert>
#include <cstdio>
#include <deque>
#include <string>
#include <avr/io.h>
uint8_t PORTB, PORTD, DDRB, DDRD, PINB = 255;
#if ENABLE_DEBUG
volatile uint8_t debugValue;
#endif
bool SpeedPotReport(uint8_t&) { return false; }
static std::deque<uint8_t> rx;
static std::string response;
bool SerialRead(uint8_t& v) { if (rx.empty()) { return false; } v=rx.front(); rx.pop_front(); return true; }
bool SerialFault() { return false; }
static bool uartIdle = true;
bool SerialOutputIdle() { return uartIdle; }
bool SerialWriteLine(const char* v) { response=v; return true; }
static std::string command(const char* text)
{
    response.clear(); while (*text) { rx.push_back(*text++); } rx.push_back(13);
    for (int i=0;i<100;++i) { OtrspService(); }
    return response;
}
int main()
{
    KeyerInitialize(); RadioInitialize();
    assert(command("?FW")=="0.9-dev20");
    assert(command("?VPOT") == "?VPOT");
    assert(command("?VAPI") == "VAPI1");
    assert(command("?VCAP") == (ENABLE_SPEED_POT ? "VCAP00000001" : "VCAP00000000"));
    assert(command("VAPI2").empty());
    assert(command("VCAPFFFFFFFF").empty());
    assert(command("?VAPI") == "VAPI1");
    assert(command("?VCAP") == (ENABLE_SPEED_POT ? "VCAP00000001" : "VCAP00000000"));
    for (auto s : {"VPOT", "VPOT0", "VPOT1", "VBOOTLOAD"}) { assert(command(s).empty()); }
    assert(command("?VBOOTLOAD")=="?VBOOTLOAD");
#if ENABLE_DEBUG
    assert(command("?VDBG")=="VDBG0");
    assert(command("VDBG255").empty()); assert(command("?VDBG")=="VDBG255");
    for (auto s : {"VDBG", "VDBG256", "VDBG-1", "VDBG+1", "VDBG1X", "VDBG99999999999"})
    { assert(command(s).empty()); assert(command("?VDBG")=="VDBG255"); }
    assert(command("VDBG0").empty()); assert(command("?VDBG")=="VDBG0");
    for (auto s : {"1", "2", "3", "255", "0"})
    {
        assert(command((std::string("VDBG") + s).c_str()).empty());
        assert(command("?VDBG") == std::string("VDBG") + s);
        assert(command("?FW") == "0.9-dev20");
    }
#else
    assert(command("VDBG1").empty()); assert(command("?VDBG")=="?VDBG");
#endif
    assert(command("?VECHO") == "VECHO0");
    assert(command("VECHO1").empty());
    assert(command("?VECHO") == "VECHO1");
    assert(command("VECHO0").empty());
    assert(command("?VECHO") == "VECHO0");
    assert(command("EKT1").empty());
    assert(command("KT07").empty()); // No host session.
    assert(command("KT0002") == "$KT0A");
    assert(command("KT07") == "$KT80");
    command("KT0003");
    assert(command("KT07").empty());
    assert(command("?VPROFILE")=="VPROFILE2");
    assert(command("?VPSTART")=="VPSTART2");
    assert(command("VPROFILE4").empty());
    assert(command("?VPROFILE")=="VPROFILE4");
    assert(command("?VPSTART")=="VPSTART2");
    assert(command("?VMP10")=="VMP1021");
    assert(command("?VMP11")=="VMP1142");
    assert(command("?VMP52")=="VMP5240");
    assert(command("?VMP53")=="VMP5344");
    assert(command("VPSAVE").empty());
    assert(command("?VPSTART")=="VPSTART4");
    assert(command("VPROFILE6").empty());
    assert(command("?VPROFILE")=="VPROFILE6");
    assert(command("?VPSTART")=="VPSTART4");
    assert(command("VMP0060").empty());
    assert(command("?VMP00")=="VMP0060");
    assert(command("VMSAVE1").empty());
    assert(command("?VMP0100")=="VMP010060");
    assert(command("?VPSTART")=="VPSTART4");
    assert(command("VPROFILE1").empty());
    assert(command("?VMP00")=="VMP0060");
    assert(command("VWEIGHT55").empty());
    assert(command("VSAVE").empty());
    assert(command("?VPSTART")=="VPSTART1");
    assert(command("VWEIGHT60").empty());
    assert(command("VRESTORE").empty());
    assert(command("?VWEIGHT")=="VWEIGHT60"); // Restore requires radio idle; this fixture has not ticked hardware.
    assert(command("VWKCFG0").empty());
    assert(command("?VWKCFG")=="VWKCFG0");
    // In the RAM configuration fixture, restore a previously saved VECHO1,
    // then verify factory reset chooses VECHO0.
    for (int i = 0; i < 100; ++i)
    {
        RadioTick();
        KeyerManualService();
    }
    assert(command("VECHO1").empty());
    assert(command("VSAVE").empty());
    assert(command("VECHO0").empty());
    assert(command("VPROFILE4").empty());
    assert(command("VRESTORE").empty());
    assert(command("?VECHO") == "VECHO1");
    assert(command("?VPROFILE") == "VPROFILE1");
    assert(command("VRESET") == "VRESET");
    assert(command("?VECHO") == "VECHO0");
    assert(command("?VPROFILE") == "VPROFILE2");
    assert(command("?VPSTART") == "VPSTART2");
    assert(command("?VLEAD") == "VLEAD2");
    // The report is independent of the stored VSPEED and is opt-in.
    KeyerOperatorApply();
    assert(command("?EVWPM")=="EVWPM0");
#if ENABLE_SPEED_POT
    KeyerPotSample(0);
    assert(command("?VWPM")=="VWPM05P");
#else
    assert(command("?VWPM")=="VWPM20M");
#endif
    assert(command("VSPEED30").empty());
    assert(command("?VSPEED")=="VSPEED30");
#if ENABLE_SPEED_POT
    assert(command("?VWPM")=="VWPM05P");
#else
    assert(command("?VWPM")=="VWPM30M");
#endif
    uartIdle = false;
    assert(command("EVWPM1").empty());
    assert(command("?EVWPM")=="EVWPM1");
    uartIdle = true;
    response.clear();
    for (int i=0; i<100; ++i) { OtrspService(); }
    assert(response == (ENABLE_SPEED_POT ? "$VWPM05P" : "$VWPM30M"));
    assert(command("?EVWPM")=="EVWPM1");
    assert(command("KT0002").find("VWPM30L") != std::string::npos);
    assert(command("?VWPM")=="VWPM30L");
    assert(command("KT021E").empty()); // No change.
    assert(command("KT0219")=="$VWPM25L");
    assert(command("KT0200")== (ENABLE_SPEED_POT ? "$VWPM05P" : "$VWPM05L"));
    command("KT0003");
    assert(command("?VWPM")== (ENABLE_SPEED_POT ? "VWPM05P" : "VWPM30M"));
    // Changes while transmitting are coalesced; query still works.
    assert(command("X1").empty());
    assert(command("VSPEED35").empty());
#if ENABLE_SPEED_POT
    for (int i=0; i<40; ++i) { KeyerPotSample(1023); }
    assert(command("?VWPM")=="VWPM99P");
#else
    assert(command("?VWPM")=="VWPM35M");
#endif
    assert(command("X0")== (ENABLE_SPEED_POT ? "$VWPM99P" : "$VWPM35M"));
    assert(command("EVWPM0").empty());
    assert(command("VSPEED40").empty());
    assert(command("?EVWPM")=="EVWPM0");
    // WinKey range is independent of timing-override policy and operator RAM.
    assert(command("VWKCFG0").empty());
    assert(command("VMINSPD5").empty());
    assert(command("VSPDRNG94").empty());
    assert(command("VSPEED30").empty());
    assert(command("KT0002")=="$KT0A");
    assert(command("KT050A1EFF").empty());
    assert(command("KT0228").empty());
    assert(command("?VWPM")=="VWPM40L");
    assert(command("KT0229").empty());
    assert(command("?VWPM")=="VWPM40L");
    assert(command("KT0200").empty());
    assert(command("KT07")== (ENABLE_SPEED_POT ? "$KT9E" : "$KT80"));
    assert(command("?VWPM")== (ENABLE_SPEED_POT ? "VWPM40P" : "VWPM10L"));
    assert(command("?VMINSPD")=="VMINSPD5");
    assert(command("?VSPDRNG")=="VSPDRNG94");
    command("KT0003");
    assert(command("?VWPM")== (ENABLE_SPEED_POT ? "VWPM99P" : "VWPM30M"));
    // During a long computer mark, normal-speed changes must report
    // without waiting for a PTT-idle period. The committed mark is unchanged.
    assert(command("KT0002") == "$KT0A");
    assert(command("KT0214").empty());
    assert(command("KT0E04").empty());
    assert(command("VLEAD0").empty());
    assert(command("VWEIGHT50").empty());
    assert(command("VRATIO50").empty());
    assert(command("VECHO0").empty());
    assert(command("EVWPM1") == "$VWPM20L");
    assert(command("KT54").empty());
    KeyerTick(true);
    assert(KeyerDown());
    assert(KeyerSpeedReportWindow() == false); // C4 still queued.
    response.clear();
    for (int i = 0; i < 100; ++i) { OtrspService(); }
    assert(response == "$KTC4");
    assert(KeyerSpeedReportWindow());
    uartIdle = false;
    assert(command("KT0228").empty());
    uartIdle = true;
    response.clear();
    for (int i = 0; i < 100; ++i) { OtrspService(); }
    assert(response == "$VWPM40L");
    for (int i = 0; i < 710; ++i) { KeyerTick(true); }
    assert(KeyerDown());
    assert(!KeyerSpeedReportWindow()); // Too close to an element boundary.
    assert(command("KT021E").empty());
    for (int i = 0; i < 9; ++i) { KeyerTick(true); }
    assert(KeyerDown());
    KeyerTick(true);
    assert(!KeyerDown()); // Original 20-WPM dah = 720 ticks.
    response.clear();
    for (int i = 0; i < 100; ++i) { OtrspService(); }
    assert(response.empty()); // Do not send a speed line in the late-echo gap.
    for (int i = 0; i < 240; ++i) { KeyerTick(true); }
    response.clear();
    OtrspService();
    uartIdle = false;
    OtrspService();
    assert(response == "$KT54"); // Echo has priority.
    uartIdle = true;
    response.clear();
    for (int i = 0; i < 100; ++i) { OtrspService(); }
    assert(response == "$VWPM30L"); // Safe window in trailing spacing.
    assert(command("EVWPM0").empty());
    // At 99 WPM a normal dit is 48 ticks. Verify that a pending
    // report can fit, and that fewer than 24 ticks prevents staging.
    command("KT0A");
    for (int i = 0; i < 1000; ++i) { KeyerTick(true); }
    command("KT0263");
    assert(command("?VWPM") == "VWPM99L");
    assert(command("EVWPM1") == "$VWPM99L");
    assert(command("KT45").empty());
    KeyerTick(true);
    assert(KeyerDown());
    response.clear();
    for (int i = 0; i < 100; ++i) { OtrspService(); }
    assert(response == "$KTC4");
    assert(KeyerSpeedReportWindow());
    for (int i = 0; i < 24; ++i) { KeyerTick(true); }
    assert(KeyerDown() && KeyerSpeedReportWindow()); // 24 ticks remain.
    assert(command("KT0262") == "$VWPM98L");
    KeyerTick(true);
    assert(KeyerDown() && !KeyerSpeedReportWindow()); // 23 remain.
    assert(command("KT0261").empty());
    for (int i = 0; i < 22; ++i) { KeyerTick(true); }
    assert(KeyerDown());
    KeyerTick(true);
    assert(!KeyerDown()); // Original 99-WPM dit is still 48 ticks.
    response.clear();
    for (int i = 0; i < 100; ++i) { OtrspService(); }
    assert(response.empty()); // Late-echo gap is excluded.
    for (int i = 0; i < 48; ++i) { KeyerTick(true); }
    response.clear();
    OtrspService();
    uartIdle = false;
    OtrspService();
    assert(response == "$KT45");
    uartIdle = true;
    response.clear();
    for (int i = 0; i < 100; ++i) { OtrspService(); }
    assert(response == "$VWPM97L");
    // Ordinary manual keying must not starve operating-speed events.
    command("EVWPM0");
    command("KT0003");
    for (int i = 0; i < 2000; ++i) { KeyerTick(true); OtrspService(); }
#if !ENABLE_SPEED_POT
    command("VSPEED20");
    KeyerManualService();
    assert(command("EVWPM1") == "$VWPM20M");
    ManualAllowStart();
    KeyerManualTick(1, true);
    assert(ManualDown() && KeyerSpeedReportWindow());
    assert(command("VSPEED40") == "$VWPM40M");
    KeyerManualService();
    for (int i = 0; i < 217; ++i) { KeyerManualTick(1, true); }
    assert(ManualDown() && !KeyerSpeedReportWindow());
    assert(command("VSPEED50").empty());
    assert(command("VSPEED60").empty());
    KeyerManualService();
    for (int i = 0; i < 23; ++i) { KeyerManualTick(1, true); }
    assert(!ManualDown() && KeyerSpeedReportWindow());
    response.clear();
    for (int i = 0; i < 100; ++i) { OtrspService(); }
    assert(response == "$VWPM60M");
    for (int i = 0; i < 240; ++i) { KeyerManualTick(1, true); }
    assert(ManualDown());
    assert(command("VSPEED99") == "$VWPM99M");
    KeyerManualService();
    for (int i = 0; i < 160; ++i) { KeyerManualTick(1, true); }
    assert(ManualDown() && KeyerSpeedReportWindow());
    for (int i = 0; i < 24; ++i) { KeyerManualTick(1, true); }
    assert(KeyerSpeedReportWindow());
    KeyerManualTick(1, true);
    assert(!KeyerSpeedReportWindow());
    assert(command("VSPEED98").empty());
    for (int i = 0; i < 23; ++i) { KeyerManualTick(1, true); }
    assert(!ManualDown() && KeyerSpeedReportWindow());
    response.clear();
    for (int i = 0; i < 100; ++i) { OtrspService(); }
    assert(response == "$VWPM98M");
#endif
    // The new host BREAKIN flag is not a computer takeover: ordinary
    // manual speed telemetry must still work with a WinKey host open.
    command("EVWPM0");
    for (int i = 0; i < 20000; ++i) { KeyerManualTick(0, true); }
    command("KT0002");
    command("KT0214");
    KeyerManualService();
    assert(command("EVWPM1") == "$VWPM20L");
    ManualAllowStart();
    KeyerManualTick(1, true);
    assert(ManualDown() && KeyerStatus() == 0xc6 && !KeyerSpeedReportWindow());
    response.clear();
    for (int i = 0; i < 100; ++i) { OtrspService(); }
    assert(response == "$KTC6" && KeyerSpeedReportWindow());
    assert(command("KT0228") == "$VWPM40L");
    assert(command("KT0A") == "$KTC2");
    assert(ManualDown() && KeyerSpeedReportWindow());
    assert(command("KT023C") == "$VWPM60L");
    assert(command("KT54455354").empty());
    for (int i = 0; i < 20000; ++i) { KeyerManualTick(0, true); }
    response.clear();
    for (int i = 0; i < 100; ++i) { OtrspService(); }
    assert(response == "$KTC0" && !KeyerBusy());
    printf("capability/debug protocol PASS (pot=%d debug=%d)\n", ENABLE_SPEED_POT, ENABLE_DEBUG);
}
