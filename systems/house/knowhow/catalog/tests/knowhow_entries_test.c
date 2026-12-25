#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"

enum { ARTICLE_BYTES = 24, PAYLOAD_ROOM = 24 + 60001 };

static unsigned char payload[PAYLOAD_ROOM];

static const ev_entry *const listed[KNOWHOW_ENTRY_COUNT] = {
    &knowhow_article_set_entry, &knowhow_body_stored_entry, &knowhow_media_attached_entry, &knowhow_linked_entry,
    &knowhow_checked_entry,     &knowhow_archived_entry,    &knowhow_required_set_entry,   &knowhow_read_entry,
    &clock_tick_entry,          &call_asked_entry,          &call_reply_entry,             &declare_row_entry,
    &clock_wake_entry,          &io_blob_part_entry,        &io_blob_close_entry,          &io_blob_stored_entry,
    &knowhow_version_wanted_entry, &knowhow_readers_set_entry};

static const char *const own_names[KNOWHOW_OWN_COUNT] = {
    "knowhow.article_set", "knowhow.body_stored", "knowhow.media_attached", "knowhow.linked",
    "knowhow.checked",     "knowhow.archived",    "knowhow.required_set",   "knowhow.read", "knowhow.version_wanted", "knowhow.readers_set"};

static const uint32_t own_bytes[KNOWHOW_OWN_COUNT] = {24, 48, 16, 16, 16, 12, 16, 12, 64, 76};

static const uint16_t own_places[KNOWHOW_OWN_COUNT] = {0, 1, 2, 3, 4, 5, 6, 7, 16, 17};

static const char *const tool_names[KNOWHOW_TOOLS] = {
    "get_knowhow_status",    "create_knowhow_article", "update_knowhow_article", "get_knowhow_article",
    "list_knowhow_articles", "search_knowhow",         "get_knowhow_history",    "restore_knowhow_version",
    "link_knowhow_articles", "check_knowhow_article",  "archive_knowhow_article", "require_knowhow_reading",
    "mark_knowhow_read"};

static const uint32_t tool_annotations[KNOWHOW_TOOLS] = {
    DECLARE_READ_ONLY, 0, 0, DECLARE_READ_ONLY, DECLARE_READ_ONLY, DECLARE_READ_ONLY, DECLARE_READ_ONLY, 0, 0, 0, 0, 0, 0};

static void t_the_catalog_is_house_knowhow_with_its_entries_in_order(ctest_t *test) {
    CHECK_EQ_STR(test, knowhow_catalog.name, "house.knowhow");
    CHECK_EQ_U64(test, knowhow_catalog.scope, 1);
    CHECK_EQ_U64(test, knowhow_catalog.entry_count, KNOWHOW_ENTRY_COUNT);
    for (uint16_t index = 0; index < KNOWHOW_ENTRY_COUNT; index++) {
        CHECK(test, evcat_entry(&knowhow_catalog, 4096 + index) == listed[index]);
    }
    CHECK(test, evcat_entry(&knowhow_catalog, 4096 + KNOWHOW_ENTRY_COUNT) == NULL);
    CHECK_EQ_U64(test, KNOWHOW_ARTICLE_SET, 4096);
    CHECK_EQ_U64(test, KNOWHOW_READ, 4103);
    CHECK_EQ_U64(test, KNOWHOW_CLOCK_TICK, 4104);
    CHECK_EQ_U64(test, KNOWHOW_IO_BLOB_STORED, 4111);
    CHECK_EQ_U64(test, KNOWHOW_VERSION_WANTED, 4112);
    CHECK_EQ_U64(test, KNOWHOW_READERS_SET, 4113);
}

static void t_the_libraries_are_clock_call_declare_and_io(ctest_t *test) {
    CHECK_EQ_U64(test, knowhow_catalog.library_count, KNOWHOW_LIBRARY_COUNT);
    CHECK(test, knowhow_catalog.libraries[0] == &clock_library);
    CHECK(test, knowhow_catalog.libraries[1] == &call_library);
    CHECK(test, knowhow_catalog.libraries[2] == &declare_library);
    CHECK(test, knowhow_catalog.libraries[3] == &io_library);
}

static void t_the_own_entries_are_internal_consumed_and_sized(ctest_t *test) {
    for (uint16_t index = 0; index < KNOWHOW_OWN_COUNT; index++) {
        const ev_entry *entry = listed[own_places[index]];
        CHECK_EQ_STR(test, entry->name, own_names[index]);
        CHECK_EQ_I64(test, entry->border, EV_INTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_U64(test, entry->fixed_bytes, own_bytes[index]);
    }
    CHECK_EQ_U64(test, evcat_payload_max(&knowhow_article_set_entry), 24 + 60000);
    CHECK_EQ_U64(test, evcat_payload_max(&knowhow_media_attached_entry), 16 + 512);
    CHECK_EQ_U64(test, evcat_payload_max(&knowhow_read_entry), 12);
}

static void t_the_table_holds_the_thirteen_tools(ctest_t *test) {
    CHECK_EQ_U64(test, knowhow_table.tool_count, KNOWHOW_TOOLS);
    CHECK_EQ_U64(test, KNOWHOW_TOOLS, 13);
    CHECK(test, knowhow_table.tools == knowhow_rows);
    for (uint32_t tool = 0; tool < KNOWHOW_TOOLS; tool++) {
        CHECK_EQ_STR(test, knowhow_rows[tool].name, tool_names[tool]);
        CHECK_EQ_U64(test, knowhow_rows[tool].annotations, tool_annotations[tool]);
    }
}

static uint32_t article_with(uint16_t title, uint16_t body, uint16_t steps, uint16_t tags) {
    knowhow_article_set head = {.article = 7, .version = 1, .editor = 3, .category = 2, .access = KNOWHOW_ACCESS_STAFF,
                                .title_bytes = title, .body_bytes = body, .steps_bytes = steps, .tags_bytes = tags};
    memset(payload, 'a', sizeof payload);
    memcpy(payload, &head, sizeof head);
    return ARTICLE_BYTES + (uint32_t)title + body + steps + tags;
}

static void t_an_article_holds_its_four_texts_up_to_sixty_thousand_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, evcat_values(&knowhow_article_set_entry, payload, article_with(1, 0, 0, 0)), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&knowhow_article_set_entry, payload, article_with(160, 43328, 16000, 512)), EVCAT_VALID);
    CHECK(test, evcat_layout(&knowhow_article_set_entry, payload, article_with(160, 43329, 16000, 512)) != EVCAT_VALID);
    CHECK(test, evcat_values(&knowhow_article_set_entry, payload, article_with(0, 5, 0, 0)) != EVCAT_VALID);
    CHECK(test, evcat_values(&knowhow_article_set_entry, payload, article_with(161, 0, 0, 0)) != EVCAT_VALID);
    CHECK(test, evcat_values(&knowhow_article_set_entry, payload, article_with(1, 0, 16001, 0)) != EVCAT_VALID);
    CHECK(test, evcat_values(&knowhow_article_set_entry, payload, article_with(1, 0, 0, 513)) != EVCAT_VALID);
    CHECK(test, evcat_layout(&knowhow_article_set_entry, payload, article_with(1, 4, 0, 0) - 1u) != EVCAT_VALID);
}

static bool article_value_valid(size_t offset, const void *value, size_t bytes) {
    uint32_t length = article_with(4, 0, 0, 0);
    memcpy(payload + offset, value, bytes);
    return evcat_values(&knowhow_article_set_entry, payload, length) == EVCAT_VALID;
}

static void t_article_values_are_bounded_at_their_limits(ctest_t *test) {
    static const uint8_t access[] = {1, 2, 0, 3};
    static const uint8_t flags[] = {0, 1, 2, 255};
    static const uint16_t categories[] = {0, 255, 256, 65535};
    static const uint32_t ids[] = {1, UINT32_MAX, 0, 0};
    for (uint32_t index = 0; index < 4; index++) {
        CHECK(test, article_value_valid(offsetof(knowhow_article_set, access), &access[index], 1) == (index < 2));
        CHECK(test, article_value_valid(offsetof(knowhow_article_set, flags), &flags[index], 1) == (index < 2));
        CHECK(test, article_value_valid(offsetof(knowhow_article_set, category), &categories[index], 2) == (index < 2));
        CHECK(test, article_value_valid(offsetof(knowhow_article_set, article), &ids[index], 4) == (index < 2));
        CHECK(test, article_value_valid(offsetof(knowhow_article_set, version), &ids[index], 4) == (index < 2));
        CHECK(test, article_value_valid(offsetof(knowhow_article_set, editor), &ids[index], 4) == (index < 2));
    }
}

static bool fixed_valid(const ev_entry *entry, const void *value, size_t bytes) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, value, bytes);
    return evcat_values(entry, payload, entry->fixed_bytes) == EVCAT_VALID;
}

static void t_checks_reads_and_requirements_are_bounded(ctest_t *test) {
    knowhow_checked checked = {.article = 1, .version = 1, .checker = 1, .day = 10957};
    knowhow_read read = {.article = 1, .version = 1, .person = 1};
    knowhow_required_set required = {.article = 1, .editor = 1, .positions = UINT32_MAX, .roles = KNOWHOW_ROLES_ALL};
    CHECK(test, fixed_valid(&knowhow_checked_entry, &checked, sizeof checked));
    checked.day = 47482;
    CHECK(test, !fixed_valid(&knowhow_checked_entry, &checked, sizeof checked));
    CHECK(test, fixed_valid(&knowhow_read_entry, &read, sizeof read));
    read.person = 0;
    CHECK(test, !fixed_valid(&knowhow_read_entry, &read, sizeof read));
    CHECK(test, fixed_valid(&knowhow_required_set_entry, &required, sizeof required));
    required.roles = 4;
    CHECK(test, !fixed_valid(&knowhow_required_set_entry, &required, sizeof required));
}

static void t_links_archives_and_stored_bodies_are_bounded(ctest_t *test) {
    knowhow_linked linked = {.article = 1, .target = 2, .editor = 3, .linked = 1};
    knowhow_archived archived = {.article = 1, .editor = 3, .archived = 1};
    knowhow_body_stored stored = {.article = 1, .version = 1, .bytes = 60000};
    CHECK(test, fixed_valid(&knowhow_linked_entry, &linked, sizeof linked));
    linked.linked = 2;
    CHECK(test, !fixed_valid(&knowhow_linked_entry, &linked, sizeof linked));
    CHECK(test, fixed_valid(&knowhow_archived_entry, &archived, sizeof archived));
    archived.archived = 2;
    CHECK(test, !fixed_valid(&knowhow_archived_entry, &archived, sizeof archived));
    CHECK(test, fixed_valid(&knowhow_body_stored_entry, &stored, sizeof stored));
    stored.bytes = 60001;
    CHECK(test, !fixed_valid(&knowhow_body_stored_entry, &stored, sizeof stored));
}

static void t_a_wanted_version_names_a_person_an_article_and_a_length(ctest_t *test) {
    knowhow_version_wanted wanted = {.ticket = {.conn = 5, .person = 1, .tool = 159, .caller = 3}, .article = 1, .version = 1,
                                     .offset = 60000, .bytes = 60000};
    CHECK(test, fixed_valid(&knowhow_version_wanted_entry, &wanted, sizeof wanted));
    wanted.bytes = 60001;
    CHECK(test, !fixed_valid(&knowhow_version_wanted_entry, &wanted, sizeof wanted));
    wanted.bytes = 0;
    CHECK(test, !fixed_valid(&knowhow_version_wanted_entry, &wanted, sizeof wanted));
    wanted.bytes = 1;
    wanted.offset = 60001;
    CHECK(test, !fixed_valid(&knowhow_version_wanted_entry, &wanted, sizeof wanted));
    wanted.offset = 0;
    wanted.ticket.person = 0;
    CHECK(test, !fixed_valid(&knowhow_version_wanted_entry, &wanted, sizeof wanted));
    wanted.ticket.person = 1;
    wanted.ticket.tool = 160;
    CHECK(test, !fixed_valid(&knowhow_version_wanted_entry, &wanted, sizeof wanted));
}

static void t_a_caption_holds_up_to_512_bytes(ctest_t *test) {
    knowhow_media_attached head = {.article = 1, .media = 9, .editor = 3, .caption_bytes = 512, .attached = 1};
    memset(payload, 'c', sizeof payload);
    memcpy(payload, &head, sizeof head);
    CHECK_EQ_I64(test, evcat_values(&knowhow_media_attached_entry, payload, 16 + 512), EVCAT_VALID);
    head.caption_bytes = 513;
    memcpy(payload, &head, sizeof head);
    CHECK(test, evcat_layout(&knowhow_media_attached_entry, payload, 16 + 513) != EVCAT_VALID);
    head = (knowhow_media_attached){.article = 1, .media = 9, .editor = 3, .attached = 2};
    memcpy(payload, &head, sizeof head);
    CHECK(test, evcat_values(&knowhow_media_attached_entry, payload, 16) != EVCAT_VALID);
}

static void t_create_and_list_words_and_schema(ctest_t *test) {
    CHECK_EQ_STR(test, knowhow_rows[KNOWHOW_TOOL_CREATE].description,
                 "Creates an article of the know-how base (how the venue does things) and gives it a number. Staff and "
                 "owners; an owners-only article needs an owner. Each version's text is also stored for its history. "
                 "Immediate.");
    CHECK_EQ_STR(test, knowhow_rows[KNOWHOW_TOOL_LIST].description,
                 "Lists the articles you may read, oldest first, or newest change first when asked: number | title | "
                 "category | access | version | changed, flagged stale (not checked for 180 days), archived or required "
                 "reading; by category, tag, staleness or what you still must read. Archived articles are listed only "
                 "when asked for. Read-only.");
    CHECK_EQ_STR(test, knowhow_rows[KNOWHOW_TOOL_GET].schema,
                 "{\"type\":\"object\",\"properties\":{\"article\":{\"type\":\"integer\",\"description\":\"The article number.\"},"
                 "\"version\":{\"type\":\"integer\",\"description\":\"An earlier version from get_knowhow_history; the current "
                 "one when left out.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"default\":0,\"description\":\"Where the "
                 "body starts; a long body ends with the offset of its next part.\"},\"piece\":{\"type\":\"integer\",\"minimum\":0,"
                 "\"maximum\":4095,\"description\":\"Start at this step, heading or paragraph, counted from 0; instead of "
                 "offset.\"}},\"required\":[\"article\"],\"additionalProperties\":false}");
    CHECK_EQ_STR(test, knowhow_rows[KNOWHOW_TOOL_LIST].schema,
                 "{\"type\":\"object\",\"properties\":{\"category\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":255},\"tag\":{"
                 "\"type\":\"string\",\"description\":\"Only articles with this tag, ignoring the case of A to Z.\"},\"stale\":{"
                 "\"type\":\"boolean\",\"default\":false,\"description\":\"Only the articles not checked for 180 days or more.\"},"
                 "\"archived\":{\"type\":\"boolean\",\"default\":false,\"description\":\"The archived articles instead of the ones "
                 "in use.\"},\"to_read\":{\"type\":\"boolean\",\"default\":false,\"description\":\"Only required reading you have "
                 "not marked read.\"},\"newest\":{\"type\":\"boolean\",\"default\":false,\"description\":\"Newest change first "
                 "instead of oldest article first.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"default\":0}},"
                 "\"additionalProperties\":false}");
}

CTEST_SUITE("knowhow_entries",
            {"the_catalog_is_house_knowhow_with_its_entries_in_order", t_the_catalog_is_house_knowhow_with_its_entries_in_order},
            {"the_libraries_are_clock_call_declare_and_io", t_the_libraries_are_clock_call_declare_and_io},
            {"the_own_entries_are_internal_consumed_and_sized", t_the_own_entries_are_internal_consumed_and_sized},
            {"the_table_holds_the_thirteen_tools", t_the_table_holds_the_thirteen_tools},
            {"an_article_holds_its_four_texts_up_to_sixty_thousand_bytes",
             t_an_article_holds_its_four_texts_up_to_sixty_thousand_bytes},
            {"article_values_are_bounded_at_their_limits", t_article_values_are_bounded_at_their_limits},
            {"checks_reads_and_requirements_are_bounded", t_checks_reads_and_requirements_are_bounded},
            {"links_archives_and_stored_bodies_are_bounded", t_links_archives_and_stored_bodies_are_bounded},
            {"a_wanted_version_names_a_person_an_article_and_a_length", t_a_wanted_version_names_a_person_an_article_and_a_length},
            {"a_caption_holds_up_to_512_bytes", t_a_caption_holds_up_to_512_bytes},
            {"create_and_list_words_and_schema", t_create_and_list_words_and_schema})
