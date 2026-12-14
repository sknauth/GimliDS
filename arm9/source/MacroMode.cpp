#include "MacroMode.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

bool macroMode = false;

namespace {
enum class MacroSetting { Unset, Off, On };

char *Trim(char *text)
{
    while (isspace(static_cast<unsigned char>(*text))) ++text;
    char *end = text + strlen(text);
    while (end > text && isspace(static_cast<unsigned char>(end[-1]))) --end;
    *end = '\0';
    return text;
}

MacroSetting ReadMacroSetting(const char *path, bool global)
{
    FILE *file = fopen(path, "r");
    if (!file) return MacroSetting::Unset;

    const char *section = global ? "[global]" : "[SRLOADER]";
    const char *key = global ? "macro_mode" : "MACRO_MODE";
    bool inSettings = false;
    bool inMeta = false;
    bool versionSeen = false;
    bool validVersion = false;
    bool settingSeen = false;
    MacroSetting setting = MacroSetting::Unset;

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
        else if (inSettings && strcmp(name, key) == 0)
        {
            // A repeated key is ambiguous regardless of the order of its values.
            if (truncated || settingSeen) setting = MacroSetting::Unset;
            else if (strcmp(value, global ? "on" : "1") == 0) setting = MacroSetting::On;
            else if (strcmp(value, global ? "off" : "0") == 0) setting = MacroSetting::Off;
            settingSeen = true;
        }
    }

    if (ferror(file) || (global && !validVersion)) setting = MacroSetting::Unset;
    fclose(file);
    return setting;
}
}

void LoadMacroMode()
{
    // Resolve both files on libfat's active device before GimliDS changes directory.
    MacroSetting setting = ReadMacroSetting("/_nds/libmacro/settings.ini", true);
    if (setting == MacroSetting::Unset)
        setting = ReadMacroSetting("/_nds/TWiLightMenu/settings.ini", false);

    macroMode = setting == MacroSetting::On;
}
