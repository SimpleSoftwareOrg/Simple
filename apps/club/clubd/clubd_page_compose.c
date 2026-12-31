#include "apps/club/clubd/clubd_page_compose.h"

#include <stddef.h>

#include "apps/club/clubd/clubd_page_blocks.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"

enum { COMPOSE_STEPS = 256, COMPOSE_MICROS = 1000 };

static const pageserve_asks *compose_asks(void) {
    return &clubd_blocks_page.asks;
}

static uint64_t compose_now(const root_memory *memory) {
    const ports_clock_t *mono = &memory->pages.ports.mono;
    return mono->ops->now_ms(mono->ctx);
}

static uint64_t compose_parts(core_str_t lines) {
    core_str_t before;
    core_str_t rest;
    core_str_t number;
    uint64_t parts = 0;
    if (!core_str_split_once(lines, core_str_from_cstr("\"weight\":["), &before, &rest)) return 0;
    return core_str_split_once(rest, core_str_from_cstr(","), &number, &before) && core_parse_u64(number, &parts) ? parts : 0;
}

static void compose_told(const root_memory *memory) {
    const root_pages *pages = &memory->pages;
    const root_page_facts facts = {.ports = &pages->ports, .links = pages->links, .link_count = pages->link_count, .note = pages->note};
    clubd_blocks_page.told(compose_asks()->context, &facts);
    compose_asks()->ops->turn_to(compose_asks()->context, 0);
}

static bool compose_begin(const club_page_wish *wish) {
    const pageserve_asks *asks = compose_asks();
    pageserve_ask ask = {.address = wish->address, .email = wish->email, .person = asks->ops->person(asks->context, wish->email),
                         .wide = wish->wide, .line = wish->line, .now_utc = wish->now_utc};
    return asks->ops->begin(asks->context, &ask);
}

static bool compose_run(core_buf_t *lines) {
    const pageserve_asks *asks = compose_asks();
    pageserve_step step = PAGESERVE_MORE;
    for (uint32_t count = 0; count < COMPOSE_STEPS && step == PAGESERVE_MORE; count++) step = asks->ops->step(asks->context, lines);
    asks->ops->drop(asks->context);
    return step == PAGESERVE_DONE && !core_buf_overflow(lines);
}

bool club_page_compose(const root_memory *memory, const club_page_wish *wish, core_buf_t *lines, club_page_size *size) {
    const pageserve_asks *asks = compose_asks();
    uint64_t since = compose_now(memory);
    uint32_t reads;
    pageserve_read slowest;
    bool whole;
    *size = (club_page_size){0};
    if (!clubd_blocks_free()) return false;
    compose_told(memory);
    reads = clubd_blocks_reads();
    whole = compose_begin(wish) && compose_run(lines);
    slowest = asks->ops->slowest_read(asks->context);
    *size = (club_page_size){.parts = compose_parts(core_buf_str(lines)), .bytes = core_buf_len(lines), .slowest = slowest.name,
                             .slowest_micros = slowest.micros, .reads = clubd_blocks_reads() - reads,
                             .whole_micros = core_at_most_u32((compose_now(memory) - since) * COMPOSE_MICROS, UINT32_MAX)};
    return whole;
}
