#include "Quit.h"

#include <nds.h>
#include "sysdeps.h"
#include "C64.h"
#include "Cartridge.h"
#include "FrontendOverlay.h"
#include "IEC.h"
#include "1541gcr.h"
#include "MacroMode.h"
#include "NativeActions.h"
#include <libmacro/hotkeys.h>
#include <libmacro/quit.h>

extern C64 *gTheC64;

namespace {
// GimliDS extends VBlank to about 50 Hz. Count 101 full intervals after the first sample.
libmacro::Quit quit(libmacro::key::Quit, libmacro::key::Lid, 101);
u32 previousFrontendKeys = 0;

bool ShowQuitMessage(const char *title, const char *detail, bool confirmation)
{
    const frontend::Overlay overlay;
    return libmacro::RunDialog(frontend::Ui(), title, detail, confirmation);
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
    quit.Sample(frontend::Visible() ? 0 : keysCurrent());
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
        [] { return ShowQuitMessage("QUIT GIMLIDS?", "", true); },
        [](void *context) { return FlushPendingWrites(*static_cast<C64 *>(context)); },
        [](const char *error) { ShowQuitMessage("QUIT STOPPED", error, false); },
    });
}

bool QuitAccepted()
{
    return quit.Accepted();
}

u32 ReadQuitFilteredKeys(u32 held)
{
    previousFrontendKeys = held;
    if (quit.Pending()) {
        RequestQuit(*gTheC64);
        return 0;
    }

    return quit.Filter(held);
}

u32 ReadMenuKeys(bool inNativeMenu)
{
    const u32 held = keysCurrent();
    const u32 pressed = held & ~previousFrontendKeys;
    const u32 keys = ReadQuitFilteredKeys(held);
    if (libmacro::key::QuickMenuPressed(keys, pressed)) {
        OpenQuickMenu(*gTheC64, inNativeMenu);
        previousFrontendKeys = 0;
        return 0;
    }
    return keys;
}

// Called from the guest input boundary before native keyboard or joystick dispatch.
__attribute__ ((cold, noinline)) void OpenQuickMenu(C64 &c64, bool inNativeMenu)
{
    using libmacro::Action;
    const bool restoreRunning = !c64.IsPaused();
    if (restoreRunning) c64.Pause();
    auto selected = Action::Resume;
    bool finished = false;
    do {
        const auto actions = frontend::QuickMenuActions(c64, inNativeMenu);
        {
            const frontend::Overlay overlay;
            selected = libmacro::RunQuickMenu(frontend::Ui(), actions, selected);
        }
        switch (selected) {
        case Action::Resume:
            finished = true;
            break;
        case Action::Quit:
            RequestQuit(c64);
            break;
        case Action::SaveState:
        case Action::LoadState:
            finished = frontend::RunSnapshotAction(c64, selected);
            break;
        case Action::Reset:
            finished = frontend::ConfirmAndReset(c64);
            break;
        case Action::EmulatorMenu:
            frontend::OpenNativeMainMenu(c64);
            finished = true;
            break;
        }
    } while (!finished && !QuitAccepted());

    if (!QuitAccepted() && restoreRunning) c64.Resume();
}
