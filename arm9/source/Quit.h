#ifndef GIMLIDS_QUIT_H
#define GIMLIDS_QUIT_H

#include <nds/ndstypes.h>

class C64;

void SampleQuitShortcut();
u32 ReadQuitFilteredKeys(u32 held);
u32 ReadMenuKeys(bool inNativeMenu = true);
void RequestQuit(C64 &c64);
void OpenQuickMenu(C64 &c64, bool inNativeMenu = false);
bool QuitAccepted();

#endif
