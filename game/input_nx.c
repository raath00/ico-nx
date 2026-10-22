/* Physical controls and the Switch menu convention live in one place. */
#include "input_nx.h"
#include "input.h"
#include "input_map.h"

void ico_nx_input_init(PadState *pad)
{
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(pad);
}

void ico_nx_input_update(PadState *pad)
{
    static const struct { u64 nx; unsigned ps2; } buttons[] = {
        {HidNpadButton_B, ICO_PAD_CROSS}, {HidNpadButton_A, ICO_PAD_CIRCLE},
        {HidNpadButton_Y, ICO_PAD_SQUARE}, {HidNpadButton_X, ICO_PAD_TRIANGLE},
        {HidNpadButton_Up, ICO_PAD_UP}, {HidNpadButton_Down, ICO_PAD_DOWN},
        {HidNpadButton_Left, ICO_PAD_LEFT}, {HidNpadButton_Right, ICO_PAD_RIGHT},
        {HidNpadButton_L, ICO_PAD_L1}, {HidNpadButton_R, ICO_PAD_R1},
        {HidNpadButton_ZL, ICO_PAD_L2}, {HidNpadButton_ZR, ICO_PAD_R2},
        {HidNpadButton_Plus, ICO_PAD_START}, {HidNpadButton_Minus, ICO_PAD_SELECT},
        {HidNpadButton_StickL, ICO_PAD_L3}, {HidNpadButton_StickR, ICO_PAD_R3}
    };
    padUpdate(pad);
    u64 held = padGetButtons(pad);
    IcoVirtualPad virtual_pad = {0};
    for (unsigned i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++) {
        if (held & buttons[i].nx) {
            virtual_pad.buttons |= buttons[i].ps2;
        }
    }
    ico_nx_pad_menu(&virtual_pad); /* A confirms; B goes back. */
    HidAnalogStickState left = padGetStickPos(pad, 0);
    HidAnalogStickState right = padGetStickPos(pad, 1);
    virtual_pad.lx = (float)left.x / 32767.0f;
    virtual_pad.ly = -(float)left.y / 32767.0f;
    virtual_pad.rx = (float)right.x / 32767.0f;
    virtual_pad.ry = -(float)right.y / 32767.0f;
    ico_input_set_vpad(&virtual_pad);
    ico_input_set_start_sources((held & HidNpadButton_Plus) ? 1u : 0u);
}

int ico_nx_input_exit_held(PadState *pad)
{
    static u64 since;
    const u64 shortcut = HidNpadButton_Minus | HidNpadButton_Plus;
    if ((padGetButtons(pad) & shortcut) != shortcut) {
        since = 0;
        return 0;
    }
    u64 now = armGetSystemTick();
    if (!since) {
        since = now;
    }
    return armTicksToNs(now - since) >= UINT64_C(1500000000);
}
