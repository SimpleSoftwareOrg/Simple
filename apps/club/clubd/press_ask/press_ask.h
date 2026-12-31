#ifndef APPS_CLUB_CLUBD_PRESS_ASK_PRESS_ASK_H
#define APPS_CLUB_CLUBD_PRESS_ASK_PRESS_ASK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/pageserve/pageserve.h"
#include "lib/drv/rootsetup/rootclubpage.h"
#include "lib/view/screenasks/screenasks.h"

enum {
    PRESS_ASK_ARGS_MAX = SCREENASKS_ARGUMENT_MAX,
    PRESS_ASK_READY_MAX = 65536,
    PRESS_ASK_BYTE_DIGITS = 2,
    PRESS_ASK_HEX_BYTES = SCREENASKS_NUMBER_BYTES * PRESS_ASK_BYTE_DIGITS
};

_Static_assert(PRESS_ASK_READY_MAX <= PAGESERVE_TEXT_BYTES, "a press question card fits the HTTP answer buffer");

typedef enum press_ask_tap_status {
    PRESS_ASK_TAP_OPENED = 0,
    PRESS_ASK_TAP_REFUSED
} press_ask_tap_status;

typedef struct press_ask_ready {
    char bytes[PRESS_ASK_READY_MAX];
    uint32_t len;
    uint32_t reserved;
} press_ask_ready;

typedef struct press_ask_number {
    screenasks_number number;
    char hex[PRESS_ASK_HEX_BYTES];
} press_ask_number;

typedef struct press_ask_tap_ask {
    const root_page_ports *ports;
    const pageserve_press *press;
    press_ask_ready *ready;
    const char *words;
} press_ask_tap_ask;

typedef struct press_ask_yes_out {
    screenasks_question held;
} press_ask_yes_out;

void press_ask_reset(void);
void press_ask_ports(const ports_clock_t *mono, const ports_random_t *random);
__attribute__((warn_unused_result)) bool press_ask_open_one(press_ask_number *opened);
__attribute__((warn_unused_result)) press_ask_tap_status press_ask_tap(press_ask_tap_ask *ask);
__attribute__((warn_unused_result)) screenasks_answer press_ask_yes(const pageserve_press *press, press_ask_yes_out *out);
__attribute__((warn_unused_result)) screenasks_answer press_ask_no(const pageserve_press *press);
__attribute__((warn_unused_result)) uint32_t press_ask_action_of(uint16_t family, uint16_t action);

#endif
