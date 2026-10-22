#ifndef ICONX_INPUT_NX_H
#define ICONX_INPUT_NX_H
#include <switch.h>
void ico_nx_input_init(PadState *pad);
void ico_nx_input_update(PadState *pad);
int ico_nx_input_exit_held(PadState *pad);
#endif
