#pragma once
#include <stddef.h>
int ico_nx_game_boot(const char *archive, const char *ini_path, char *why, size_t why_size);
void ico_nx_game_stop(void);
