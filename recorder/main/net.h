#pragma once
#include "core.h"
#include "store.h"

void net_init(void);
bool net_ready(void);                  // joined the Wi-Fi and knows the time (needed to check the server is genuine)
verdict_t net_send(const note_t *note);
