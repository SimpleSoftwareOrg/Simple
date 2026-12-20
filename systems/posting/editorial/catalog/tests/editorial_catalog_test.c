#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/catalog/editorial_lock.h"

static const char *const entry_names[EDITORIAL_ENTRIES] = {
    "editorial.post_drafted", "editorial.post_stale", "editorial.post_approved",
    "editorial.post_scheduled", "editorial.post_rejected", "editorial.post_withdrawn",
    "editorial.pub_due", "editorial.pub_in_flight", "editorial.pub_live",
    "editorial.pub_failed", "editorial.pub_unknown", "editorial.pub_waits_person",
    "editorial.channel_set", "editorial.route_set", "editorial.channel_desc",
    "editorial.rejected"};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= editorial_lock_len; position++) {
        bool starts_line = position == 0 || editorial_lock[position - 1] == '\n';
        if (starts_line && memcmp(editorial_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_identity_and_counts(ctest_t *test) {
    CHECK_EQ_STR(test, editorial_catalog.name, "posting.editorial");
    CHECK_EQ_U64(test, editorial_catalog.scope, 1);
    CHECK_EQ_U64(test, editorial_catalog.entry_count, 16);
    CHECK_EQ_U64(test, editorial_catalog.library_count, 0);
}

static void t_kinds_numbered_from_scope_base(ctest_t *test) {
    CHECK_EQ_U64(test, EDITORIAL_POST_DRAFTED, 4096);
    CHECK_EQ_U64(test, EDITORIAL_POST_STALE, 4097);
    CHECK_EQ_U64(test, EDITORIAL_POST_APPROVED, 4098);
    CHECK_EQ_U64(test, EDITORIAL_POST_SCHEDULED, 4099);
    CHECK_EQ_U64(test, EDITORIAL_POST_REJECTED, 4100);
    CHECK_EQ_U64(test, EDITORIAL_POST_WITHDRAWN, 4101);
    CHECK_EQ_U64(test, EDITORIAL_PUB_DUE, 4102);
    CHECK_EQ_U64(test, EDITORIAL_PUB_IN_FLIGHT, 4103);
    CHECK_EQ_U64(test, EDITORIAL_PUB_LIVE, 4104);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FAILED, 4105);
    CHECK_EQ_U64(test, EDITORIAL_PUB_UNKNOWN, 4106);
    CHECK_EQ_U64(test, EDITORIAL_PUB_WAITS_PERSON, 4107);
    CHECK_EQ_U64(test, EDITORIAL_CHANNEL_SET, 4108);
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_SET, 4109);
    CHECK_EQ_U64(test, EDITORIAL_CHANNEL_DESC, 4110);
    CHECK_EQ_U64(test, EDITORIAL_REJECTED, 4111);
}

static void t_entries_resolve_in_order_and_reject_unknown_kinds(ctest_t *test) {
    for (uint16_t index = 0; index < EDITORIAL_ENTRIES; index++) {
        CHECK_EQ_STR(test, evcat_entry(&editorial_catalog, (uint16_t)(4096 + index))->name,
                     entry_names[index]);
    }
    CHECK(test, evcat_entry(&editorial_catalog, 4112) == NULL);
    CHECK(test, evcat_entry(&editorial_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&editorial_catalog, 8192) == NULL);
}

static void t_all_entries_are_external_and_consumed(ctest_t *test) {
    for (uint16_t index = 0; index < EDITORIAL_ENTRIES; index++) {
        const ev_entry *entry = editorial_catalog.entries[index];
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    }
}

static void t_lock_names_catalog_entries_and_head(ctest_t *test) {
    char line[64];
    CHECK_EQ_U64(test, count_lines("lock 1 posting.editorial 1\n"), 1);
    for (unsigned index = 0; index < EDITORIAL_ENTRIES; index++) {
        snprintf(line, sizeof line, "%u %s ", index, entry_names[index]);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines(
        "head 16 6293a49f748747997fc49917c405b73c37e83501fbc4eb61b1418ee86db58ac5\n"), 1);
}

static void t_lock_head_chain_bounds(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&editorial_catalog, 16, head));
    CHECK(test, evcat_head(&editorial_catalog, 1, head));
    CHECK(test, !evcat_head(&editorial_catalog, 17, head));
}

CTEST_SUITE("editorial_catalog",
            {"catalog_identity_and_counts", t_catalog_identity_and_counts},
            {"kinds_numbered_from_scope_base", t_kinds_numbered_from_scope_base},
            {"entries_resolve_in_order_and_reject_unknown_kinds",
             t_entries_resolve_in_order_and_reject_unknown_kinds},
            {"all_entries_are_external_and_consumed", t_all_entries_are_external_and_consumed},
            {"lock_names_catalog_entries_and_head", t_lock_names_catalog_entries_and_head},
            {"lock_head_chain_bounds", t_lock_head_chain_bounds})
