#include "apps/club/clubd/tests/look_kit.h"

#include <string.h>

#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "lib/drv/pageserve/pageserve.h"

typedef struct look_kit_one {
    core_buf_t lines;
    pageserve_step step;
    uint32_t steps;
    char bytes[PAGE_KIT_REPLY_BYTES];
} look_kit_one;

static look_kit_one look_kit_seats[LOOK_KIT_SEATS];

bool clubd_look_kit_begin(uint32_t seat, const char *address, uint32_t person) {
    static const char *const emails[] = {"", "caller01@example.org", "caller02@example.org"};
    const pageserve_asks *asks = &clubd_blocks_page.asks;
    look_kit_one *one = &look_kit_seats[seat];
    pageserve_ask ask = {.address = core_str_from_cstr(address), .email = core_str_from_cstr(emails[person]),
                         .person = {.number = person, .standing = PAGESERVE_KNOWN}, .wide = 412, .line = 38,
                         .now_utc = hostsim_wall_ms(&clubd_kit_sim) / 1000};
    memset(one, 0, sizeof *one);
    one->step = PAGESERVE_MORE;
    if (!core_buf_init(&one->lines, one->bytes, sizeof one->bytes - 1u)) return false;
    asks->ops->turn_to(asks->context, seat);
    return asks->ops->begin(asks->context, &ask);
}

bool look_kit_step(uint32_t seat) {
    const pageserve_asks *asks = &clubd_blocks_page.asks;
    look_kit_one *one = &look_kit_seats[seat];
    if (one->step != PAGESERVE_MORE || one->steps == LOOK_KIT_STEPS) return false;
    asks->ops->turn_to(asks->context, seat);
    one->step = asks->ops->step(asks->context, &one->lines);
    one->steps++;
    return one->step == PAGESERVE_MORE;
}

bool look_kit_finish(uint32_t seat) {
    bool more = true;
    while (more) more = look_kit_step(seat);
    return look_kit_seats[seat].step == PAGESERVE_DONE;
}

uint32_t look_kit_steps(uint32_t seat) {
    return look_kit_seats[seat].steps;
}

const char *clubd_look_kit_lines(uint32_t seat) {
    return look_kit_seats[seat].bytes;
}
