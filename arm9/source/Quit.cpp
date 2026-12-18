#include "Quit.h"

#include <nds.h>
#include "sysdeps.h"
#include "C64.h"
#include "Cartridge.h"
#include "Display.h"
#include "IEC.h"
#include "1541gcr.h"
#include "main.h"
#include "MacroMode.h"
#include <libmacro/quit.h>

extern C64 *gTheC64;
extern int bg1b;

namespace {
// GimliDS extends VBlank to about 50 Hz. Count 101 full intervals after the first sample.
libmacro::Quit quit(KEY_L | KEY_R | KEY_DOWN | KEY_B, KEY_LID, 101);

void WaitForRelease()
{
    while (keysCurrent() & ~KEY_LID) {
        dimDampen = 0;
        swiWaitForVBlank();
    }
}

constexpr int DialogWidth = 32;

void PrintDialogLine(int row, int highlight, const char *text)
{
    char line[DialogWidth + 1];
    int i = 0;
    for (; i < DialogWidth && text[i]; ++i) line[i] = text[i];
    for (; i < DialogWidth; ++i) line[i] = ' ';
    line[DialogWidth] = '\0';
    DSPrint(0, row, highlight, line);
}

bool ShowQuitMessage(const char *title, const char *detail, bool confirmation)
{
    constexpr int Row = 10;
    constexpr int Tiles = DialogWidth * 3;
    u16 saved[Tiles];
    u16 *map = bgGetMapPtr(bg1b) + Row * DialogWidth;
    const bool routeSubToBottom = macroMode && !(REG_POWERCNT & POWER_SWAP_LCDS);
    const auto oldBrightness = currentBrightness;
    const auto oldDampen = dimDampen;

    swiWaitForVBlank();
    for (int i = 0; i < Tiles; ++i) saved[i] = map[i];
    currentBrightness = 0;
    dimDampen = 0;
    setBrightness(2, 0);
    if (routeSubToBottom) lcdMainOnTop();

    PrintDialogLine(Row, 2, title);
    PrintDialogLine(Row + 1, 0, detail);
    PrintDialogLine(Row + 2, 0, confirmation ? "     A: QUIT     B: CANCEL" : "     A OR B: RETURN");

    WaitForRelease();
    u32 buttons;
    do {
        dimDampen = 0;
        swiWaitForVBlank();
        buttons = keysCurrent() & (KEY_A | KEY_B);
    } while (!buttons);
    WaitForRelease();

    swiWaitForVBlank();
    for (int i = 0; i < Tiles; ++i) map[i] = saved[i];
    currentBrightness = oldBrightness;
    dimDampen = oldDampen;
    setBrightness(2, oldBrightness);
    if (routeSubToBottom) lcdMainOnBottom();
    return buttons == KEY_A;
}

const char *FlushPendingWrites(C64 &c64)
{
    if (!c64.TheCart->FlushPendingWrites()) return "CARTRIDGE SAVE FAILED";
    switch (c64.TheIEC->FlushPendingWrites()) {
    case DiskQuitStatus::Busy: return "CLOSE OPEN C64 DISK FILES";
    case DiskQuitStatus::WriteFailed: return "DISK IMAGE WRITE FAILED";
    case DiskQuitStatus::Ready: break;
    }
    switch (c64.TheJob1541->FlushPendingWrites()) {
    case DiskQuitStatus::Busy: return "WAIT FOR TRUE DRIVE TO IDLE";
    case DiskQuitStatus::WriteFailed: return "TRUE DRIVE DISK WRITE FAILED";
    case DiskQuitStatus::Ready: return nullptr;
    }
    return "UNKNOWN TRUE DRIVE STATUS";
}
}

// Called only by the existing display IRQ. All UI and I/O run in the foreground.
void SampleQuitShortcut()
{
    quit.Sample(keysCurrent());
}

__attribute__ ((cold, noinline)) void RequestQuit(C64 &c64)
{
    quit.Request(confirmQuit, {
        &c64,
        [](void *context) { return static_cast<C64 *>(context)->IsPaused(); },
        [](void *context, bool paused) {
            auto &machine = *static_cast<C64 *>(context);
            if (paused) machine.Pause();
            else machine.Resume();
        },
        [] { return ShowQuitMessage("          QUIT GIMLIDS?", "", true); },
        [](void *context) { return FlushPendingWrites(*static_cast<C64 *>(context)); },
        [](const char *error) { ShowQuitMessage("          QUIT STOPPED", error, false); },
    });
}

bool QuitAccepted()
{
    return quit.Accepted();
}

u32 ReadQuitFilteredKeys(u32 held)
{
    if (quit.Pending()) {
        RequestQuit(*gTheC64);
        return 0;
    }

    return quit.Filter(held);
}

u32 ReadMenuKeys()
{
    return ReadQuitFilteredKeys(keysCurrent());
}
