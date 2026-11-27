#pragma once

#include "app_select.h"

void app_init(void);
void app_loop(void);

// What the launcher selected and why (for a debugger or future status reporting).
const app_selection_t *app_selection(void);
