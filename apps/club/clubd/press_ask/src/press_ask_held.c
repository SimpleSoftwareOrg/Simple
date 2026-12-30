#include "apps/club/clubd/press_ask/press_ask_desk.h"

static press_ask_desk held_desk;

void press_ask_reset(void) {
    press_ask_desk_clear(&held_desk);
}

void press_ask_ports(const ports_clock_t *mono, const ports_random_t *random) {
    press_ask_desk_ports(&held_desk, mono, random);
}

bool press_ask_open_one(press_ask_number *opened) {
    return press_ask_desk_open_one(&held_desk, opened);
}

press_ask_tap_status press_ask_tap(press_ask_tap_ask *ask) {
    return press_ask_desk_tap(&held_desk, ask);
}

screenasks_answer press_ask_yes(const pageserve_press *press, press_ask_yes_out *out) {
    return press_ask_desk_yes(&held_desk, press, out);
}

screenasks_answer press_ask_no(const pageserve_press *press) {
    return press_ask_desk_no(&held_desk, press);
}
