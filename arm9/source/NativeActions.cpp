#include "NativeActions.h"

#include <nds.h>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include "C64.h"
#include "1541d64.h"
#include "diskmenu.h"
#include "Display.h"
#include "FrontendOverlay.h"
#include "MacroMode.h"
#include "Quit.h"
#include "mainmenu.h"

extern int bDelayLoadPRG, bDelayLoadCRT;
extern u8 bKeyboardShowing;
extern void ShowKeyboard();

namespace frontend {
namespace {

// Match the native menu's one .gss file per cartridge/PRG or drive 8 image.
bool SnapshotPath(const C64 &c64, char (&path)[256])
{
    constexpr char Directory[] = "sav/";
    constexpr auto Prefix = sizeof(Directory) - 1;
    if (bDelayLoadCRT || bDelayLoadPRG || !c64.HasSnapshotMedia()) return false;

    const bool cartridge = CartFilename[0] != '\0';
    const char *name = cartridge ? CartFilename : TheDrivePrefs.DrivePath[0];
    const auto capacity = cartridge ? sizeof(CartFilename) : sizeof(TheDrivePrefs.DrivePath[0]);
    const auto *end = static_cast<const char *>(std::memchr(name, '\0', capacity));
    if (!end) return false;
    const auto length = static_cast<std::size_t>(end - name);
    if (length < 5 || Prefix + length >= sizeof(path) || name[length - 4] != '.' ||
        std::strpbrk(name, "/\\:")) return false;

    std::memcpy(path, Directory, Prefix);
    std::memcpy(path + Prefix, name, length - 3);
    std::memcpy(path + Prefix + length - 3, "gss", 4);
    return true;
}

void Message(const char *title, const char *detail)
{
    const Overlay overlay;
    libmacro::RunDialog(Ui(), title, detail, false);
}

}

libmacro::MenuActions QuickMenuActions(const C64 &c64, bool inNativeMenu)
{
    using libmacro::Action;
    using libmacro::ActionBit;
    constexpr unsigned always = ActionBit(Action::Resume) | ActionBit(Action::Quit);
    constexpr unsigned supported = always | ActionBit(Action::SaveState) | ActionBit(Action::LoadState) |
                                   ActionBit(Action::Reset) | ActionBit(Action::EmulatorMenu);
    // A native submenu can still be editing preferences or choosing media.
    // Keep its ownership and avoid opening the main menu recursively.
    if (inNativeMenu) return {supported, always};

    unsigned available = always | ActionBit(Action::Reset) | ActionBit(Action::EmulatorMenu);
    char path[256];
    if (SnapshotPath(c64, path)) {
        available |= ActionBit(Action::SaveState);
        struct stat info;
        if (stat(path, &info) == 0 && S_ISREG(info.st_mode)) available |= ActionBit(Action::LoadState);
    }
    return {supported, available};
}

bool RunSnapshotAction(C64 &c64, libmacro::Action action)
{
    char path[256];
    if (!SnapshotPath(c64, path)) {
        Message("SNAPSHOT UNAVAILABLE", "NO VALID MEDIA NAME");
        return false;
    }

    if (action == libmacro::Action::SaveState) {
        check_and_make_sav_directory();
        const bool saved = c64.SaveSnapshot(path);
        Message(saved ? "STATE SAVED" : "SAVE STATE FAILED", "");
        return saved;
    }

    switch (c64.LoadSnapshot(path)) {
    case SnapshotLoadResult::Loaded:
        Message("STATE LOADED", "");
        return true;
    case SnapshotLoadResult::Invalid:
        Message("LOAD STATE FAILED", "NO VALID SNAPSHOT FOUND");
        break;
    case SnapshotLoadResult::ResetAfterFailure:
        Message("LOAD STATE FAILED", "C64 RESET AFTER FAILED LOAD");
        break;
    }
    return false;
}

bool ConfirmAndReset(C64 &c64)
{
    {
        const Overlay overlay;
        if (!libmacro::RunDialog(Ui(), "RESET C64?", "REMOVES CARTRIDGE", true,
                                 "A: RESET    B: CANCEL")) return false;
    }
    c64.RemoveCart();
    c64.PatchKernal(TheDrivePrefs.TrueDrive);
    c64.Reset();
    bDelayLoadCRT = bDelayLoadPRG = 0;
    return true;
}

void OpenNativeMainMenu(C64 &c64)
{
    const bool keyboard = bKeyboardShowing;
    const bool moveSubToBottom = macroMode && !(REG_POWERCNT & POWER_SWAP_LCDS);
    const auto brightness = REG_MASTER_BRIGHT_SUB;
    const auto dimLevel = currentBrightness;
    const auto dimTime = dimDampen;
    if (moveSubToBottom) {
        swiWaitForVBlank();
        lcdMainOnTop();
    }
    setBrightness(2, 0);
    MainMenu(&c64);
    if (QuitAccepted()) return;

    while (keysCurrent() & ~KEY_LID) swiWaitForVBlank();
    swiWaitForVBlank();
    ShowKeyboard();
    bKeyboardShowing = keyboard;
    if (moveSubToBottom) lcdMainOnBottom();
    REG_MASTER_BRIGHT_SUB = brightness;
    currentBrightness = dimLevel;
    dimDampen = dimTime;
}

}
