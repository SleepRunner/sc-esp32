// The network side of the device: Wi-Fi and the game session, in a task of its own.
#pragma once
#include "sc_session.h"
#include "sc_settings.h"

// settings must stay valid for the life of the program.
void sc_link_start(const sc_settings_t *settings);
// Copies the newest view; returns false when nothing new came since the last call.
bool sc_link_poll(sc_session_view_t *out);
// Tries again after a rejected passphrase.
void sc_link_retry(void);
