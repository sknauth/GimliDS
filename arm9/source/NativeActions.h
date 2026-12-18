#ifndef GIMLIDS_NATIVE_ACTIONS_H
#define GIMLIDS_NATIVE_ACTIONS_H

#include <libmacro/menu.h>

class C64;

namespace frontend {

libmacro::MenuActions QuickMenuActions(const C64 &c64, bool inNativeMenu);
bool RunSnapshotAction(C64 &c64, libmacro::Action action);
bool ConfirmAndReset(C64 &c64);
void OpenNativeMainMenu(C64 &c64);

}

#endif
