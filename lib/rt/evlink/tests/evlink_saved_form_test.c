#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"
#include "lib/rt/evlink/tests/saved_kit.h"

enum { AHEAD_SCOPES = 5, FORM_AHEAD_BYTES = 40, FORM_AHEAD_COUNT_AT = 10, FORM_ROUTE_BYTES = 16, FORM_END_BYTES = 8, FORM_NOTE_BYTES = 16 };

static kit_host g_host;
static evlink g_links;
static evlink g_loaded;
static kit_host g_replay;
static evlink g_zero;
static unsigned char g_saved[EVLINK_SAVED_MOST];
static unsigned char g_work[EVLINK_SAVED_MOST];
static unsigned char g_fresh[EVLINK_SAVED_MOST];
static unsigned char g_again[EVLINK_SAVED_MOST];

typedef struct saved_change {
    uint32_t offset;
    uint32_t width;
    uint64_t value;
} saved_change;

typedef struct saved_case {
    const evplan *plan;
    uint32_t size;
    uint32_t fresh_bytes;
} saved_case;

static void write_le(unsigned char *bytes, uint32_t width, uint64_t value) {
    uint32_t index;
    for (index = 0; index < width; index++) bytes[index] = (unsigned char)((value >> (8u * index)) & 0xFFu);
}

static uint32_t open_and_save(ctest_t *test, const evplan *plan) {
    uint32_t size;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK(test, evlink_saved_fresh(&g_links, plan, &g_host.file));
    CHECK(test, evlink_saved_apply(&g_links, 64, UINT64_MAX));
    size = evlink_save(&g_links, g_saved, sizeof g_saved);
    CHECK(test, size > 0);
    return size;
}

static void save_fresh_pair(ctest_t *test, const evplan *plan, uint32_t *out) {
    CHECK(test, evlink_saved_fresh(&g_loaded, plan, &g_host.file));
    *out = evlink_save(&g_loaded, g_fresh, sizeof g_fresh);
    CHECK_EQ_U64(test, *out, 432);
}

static void expect_corrupt(ctest_t *test, const evplan *plan, uint32_t size, uint32_t fresh_bytes) {
    uint32_t got;
    CHECK(test, evlink_saved_fresh(&g_loaded, plan, &g_host.file));
    CHECK_EQ_U64(test, evlink_load(&g_loaded, g_work, size), EVLINK_CORRUPT);
    got = evlink_save(&g_loaded, g_again, sizeof g_again);
    CHECK_EQ_U64(test, got, fresh_bytes);
    CHECK_EQ_MEM(test, g_again, got, g_fresh, fresh_bytes);
}

static void check_changes(ctest_t *test, const saved_case *spec, const saved_change *rows, uint32_t count) {
    uint32_t index;
    for (index = 0; index < count; index++) {
        memcpy(g_work, g_saved, spec->size);
        write_le(g_work + rows[index].offset, rows[index].width, rows[index].value);
        expect_corrupt(test, spec->plan, spec->size, spec->fresh_bytes);
    }
}

static void t_the_sizes_of_the_form(ctest_t *test) {
    const evplan *pair;
    const evplan *wide = kit_plan(1, evlink_wide_application());
    CHECK(test, link_kit_start());
    CHECK(test, evlink_saved_fresh(&g_links, kit_plan(0, &empty_application), &g_host.file));
    CHECK_EQ_U64(test, evlink_save(&g_links, g_saved, sizeof g_saved), 72);
    pair = kit_plan(0, &evlink_pair_application);
    CHECK(test, evlink_saved_fresh(&g_links, pair, &g_host.file));
    CHECK_EQ_U64(test, evlink_save(&g_links, g_saved, sizeof g_saved), 432);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, pair), EVLINK_OK);
    CHECK(test, evlink_saved_apply(&g_links, 64, UINT64_MAX));
    CHECK_EQ_U64(test, evlink_save(&g_links, g_saved, sizeof g_saved), 496);
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, wide), EVLINK_OK);
    CHECK(test, evlink_saved_fresh(&g_links, wide, &g_host.file));
    CHECK(test, evlink_saved_apply(&g_links, 64, UINT64_MAX));
    CHECK_EQ_U64(test, evlink_save(&g_links, g_saved, sizeof g_saved), 22600);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, APP_SUBSYSTEM, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, wide), EVLINK_OK);
    CHECK(test, evlink_saved_fresh(&g_links, wide, &g_host.file));
    CHECK(test, evlink_saved_apply(&g_links, 64, UINT64_MAX));
    CHECK_EQ_U64(test, evlink_save(&g_links, g_saved, sizeof g_saved), 30792);
}

static void t_the_first_and_last_bytes(ctest_t *test) {
    static const unsigned char head[64] = {
        0x02, 0x00, 0x00, 0x00, 0x02, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    };
    static const unsigned char notes[32] = {0};
    static const unsigned char tail[16] = {
        0x01, 0x00, 0x00, 0x10, 0x02, 0x00, 0x00, 0xF0, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    };
    uint32_t size = open_and_save(test, kit_plan(0, &evlink_pair_application));
    CHECK_EQ_U64(test, size, 496);
    CHECK_EQ_MEM(test, g_saved, sizeof head, head, sizeof head);
    CHECK_EQ_MEM(test, g_saved + size - 56, sizeof tail, tail, sizeof tail);
    CHECK_EQ_U64(test, (uint64_t)g_saved[size - 40] | (uint64_t)g_saved[size - 39] << 8, rawfile_synced_end(&g_host.file) - RAWFILE_COMMIT_BYTES);
    CHECK_EQ_MEM(test, g_saved + size - sizeof notes, sizeof notes, notes, sizeof notes);
}

static void check_other(ctest_t *test, const ev_application *app, uint32_t size, evlink_rc want) {
    const evplan *plan = kit_plan(1, app);
    CHECK(test, evlink_saved_fresh(&g_loaded, plan, &g_host.file));
    CHECK_EQ_U64(test, evlink_load(&g_loaded, g_saved, size), want);
}

static void check_other_bytes(ctest_t *test, uint32_t offset, uint64_t value, evlink_rc want) {
    const evplan *pair = kit_plan(0, &evlink_pair_application);
    memcpy(g_work, g_saved, 496);
    write_le(g_work + offset, 2, value);
    CHECK(test, evlink_saved_fresh(&g_loaded, pair, &g_host.file));
    CHECK_EQ_U64(test, evlink_load(&g_loaded, g_work, 496), want);
}

static const evplan *retired_future_plan(uint16_t slot) {
    static const ev_route retired[] = {{ALPHA, ALPHA_NOTE, GAMMA, GAMMA_NOTE, &src_note_entry, false}};
    static ev_application app;
    app = evlink_pair_application;
    app.retired = retired;
    app.retired_count = 1;
    return kit_plan(slot, &app);
}

static void check_retired_absent(ctest_t *test, uint32_t size) {
    const evplan *plan = retired_future_plan(1);
    CHECK(test, plan != NULL);
    CHECK(test, evlink_saved_fresh(&g_loaded, plan, &g_host.file));
    CHECK_EQ_U64(test, evlink_load(&g_loaded, g_saved, size), EVLINK_OK);
}

static void t_a_saved_state_of_other_systems_is_refused(ctest_t *test) {
    uint32_t size = open_and_save(test, kit_plan(0, &evlink_pair_application));
    CHECK_EQ_U64(test, size, 496);
    check_other(test, &evlink_pair_renamed_application, size, EVLINK_SYSTEMS);
    check_other(test, &trio_application, size, EVLINK_SYSTEMS);
    check_other(test, &pair_marked_application, size, EVLINK_SYSTEMS);
    check_other_bytes(test, 442, ALPHA_MARK, EVLINK_SYSTEMS);
    check_other(test, &pair_grown_application, size, EVLINK_CATALOG);
    check_other(test, &evlink_pair_forked_application, size, EVLINK_CATALOG);
    check_other(test, &pair_bare_application, size, EVLINK_CATALOG);
    check_other_bytes(test, 160, 2, EVLINK_CATALOG);
    check_retired_absent(test, size);
    check_other(test, &evlink_pair_application, size, EVLINK_OK);
}

static void t_a_broken_form_is_refused(ctest_t *test) {
    static const saved_change rows[] = {
        {0, 2, 1},    {2, 2, 1},     {8, 2, 0},     {8, 2, 2},     {8, 2, 513},  {10, 2, 1},   {10, 2, 65},
        {12, 2, 1},   {12, 2, 3},    {12, 2, 17},   {16, 2, 2},    {16, 2, 3},   {18, 2, 1},   {18, 2, 2},
        {20, 1, 1},   {31, 1, 1},    {32, 8, 0},    {40, 8, 64},   {48, 8, 0},   {48, 8, 56},  {48, 8, 65},
        {56, 8, 63},  {114, 2, 1},   {122, 2, 1},   {376, 8, 56},  {376, 8, 68}, {384, 8, 0},  {384, 8, 72},
        {408, 2, 4},  {408, 2, 257}, {412, 1, 1},   {440, 2, 0},   {440, 2, 2},  {440, 2, 3},  {448, 8, 56},
        {448, 8, 72},  {456, 8, 0},  {456, 8, 65},  {464, 8, 64}, {472, 8, 72}, {480, 8, 63},
    };
    const evplan *pair = kit_plan(0, &evlink_pair_application);
    saved_case spec = {pair, open_and_save(test, pair), 0};
    save_fresh_pair(test, pair, &spec.fresh_bytes);
    check_changes(test, &spec, rows, sizeof rows / sizeof rows[0]);
    memcpy(g_work, g_saved, spec.size);
    expect_corrupt(test, pair, spec.size - 1u, spec.fresh_bytes);
    g_work[spec.size] = 0;
    expect_corrupt(test, pair, spec.size + 1u, spec.fresh_bytes);
    expect_corrupt(test, pair, 0, spec.fresh_bytes);
}

static void check_allowed_mutations(ctest_t *test, const evplan *pair, uint32_t size) {
    static const saved_change allowed[] = {{14, 2, 1}, {16, 2, 1}, {56, 8, 64}, {448, 8, UINT64_MAX}};
    uint32_t index;
    for (index = 0; index < sizeof allowed / sizeof allowed[0]; index++) {
        memcpy(g_work, g_saved, size);
        write_le(g_work + allowed[index].offset, allowed[index].width, allowed[index].value);
        CHECK(test, evlink_saved_fresh(&g_loaded, pair, &g_host.file));
        CHECK_EQ_U64(test, evlink_load(&g_loaded, g_work, size), EVLINK_OK);
    }
}

static void check_newer_swaps(ctest_t *test, const evplan *pair, uint32_t size, uint32_t fresh_bytes) {
    memcpy(g_work, g_saved, size);
    memcpy(g_work + 640, g_saved + 680, 40);
    memcpy(g_work + 680, g_saved + 640, 40);
    expect_corrupt(test, pair, size, fresh_bytes);
    memcpy(g_work, g_saved, size);
    memcpy(g_work + 680, g_saved + 640, 40);
    expect_corrupt(test, pair, size, fresh_bytes);
    memcpy(g_work, g_saved, size);
    memcpy(g_work + 752, g_saved + 720, 8);
    expect_corrupt(test, pair, size, fresh_bytes);
    memset(g_work + 728, 0xFF, 8);
    expect_corrupt(test, pair, size, fresh_bytes);
    memcpy(g_work, g_saved, size);
    write_le(g_work + 444, 4, 4096);
    CHECK(test, evlink_saved_fresh(&g_loaded, pair, &g_host.file));
    CHECK_EQ_U64(test, evlink_load(&g_loaded, g_work, size), EVLINK_CATALOG);
}

static void t_a_broken_form_of_a_newer_file_is_refused(ctest_t *test) {
    static const saved_change rows[] = {
        {423, 1, 1},   {432, 2, 17},  {434, 2, 257}, {436, 4, 1},   {442, 1, 1},   {480, 2, 0},
        {520, 2, 16},  {592, 8, 0},   {600, 8, 64},  {644, 4, 2},   {644, 4, 4096}, {642, 2, 16},
        {680, 2, 2},   {754, 2, 4097}, {760, 8, UINT64_MAX}, {760, 8, 72}, {12, 2, 2}, {12, 2, 4},
    };
    const evplan *pair = kit_plan(1, &evlink_pair_application);
    saved_case spec = {pair, 0, 0};
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_after_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, GAMMA, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 8), RAWFILE_OK);
    CHECK(test, evlink_saved_fresh(&g_links, pair, &g_host.file));
    CHECK(test, evlink_saved_apply(&g_links, 64, UINT64_MAX));
    spec.size = evlink_save(&g_links, g_saved, sizeof g_saved);
    CHECK_EQ_U64(test, spec.size, 840);
    save_fresh_pair(test, pair, &spec.fresh_bytes);
    check_changes(test, &spec, rows, sizeof rows / sizeof rows[0]);
    check_newer_swaps(test, pair, spec.size, spec.fresh_bytes);
    memcpy(g_work, g_saved, spec.size);
    spec.plan = retired_future_plan(0);
    CHECK(test, spec.plan != NULL);
    expect_corrupt(test, spec.plan, spec.size, spec.fresh_bytes);
}

static void fill_ahead(evlink *links) {
    for (uint16_t index = 0; index < EVLINK_AHEAD_MAX; index++) {
        evlink_ahead *row = &links->ahead[index];
        memset(row, 0, sizeof *row);
        row->system = index / AHEAD_SCOPES;
        row->scope = 1u + index % AHEAD_SCOPES;
        row->count = 2;
    }
    links->ahead_count = EVLINK_AHEAD_MAX;
}

static uint32_t note_bytes(void) {
    return FORM_END_BYTES + (uint32_t)g_links.listed * FORM_NOTE_BYTES;
}

static uint32_t add_ahead_rows(uint32_t size, uint32_t rows) {
    uint32_t place = size - note_bytes() - (uint32_t)g_links.route_count * FORM_ROUTE_BYTES;
    uint32_t extra = rows * FORM_AHEAD_BYTES;
    memcpy(g_work, g_saved, place);
    memset(g_work + place, 0xFF, extra);
    for (uint32_t row = 0; row < rows; row++) {
        write_le(g_work + place + row * FORM_AHEAD_BYTES, 2, EVLINK_AHEAD_MAX / AHEAD_SCOPES + 1u + row);
        write_le(g_work + place + row * FORM_AHEAD_BYTES + 2, 2, EV_SCOPE_COUNT - 1u);
        write_le(g_work + place + row * FORM_AHEAD_BYTES + 4, 4, 2);
    }
    memcpy(g_work + place + extra, g_saved + place, size - place);
    write_le(g_work + FORM_AHEAD_COUNT_AT, 2, EVLINK_AHEAD_MAX + rows);
    return size + extra;
}

static void t_too_many_rows_are_refused(ctest_t *test) {
    const evplan *wide = kit_plan(1, evlink_wide_application());
    uint32_t size = open_and_save(test, wide);
    fill_ahead(&g_links);
    size = evlink_save(&g_links, g_saved, sizeof g_saved);
    CHECK(test, size > 0 && size + 2 * FORM_AHEAD_BYTES <= sizeof g_work);
    for (uint32_t rows = 0; rows <= 2; rows++) {
        uint32_t bytes = add_ahead_rows(size, rows);
        CHECK(test, evlink_saved_fresh(&g_loaded, wide, &g_host.file));
        CHECK_EQ_U64(test, evlink_load(&g_loaded, g_work, bytes), rows == 0 ? EVLINK_OK : EVLINK_CORRUPT);
        CHECK_EQ_U64(test, evlink_ahead_catalogs(&g_loaded), rows == 0 ? EVLINK_AHEAD_MAX : 0);
    }
}

static void check_dropped_save(ctest_t *test) {
    const evplan *first = kit_plan(0, &evlink_quad_first_application);
    const evplan *second = kit_plan(1, &evlink_quad_second_application);
    uint32_t before;
    uint32_t after;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, first), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 2), RAWFILE_OK);
    CHECK(test, evlink_saved_fresh(&g_links, second, &g_host.file));
    CHECK(test, evlink_saved_apply(&g_links, 64, UINT64_MAX));
    before = evlink_save(&g_links, g_saved, sizeof g_saved);
    CHECK(test, before > 0);
    CHECK_EQ_U64(test, evlink_begin(&g_links), EVLINK_DROPPED);
    after = evlink_save(&g_links, g_work, sizeof g_work);
    CHECK_EQ_U64(test, after, before);
    CHECK_EQ_MEM(test, g_work, after, g_saved, before);
}

static void t_what_cannot_be_saved_or_loaded(ctest_t *test) {
    const evplan *pair = kit_plan(0, &evlink_pair_application);
    uint32_t size = open_and_save(test, pair);
    check_allowed_mutations(test, pair, size);
    memset(g_work, 0xCC, 16);
    CHECK_EQ_U64(test, evlink_save(&g_links, g_work, size - 1u), 0);
    CHECK_EQ_U64(test, g_work[0], 0xCC);
    CHECK_EQ_U64(test, evlink_save(NULL, g_work, sizeof g_work), 0);
    CHECK_EQ_U64(test, evlink_save(&g_links, NULL, sizeof g_work), 0);
    CHECK_EQ_U64(test, link_kit_replay(&g_replay, pair), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_save(&g_replay.links, g_work, sizeof g_work), 0);
    CHECK_EQ_U64(test, evlink_begin(&g_links), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_save(&g_links, g_work, sizeof g_work), 0);
    CHECK_EQ_U64(test, evlink_load(NULL, g_saved, size), EVLINK_ARG);
    CHECK_EQ_U64(test, evlink_load(&g_loaded, NULL, size), EVLINK_ARG);
    CHECK_EQ_U64(test, evlink_load(&g_replay.links, g_saved, size), EVLINK_ARG);
    memset(&g_zero, 0, sizeof g_zero);
    CHECK_EQ_U64(test, evlink_save(&g_zero, g_work, sizeof g_work), 0);
    CHECK_EQ_U64(test, evlink_load(&g_zero, g_saved, size), EVLINK_ARG);
    check_dropped_save(test);
}

CTEST_SUITE("evlink_saved_form",
            {"the_sizes_of_the_form", t_the_sizes_of_the_form},
            {"the_first_and_last_bytes", t_the_first_and_last_bytes},
            {"a_saved_state_of_other_systems_is_refused", t_a_saved_state_of_other_systems_is_refused},
            {"a_broken_form_is_refused", t_a_broken_form_is_refused},
            {"a_broken_form_of_a_newer_file_is_refused", t_a_broken_form_of_a_newer_file_is_refused},
            {"too_many_rows_are_refused", t_too_many_rows_are_refused},
            {"what_cannot_be_saved_or_loaded", t_what_cannot_be_saved_or_loaded})
