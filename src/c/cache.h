#pragma once
#include "app.h"

// The last list received, saved on the watch so it shows instantly at launch, and the ids of
// items ticked off right before the app was closed (sent at the next launch).

void cache_load_list(void);
void cache_save_list(void);

void cache_save_pending_ticks(void);
// Fills ids with the pending ticks and clears them. Returns the count.
int cache_take_pending_ticks(int32_t *ids, int max);
