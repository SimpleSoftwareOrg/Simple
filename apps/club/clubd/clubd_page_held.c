#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/press/clubd_press_desk.h"

static clubd_press_desk *held_desk(void) {
    return clubd_blocks_page.presses.context;
}

bool clubd_page_press_on(clubd_press_family family) {
    return clubd_press_desk_on(held_desk(), family);
}

void clubd_press_ports(const ports_clock_t *mono, const ports_random_t *random) {
    clubd_press_desk_ports(held_desk(), mono, random);
}

bool clubd_press_begin(void *context, const pageserve_press *press) {
    (void)context;
    return clubd_press_desk_begin(held_desk(), press);
}

pageserve_step clubd_press_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer) {
    (void)context;
    return clubd_press_desk_step(held_desk(), handle, answer);
}

void clubd_press_drop(void *context, const pageserve_press_handle *handle) {
    (void)context;
    clubd_press_desk_drop(held_desk(), handle);
}
