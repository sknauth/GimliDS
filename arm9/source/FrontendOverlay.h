#ifndef GIMLIDS_FRONTEND_OVERLAY_H
#define GIMLIDS_FRONTEND_OVERLAY_H

#include <libmacro/menu.h>

namespace frontend {

class Overlay {
public:
    Overlay();
    ~Overlay();
    Overlay(const Overlay &) = delete;
    Overlay &operator=(const Overlay &) = delete;
};

const libmacro::MenuUi &Ui();
bool Visible();

}

#endif
