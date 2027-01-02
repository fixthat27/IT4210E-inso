#pragma once
#include "InsoLink.h"

#ifdef __cplusplus
extern "C" {
#endif
void feedback_init(void);
/* Called by the sole UART owner. Never waits for peripherals. */
void feedback_game(const uint8_t *payload);
unsigned feedback_clock(uint8_t *frame);
void display_init(void);
void display_state(const InsoGame *game, int grade, int online);
#ifdef __cplusplus
}
#endif
