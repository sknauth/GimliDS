#include "MacroMode.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

bool macroMode = false;
bool confirmQuit = false;

namespace {
enum class Setting { Unset, Off, On };

struct SettingValue {
    Setting value = Setting::Unset;
    bool seen = false;

    void Read(const char *text, bool truncated, bool global)
    {
        // A repeated key is ambiguous regardless of the order of its values.
        if (truncated || seen) value = Setting::Unset;
        else if (strcmp(text, global ? "on" : "1") == 0) value = Setting::On;
        else if (strcmp(text, global ? "off" : "0") == 0) value = Setting::Off;
        seen = true;
    }
};

struct Settings {
    Setting macroMode = Setting::Unset;
    Setting confirmQuit = Setting::Unset;
};

char *Trim(char *text)
{
    while (isspace(static_cast<unsigned char>(*text))) ++text;
    char *end = text + strlen(text);
    while (end > text && isspace(static_cast<unsigned char>(end[-1]))) --end;
    *end = '\0';
    return text;
}

Settings ReadSettings(const char *path, bool global)
{
    FILE *file = fopen(path, "r");
    if (!file) return {};

    const char *section = global ? "[global]" : "[SRLOADER]";
    const char *key = global ? "macro_mode" : "MACRO_MODE";
    bool inSettings = false;
    bool inMeta = false;
    bool versionSeen = false;
    bool validVersion = false;
    SettingValue macro;
    SettingValue quit;

    char line[512];
    bool firstLine = true;
    while (fgets(line, sizeof(line), file))
    {
        const bool truncated = !strchr(line, '\n') && !feof(file);
        if (truncated)
        {
            // Discard the tail so it cannot be interpreted as a new line.
            int ch;
            do { ch = fgetc(file); } while (ch != '\n' && ch != EOF);
        }

        char *text = line;
        if (firstLine && strncmp(text, "\xef\xbb\xbf", 3) == 0) text += 3;
        firstLine = false;

        text[strcspn(text, ";#")] = '\0';
        text = Trim(text);
        if (*text == '[')
        {
            inSettings = !truncated && strcmp(text, section) == 0;
            inMeta = !truncated && global && strcmp(text, "[meta]") == 0;
            continue;
        }

        char *equals = strchr(text, '=');
        if (!equals) continue;
        *equals = '\0';
        const char *name = Trim(text);
        const char *value = Trim(equals + 1);
        if (inMeta && strcmp(name, "format_version") == 0)
        {
            validVersion = !truncated && !versionSeen && strcmp(value, "1") == 0;
            versionSeen = true;
        }
        else if (inSettings)
        {
            if (strcmp(name, key) == 0) macro.Read(value, truncated, global);
            if (global && strcmp(name, "confirm_quit") == 0) quit.Read(value, truncated, true);
        }
    }

    const bool valid = !ferror(file) && (!global || validVersion);
    fclose(file);
    if (!valid) return {};
    return {macro.value, quit.value};
}
}

void LoadMacroMode()
{
    // Resolve both files on libfat's active device before GimliDS changes directory.
    Settings settings = ReadSettings("/_nds/libmacro/settings.ini", true);
    if (settings.macroMode == Setting::Unset)
        settings.macroMode = ReadSettings("/_nds/TWiLightMenu/settings.ini", false).macroMode;

    macroMode = settings.macroMode == Setting::On;
    confirmQuit = settings.confirmQuit == Setting::On;
}
