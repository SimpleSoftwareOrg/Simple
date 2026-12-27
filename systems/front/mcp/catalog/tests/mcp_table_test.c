#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/press/catalog/press_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/mcp/catalog/mcp_lock.h"

static const ev_catalog *const libraries[] = {&clock_library,    &io_library,     &http_library,
                                              &call_library,     &declare_library, &endpoints_library,
                                              &caller_library,   &mcpserve_library, &signin_library,
                                              &outcall_library,  &press_library};

static bool lock_has_line(const char *line) {
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= mcp_lock_len; position++) {
        bool starts_line = position == 0 || mcp_lock[position - 1] == '\n';
        if (starts_line && memcmp(mcp_lock + position, line, length) == 0) return true;
    }
    return false;
}

static bool hash_line(const ev_entry *entry, size_t index, char *line, size_t cap) {
    uint8_t hash[EVCAT_HASH_BYTES];
    char hex[2 * EVCAT_HASH_BYTES + 1] = "";
    if (!evcat_entry_hash(entry, hash)) return false;
    for (size_t position = 0; position < EVCAT_HASH_BYTES; position++)
        snprintf(hex + 2 * position, 3, "%02x", (unsigned)hash[position]);
    snprintf(line, cap, "%zu %s %s\n", index, entry->name, hex);
    return true;
}

static void check_listed(ctest_t *test, const ev_entry *library_entry, size_t index) {
    char line[EVCAT_LOCK_LINE_BYTES];
    const ev_entry *listed = evcat_entry(&mcp_catalog, (uint16_t)(MCP_SCOPE * EV_SCOPE_KINDS + index));
    CHECK(test, listed == library_entry);
    if (listed == NULL) return;
    CHECK_EQ_STR(test, listed->name, library_entry->name);
    CHECK_EQ_U64(test, listed->fixed_bytes, library_entry->fixed_bytes);
    CHECK_EQ_I64(test, listed->tail, library_entry->tail);
    CHECK_EQ_U64(test, listed->tail_max_bytes, library_entry->tail_max_bytes);
    CHECK(test, hash_line(library_entry, index, line, sizeof line));
    CHECK(test, lock_has_line(line));
}

static const ev_entry *const late_entries[] = {
    &clock_wake_entry, &signin_hold_entry,
    &http_send_blob_entry, &mcpserve_answer_kept_entry,
    &mcpserve_answer_mended_entry, &outcall_request_blobs_entry,
    &outcall_answered_blobs_entry, &outcall_request_headers_entry,
    &outcall_answered_headers_entry, &caller_ask_sealed_entry,
    &caller_known_sealed_entry, &caller_refused_sealed_entry,
    &press_asked_entry, &press_answered_entry,
};

static bool late(const ev_entry *entry) {
    for (size_t position = 0; position < sizeof late_entries / sizeof late_entries[0]; position++)
        if (entry == late_entries[position]) return true;
    return false;
}

static void t_libraries_are_listed_in_order_with_the_late_entries_last(ctest_t *test) {
    size_t index = 0;
    for (size_t library = 0; library < 11; library++)
        for (size_t entry = 0; entry < libraries[library]->entry_count; entry++)
            if (!late(libraries[library]->entries[entry]))
                check_listed(test, libraries[library]->entries[entry], index++);
    check_listed(test, &clock_wake_entry, index++);
    check_listed(test, &signin_hold_entry, index++);
    check_listed(test, &http_send_blob_entry, index++);
    check_listed(test, &mcpserve_answer_kept_entry, index++);
    check_listed(test, &mcpserve_answer_mended_entry, index++);
    check_listed(test, &press_asked_entry, index++);
    check_listed(test, &press_answered_entry, index++);
    CHECK_EQ_U64(test, index, mcp_catalog.entry_count);
}

static void t_the_listed_libraries_are_the_libraries_themselves(ctest_t *test) {
    CHECK_EQ_U64(test, mcp_catalog.library_count, 11);
    for (size_t library = 0; library < 11; library++) {
        CHECK(test, mcp_catalog.libraries[library] == libraries[library]);
        CHECK_EQ_I64(test, libraries[library]->scope, EV_SCOPE_LIBRARY);
    }
}

static void t_the_library_sizes_add_up_to_the_catalog_entries(ctest_t *test) {
    const size_t sizes[] = {2, 4, 5, 18, 1, 1, 7, 4, 6, 10, 2};
    size_t total = 0;
    for (size_t library = 0; library < 11; library++) {
        CHECK_EQ_U64(test, libraries[library]->entry_count, sizes[library]);
        total += libraries[library]->entry_count;
    }
    CHECK_EQ_U64(test, total, mcp_catalog.entry_count + 7u);
}

CTEST_SUITE("mcp_table",
            {"libraries_are_listed_in_order_with_the_late_entries_last",
             t_libraries_are_listed_in_order_with_the_late_entries_last},
            {"the_listed_libraries_are_the_libraries_themselves", t_the_listed_libraries_are_the_libraries_themselves},
            {"the_library_sizes_add_up_to_the_catalog_entries", t_the_library_sizes_add_up_to_the_catalog_entries})
