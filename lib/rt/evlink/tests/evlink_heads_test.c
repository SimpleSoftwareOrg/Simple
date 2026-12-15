#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/src/evlink_internal.h"
#include "lib/rt/evlink/tests/link_apps.h"

enum { ROWS = 3, PLANTED = 0xA5 };

static const ev_entry *const both_entries[] = {&src_note_entry, &src_mark_entry};
static const ev_entry *const other_entries[] = {&src_mark_entry, &src_note_entry};
static const ev_catalog both_catalog = {.name = "heads.both", .scope = 1, .entries = both_entries, .entry_count = 2};
static const ev_catalog other_catalog = {.name = "heads.other", .scope = 1, .entries = other_entries, .entry_count = 2};

static evlink g_links;
static evlink_head g_rows[ROWS];

static void use_rows(uint32_t cap) {
    memset(g_rows, 0, sizeof g_rows);
    memset(&g_links, 0, sizeof g_links);
    g_links.args.head_rows = cap > 0 ? g_rows : NULL;
    g_links.args.head_cap = cap;
}

static bool head_is(const ev_catalog *catalog, uint16_t length, const uint8_t *head) {
    uint8_t expected[EVCAT_HASH_BYTES];
    return evcat_head(catalog, length, expected) && memcmp(expected, head, EVCAT_HASH_BYTES) == 0;
}

static void t_a_head_fills_the_first_free_row(ctest_t *test) {
    uint8_t head[EVLINK_HEAD_BYTES];
    use_rows(ROWS);
    CHECK(test, evlink_catalog_head(&g_links, &both_catalog, 2, head));
    CHECK(test, head_is(&both_catalog, 2, head));
    CHECK(test, g_rows[0].catalog == &both_catalog);
    CHECK(test, g_rows[0].entries == both_entries);
    CHECK_EQ_U64(test, g_rows[0].length, 2);
    CHECK(test, memcmp(g_rows[0].head, head, EVLINK_HEAD_BYTES) == 0);
    CHECK(test, g_rows[1].catalog == NULL);
}

static void t_a_second_lookup_reads_the_row(ctest_t *test) {
    uint8_t head[EVLINK_HEAD_BYTES];
    use_rows(ROWS);
    CHECK(test, evlink_catalog_head(&g_links, &both_catalog, 2, head));
    memset(g_rows[0].head, PLANTED, EVLINK_HEAD_BYTES);
    CHECK(test, evlink_catalog_head(&g_links, &both_catalog, 2, head));
    CHECK_EQ_U64(test, head[0], PLANTED);
    CHECK_EQ_U64(test, head[EVLINK_HEAD_BYTES - 1], PLANTED);
    CHECK(test, g_rows[1].catalog == NULL);
}

static void t_another_length_or_catalog_takes_its_own_row(ctest_t *test) {
    uint8_t head[EVLINK_HEAD_BYTES];
    use_rows(ROWS);
    CHECK(test, evlink_catalog_head(&g_links, &both_catalog, 2, head));
    CHECK(test, evlink_catalog_head(&g_links, &both_catalog, 1, head));
    CHECK(test, head_is(&both_catalog, 1, head));
    CHECK(test, evlink_catalog_head(&g_links, &other_catalog, 2, head));
    CHECK(test, head_is(&other_catalog, 2, head));
    CHECK_EQ_U64(test, g_rows[1].length, 1);
    CHECK(test, g_rows[2].catalog == &other_catalog);
}

static void t_a_row_kept_for_other_entries_is_not_used(ctest_t *test) {
    uint8_t head[EVLINK_HEAD_BYTES];
    use_rows(ROWS);
    g_rows[0] = (evlink_head){.catalog = &both_catalog, .entries = other_entries, .length = 2};
    memset(g_rows[0].head, PLANTED, EVLINK_HEAD_BYTES);
    CHECK(test, evlink_catalog_head(&g_links, &both_catalog, 2, head));
    CHECK(test, head_is(&both_catalog, 2, head));
    CHECK(test, g_rows[1].entries == both_entries);
}

static void t_a_full_table_still_answers_and_keeps_its_rows(ctest_t *test) {
    uint8_t head[EVLINK_HEAD_BYTES];
    use_rows(1);
    CHECK(test, evlink_catalog_head(&g_links, &both_catalog, 2, head));
    CHECK(test, evlink_catalog_head(&g_links, &other_catalog, 2, head));
    CHECK(test, head_is(&other_catalog, 2, head));
    CHECK(test, g_rows[0].catalog == &both_catalog);
}

static void t_without_a_table_every_head_is_computed(ctest_t *test) {
    uint8_t head[EVLINK_HEAD_BYTES];
    use_rows(0);
    CHECK(test, evlink_catalog_head(&g_links, &both_catalog, 2, head));
    CHECK(test, head_is(&both_catalog, 2, head));
    CHECK(test, !evlink_catalog_head(&g_links, &both_catalog, 3, head));
    CHECK(test, !evlink_catalog_head(&g_links, NULL, 0, head));
}

static void t_a_refused_length_leaves_the_table_empty(ctest_t *test) {
    uint8_t head[EVLINK_HEAD_BYTES];
    use_rows(ROWS);
    CHECK(test, !evlink_catalog_head(&g_links, &both_catalog, 3, head));
    CHECK(test, g_rows[0].catalog == NULL);
}

CTEST_SUITE("evlink_heads", {"a_head_fills_the_first_free_row", t_a_head_fills_the_first_free_row},
            {"a_second_lookup_reads_the_row", t_a_second_lookup_reads_the_row},
            {"another_length_or_catalog_takes_its_own_row", t_another_length_or_catalog_takes_its_own_row},
            {"a_row_kept_for_other_entries_is_not_used", t_a_row_kept_for_other_entries_is_not_used},
            {"a_full_table_still_answers_and_keeps_its_rows", t_a_full_table_still_answers_and_keeps_its_rows},
            {"without_a_table_every_head_is_computed", t_without_a_table_every_head_is_computed},
            {"a_refused_length_leaves_the_table_empty", t_a_refused_length_leaves_the_table_empty})
