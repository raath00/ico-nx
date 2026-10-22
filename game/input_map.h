#pragma once
#include "input.h"

/* Gameplay keeps the PS2 pad's physical positions: Switch B is Cross,
 * A is Circle, X is Triangle. Menus use Switch A to confirm and B to go
 * back (PAL's Triangle), through the existing independent menu word. */
static inline void ico_nx_pad_menu(IcoVirtualPad *v)
{
    unsigned faces = ICO_PAD_CROSS | ICO_PAD_CIRCLE | ICO_PAD_TRIANGLE;
    v->menu_buttons = v->buttons & ~faces;
    if (v->buttons & ICO_PAD_CIRCLE) v->menu_buttons |= ICO_PAD_CROSS;
    if (v->buttons & ICO_PAD_CROSS) v->menu_buttons |= ICO_PAD_TRIANGLE;
    if (v->buttons & ICO_PAD_TRIANGLE) v->menu_buttons |= ICO_PAD_CIRCLE;
}
