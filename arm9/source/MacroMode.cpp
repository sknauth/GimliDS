#include "MacroMode.h"

#include <libmacro/settings.h>

bool macroMode = false;
bool confirmQuit = false;

void LoadMacroMode()
{
    // Resolve both files on libfat's active device before GimliDS changes directory.
    const auto preferences = libmacro::LoadPreferences();
    macroMode = preferences.macroMode;
    confirmQuit = preferences.confirmQuit;
}
