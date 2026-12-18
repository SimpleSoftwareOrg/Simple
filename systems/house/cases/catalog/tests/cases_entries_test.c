#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/house/cases/catalog/cases_catalog.h"

enum { CASE_BYTES = 48, PAYLOAD_ROOM = 104 + 32001 };

static unsigned char payload[PAYLOAD_ROOM];

static const ev_entry *const listed[CASES_ENTRY_COUNT] = {
    &cases_case_set_entry,    &cases_related_entry,    &cases_person_set_entry,  &cases_person_role_entry,
    &cases_entry_added_entry, &cases_action_set_entry, &cases_action_done_entry, &cases_outcome_set_entry,
    &cases_access_set_entry,  &cases_viewed_entry,     &cases_erased_entry,      &cases_exported_entry,
    &clock_tick_entry,        &call_asked_entry,       &call_reply_entry,        &declare_row_entry,
    &clock_wake_entry,        &cases_media_set_entry,  &cases_media_seen_entry,  &cases_upload_opened_entry,
    &cases_rights_changed_entry, &upload_asked_entry,  &upload_finished_entry,   &upload_answer_entry,
    &upload_serve_entry,      &upload_sent_entry,      &upload_revoked_entry,    &upload_sweep_entry,
    &cases_article_upload_entry, &cases_media_removed_entry, &upload_article_asked_entry};

static const uint16_t own_at[CASES_OWN_COUNT] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 17, 18, 19, 20, 28, 29};

static const char *const own_names[CASES_OWN_COUNT] = {
    "cases.case_set",   "cases.related",     "cases.person_set", "cases.person_role", "cases.entry_added", "cases.action_set",
    "cases.action_done", "cases.outcome_set", "cases.access_set", "cases.viewed",      "cases.erased",      "cases.exported",
    "cases.media_set",  "cases.media_seen",  "cases.upload_opened", "cases.rights_changed",
    "cases.article_upload", "cases.media_removed"};

static const uint32_t own_bytes[CASES_OWN_COUNT] = {48, 16, 32, 16, 56, 24, 16, 104, 20, 32, 16, 48, 56, 24, 32, 8, 32, 12};

static const uint32_t own_most[CASES_OWN_COUNT] = {48 + 16160, 16, 32 + 4064, 16, 56 + 32000, 24 + 500,
                                                   16 + 2000,  104 + 320, 20, 32, 16 + 512, 48, 56 + 2048, 24, 32, 8, 32, 12};

static const ev_use own_use[CASES_OWN_COUNT] = {EV_CONSUMED,      EV_RECORDED_ONLY, EV_RECORDED_ONLY, EV_RECORDED_ONLY,
                                                EV_RECORDED_ONLY, EV_RECORDED_ONLY, EV_RECORDED_ONLY, EV_RECORDED_ONLY,
                                                EV_CONSUMED,      EV_RECORDED_ONLY, EV_CONSUMED,      EV_RECORDED_ONLY,
                                                EV_CONSUMED,      EV_CONSUMED,      EV_CONSUMED,      EV_CONSUMED,
                                                EV_CONSUMED,      EV_CONSUMED};

static const char *const tool_names[CASES_TOOLS] = {
    "open_case",      "get_case",          "list_cases",      "grant_case_access", "revoke_case_access", "get_cases_status",
    "set_case_person", "get_case_person",  "list_case_people", "set_case_role",    "relate_cases",       "add_case_entry",
    "list_case_entries", "set_case_action", "complete_case_action", "set_case_outcome", "list_case_bans",
    "get_case_audit", "erase_case_data"};

static const uint32_t tool_annotations[CASES_TOOLS] = {0, DECLARE_READ_ONLY, DECLARE_READ_ONLY, 0, 0, DECLARE_READ_ONLY,
                                                       0, DECLARE_READ_ONLY, DECLARE_READ_ONLY, 0, 0, 0,
                                                       DECLARE_READ_ONLY, 0, 0, 0, DECLARE_READ_ONLY,
                                                       DECLARE_READ_ONLY, DECLARE_DESTRUCTIVE};

static void t_the_catalog_is_house_cases_with_its_entries_in_order(ctest_t *test) {
    CHECK_EQ_STR(test, cases_catalog.name, "house.cases");
    CHECK_EQ_U64(test, cases_catalog.scope, 2);
    CHECK_EQ_U64(test, cases_catalog.entry_count, 31);
    for (uint16_t index = 0; index < 31; index++) CHECK(test, evcat_entry(&cases_catalog, 8192 + index) == listed[index]);
    CHECK(test, evcat_entry(&cases_catalog, 8192 + 31) == NULL);
    CHECK_EQ_U64(test, CASES_CASE_SET, 8192);
    CHECK_EQ_U64(test, CASES_EXPORTED, 8203);
    CHECK_EQ_U64(test, CASES_CLOCK_TICK, 8204);
    CHECK_EQ_U64(test, CASES_CALL_REPLY, 8206);
    CHECK_EQ_U64(test, CASES_CLOCK_WAKE, 8208);
    CHECK_EQ_U64(test, CASES_UPLOAD_OPENED, 8211);
    CHECK_EQ_U64(test, CASES_UPLOAD_SWEEP, 8219);
    CHECK_EQ_U64(test, CASES_UPLOAD_ARTICLE_ASKED, 8222);
}

static void t_the_libraries_are_the_four_of_the_drivers(ctest_t *test) {
    CHECK_EQ_U64(test, cases_catalog.library_count, 4);
    CHECK(test, cases_catalog.libraries[0] == &clock_library);
    CHECK(test, cases_catalog.libraries[1] == &call_library);
    CHECK(test, cases_catalog.libraries[2] == &declare_library);
    CHECK(test, cases_catalog.libraries[3] == &upload_library);
}

static void t_only_the_removal_of_the_own_entries_leaves_the_subsystem(ctest_t *test) {
    for (uint16_t index = 0; index < CASES_OWN_COUNT; index++) {
        const ev_entry *entry = listed[own_at[index]];
        CHECK_EQ_STR(test, entry->name, own_names[index]);
        CHECK_EQ_I64(test, entry->border, entry == &cases_media_removed_entry ? EV_EXTERNAL : EV_INTERNAL);
        CHECK_EQ_I64(test, entry->use, own_use[index]);
        CHECK_EQ_U64(test, entry->fixed_bytes, own_bytes[index]);
        CHECK_EQ_U64(test, evcat_payload_max(entry), own_most[index]);
    }
}

static void t_the_table_holds_the_nineteen_tools(ctest_t *test) {
    CHECK_EQ_U64(test, cases_table.tool_count, 19);
    CHECK(test, cases_table.tools == cases_rows);
    for (uint32_t tool = 0; tool < 17; tool++) {
        CHECK_EQ_STR(test, cases_rows[tool].name, tool_names[tool]);
        CHECK_EQ_U64(test, cases_rows[tool].annotations, tool_annotations[tool]);
        CHECK(test, strstr(cases_rows[tool].schema, "\"action\":") == NULL);
    }
}

static uint32_t case_with(uint16_t title, uint16_t description) {
    cases_case_set head = {.case_id = 7, .number = 2026001, .editor = 3, .status = 1, .place = 1, .reason = 1,
                           .title_bytes = title, .description_bytes = description};
    memset(payload, 'a', sizeof payload);
    memcpy(payload, &head, sizeof head);
    return CASE_BYTES + (uint32_t)title + description;
}

static void t_a_case_holds_a_title_and_a_description_up_to_their_limits(ctest_t *test) {
    CHECK_EQ_I64(test, evcat_values(&cases_case_set_entry, payload, case_with(1, 0)), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&cases_case_set_entry, payload, case_with(160, 16000)), EVCAT_VALID);
    CHECK(test, evcat_layout(&cases_case_set_entry, payload, case_with(160, 16001)) != EVCAT_VALID);
    CHECK(test, evcat_values(&cases_case_set_entry, payload, case_with(0, 5)) != EVCAT_VALID);
    CHECK(test, evcat_values(&cases_case_set_entry, payload, case_with(161, 0)) != EVCAT_VALID);
    CHECK(test, evcat_layout(&cases_case_set_entry, payload, case_with(1, 4) - 1u) != EVCAT_VALID);
}

static bool case_value_valid(size_t offset, const void *value, size_t bytes) {
    uint32_t length = case_with(4, 0);
    memcpy(payload + offset, value, bytes);
    return evcat_values(&cases_case_set_entry, payload, length) == EVCAT_VALID;
}

static void t_case_values_are_bounded_at_their_limits(ctest_t *test) {
    static const uint8_t statuses[] = {1, 4, 0, 5};
    static const uint8_t places[] = {1, 2, 0, 3};
    static const uint8_t reasons[] = {1, 2, 0, 3};
    static const uint32_t numbers[] = {2000001, 2099999, 2000000, 2100000};
    static const int32_t nights[] = {0, 47481, -1, 47482};
    static const uint32_t ids[] = {1, UINT32_MAX, 0, 0};
    for (uint32_t index = 0; index < 4; index++) {
        CHECK(test, case_value_valid(offsetof(cases_case_set, status), &statuses[index], 1) == (index < 2));
        CHECK(test, case_value_valid(offsetof(cases_case_set, place), &places[index], 1) == (index < 2));
        CHECK(test, case_value_valid(offsetof(cases_case_set, reason), &reasons[index], 1) == (index < 2));
        CHECK(test, case_value_valid(offsetof(cases_case_set, number), &numbers[index], 4) == (index < 2));
        CHECK(test, case_value_valid(offsetof(cases_case_set, night), &nights[index], 4) == (index < 2));
        CHECK(test, case_value_valid(offsetof(cases_case_set, case_id), &ids[index], 4) == (index < 2));
        CHECK(test, case_value_valid(offsetof(cases_case_set, editor), &ids[index], 4) == (index < 2));
    }
}

static bool fixed_valid(const ev_entry *entry, const void *value, size_t bytes) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, value, bytes);
    return evcat_values(entry, payload, entry->fixed_bytes) == EVCAT_VALID;
}

static void t_a_grant_names_a_case_a_person_a_level_and_an_end_day(ctest_t *test) {
    cases_access_set grant = {.case_id = 1, .person = 1, .editor = 1, .end_day = 47481, .level = 2};
    CHECK(test, fixed_valid(&cases_access_set_entry, &grant, sizeof grant));
    grant.level = 3;
    CHECK(test, !fixed_valid(&cases_access_set_entry, &grant, sizeof grant));
    grant.level = 0;
    grant.end_day = 47482;
    CHECK(test, !fixed_valid(&cases_access_set_entry, &grant, sizeof grant));
    grant.end_day = 0;
    CHECK(test, fixed_valid(&cases_access_set_entry, &grant, sizeof grant));
    grant.person = 0;
    CHECK(test, !fixed_valid(&cases_access_set_entry, &grant, sizeof grant));
}

static void t_a_file_request_names_one_of_six_acts(ctest_t *test) {
    cases_media_seen seen = {.conn = 1, .why = CASES_WHY_NO_FILE};
    for (uint8_t act = 0; act < 8u; act++) {
        seen.act = act;
        CHECK(test, fixed_valid(&cases_media_seen_entry, &seen, sizeof seen) == (act >= CASES_MEDIA_OPEN && act <= CASES_MEDIA_ORIGINAL));
    }
}

static void t_a_view_record_names_an_action_an_outcome_and_a_caller(ctest_t *test) {
    cases_viewed seen = {.conn = UINT64_MAX, .person = 0, .action = 20, .outcome = 4, .caller = 3};
    CHECK(test, fixed_valid(&cases_viewed_entry, &seen, sizeof seen));
    seen.action = 21;
    CHECK(test, !fixed_valid(&cases_viewed_entry, &seen, sizeof seen));
    seen.action = 0;
    CHECK(test, !fixed_valid(&cases_viewed_entry, &seen, sizeof seen));
    seen.action = 1;
    seen.outcome = 5;
    CHECK(test, !fixed_valid(&cases_viewed_entry, &seen, sizeof seen));
    seen.outcome = 0;
    CHECK(test, !fixed_valid(&cases_viewed_entry, &seen, sizeof seen));
    seen.outcome = 1;
    seen.caller = 4;
    CHECK(test, !fixed_valid(&cases_viewed_entry, &seen, sizeof seen));
}

static void t_profiles_roles_and_relations_are_bounded(ctest_t *test) {
    cases_person_role role = {.case_id = 1, .profile = 1, .editor = 1, .role = 5};
    cases_related related = {.case_id = 1, .other = 2, .editor = 1, .related = 1};
    cases_person_set head = {.profile = 1, .editor = 1, .alias_bytes = 64, .description_bytes = 3000, .contacts_bytes = 1000,
                             .photo_count = 4};
    CHECK(test, fixed_valid(&cases_person_role_entry, &role, sizeof role));
    role.role = 6;
    CHECK(test, !fixed_valid(&cases_person_role_entry, &role, sizeof role));
    CHECK(test, fixed_valid(&cases_related_entry, &related, sizeof related));
    related.related = 2;
    CHECK(test, !fixed_valid(&cases_related_entry, &related, sizeof related));
    memset(payload, 'p', sizeof payload);
    memcpy(payload, &head, sizeof head);
    CHECK_EQ_I64(test, evcat_values(&cases_person_set_entry, payload, 32 + 4064), EVCAT_VALID);
    head.photo_count = 5;
    memcpy(payload, &head, sizeof head);
    CHECK(test, evcat_values(&cases_person_set_entry, payload, 32 + 4064) != EVCAT_VALID);
    head = (cases_person_set){.profile = 1, .editor = 1, .alias_bytes = 0};
    memcpy(payload, &head, sizeof head);
    CHECK(test, evcat_values(&cases_person_set_entry, payload, 32) != EVCAT_VALID);
}

static void t_entries_actions_and_outcomes_are_bounded(ctest_t *test) {
    cases_entry_added entry = {.case_id = 1, .entry = 1, .recorder = 1, .source = 5, .media_count = 8};
    cases_action_done done = {.case_id = 1, .action = 1, .editor = 1, .done = 1};
    cases_outcome_set outcome = {.case_id = 1, .profile = 1, .editor = 1, .day = 10957, .outcome = 4, .ban_scope = 2,
                                 .series_count = 4};
    CHECK(test, fixed_valid(&cases_entry_added_entry, &entry, sizeof entry));
    entry.media_count = 9;
    CHECK(test, !fixed_valid(&cases_entry_added_entry, &entry, sizeof entry));
    entry.media_count = 0;
    entry.source = 0;
    CHECK(test, !fixed_valid(&cases_entry_added_entry, &entry, sizeof entry));
    CHECK(test, fixed_valid(&cases_action_done_entry, &done, sizeof done));
    done.done = 2;
    CHECK(test, !fixed_valid(&cases_action_done_entry, &done, sizeof done));
    CHECK(test, fixed_valid(&cases_outcome_set_entry, &outcome, sizeof outcome));
    outcome.series_count = 5;
    CHECK(test, !fixed_valid(&cases_outcome_set_entry, &outcome, sizeof outcome));
    outcome.series_count = 0;
    outcome.day = 10956;
    CHECK(test, !fixed_valid(&cases_outcome_set_entry, &outcome, sizeof outcome));
}

static void t_an_erase_needs_a_reason_of_at_most_512_bytes(ctest_t *test) {
    cases_erased head = {.target = 1, .editor = 1, .target_kind = 2, .reason_bytes = 512};
    memset(payload, 'r', sizeof payload);
    memcpy(payload, &head, sizeof head);
    CHECK_EQ_I64(test, evcat_values(&cases_erased_entry, payload, 16 + 512), EVCAT_VALID);
    head.reason_bytes = 0;
    memcpy(payload, &head, sizeof head);
    CHECK(test, evcat_values(&cases_erased_entry, payload, 16) != EVCAT_VALID);
    head.reason_bytes = 1;
    head.target_kind = 3;
    memcpy(payload, &head, sizeof head);
    CHECK(test, evcat_values(&cases_erased_entry, payload, 17) != EVCAT_VALID);
}

static void t_an_item_lists_one_hash_for_each_of_its_parts(ctest_t *test) {
    cases_media_set item = {.bytes = 5, .media = 1, .owner = 1, .editor = 1, .owner_kind = 2, .scope = 3, .type = 7, .parts = 64};
    memset(payload, 'h', sizeof payload);
    memcpy(payload, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&cases_media_set_entry, payload, 56 + 2048), EVCAT_VALID);
    CHECK(test, evcat_layout(&cases_media_set_entry, payload, 56 + 2016) != EVCAT_VALID);
    item.parts = 0;
    memcpy(payload, &item, sizeof item);
    CHECK(test, evcat_values(&cases_media_set_entry, payload, 56) != EVCAT_VALID);
    item.parts = 1;
    item.type = 8;
    memcpy(payload, &item, sizeof item);
    CHECK(test, evcat_values(&cases_media_set_entry, payload, 88) != EVCAT_VALID);
}

static void t_a_file_request_names_what_was_asked_and_why(ctest_t *test) {
    cases_media_seen seen = {.act = 5, .why = 9};
    cases_upload_opened opened = {.upload = 1, .owner = 1, .person = 1, .owner_kind = 1, .scope = 1, .kind = 2, .parts = 64};
    CHECK(test, fixed_valid(&cases_media_seen_entry, &seen, sizeof seen));
    seen.why = 10;
    CHECK(test, !fixed_valid(&cases_media_seen_entry, &seen, sizeof seen));
    CHECK(test, fixed_valid(&cases_upload_opened_entry, &opened, sizeof opened));
    opened.parts = 65;
    CHECK(test, !fixed_valid(&cases_upload_opened_entry, &opened, sizeof opened));
    opened.parts = 1;
    opened.person = 0;
    CHECK(test, !fixed_valid(&cases_upload_opened_entry, &opened, sizeof opened));
}

CTEST_SUITE("cases_entries",
            {"the_catalog_is_house_cases_with_its_entries_in_order", t_the_catalog_is_house_cases_with_its_entries_in_order},
            {"the_libraries_are_the_four_of_the_drivers", t_the_libraries_are_the_four_of_the_drivers},
            {"only_the_removal_of_the_own_entries_leaves_the_subsystem", t_only_the_removal_of_the_own_entries_leaves_the_subsystem},
            {"the_table_holds_the_nineteen_tools", t_the_table_holds_the_nineteen_tools},
            {"a_case_holds_a_title_and_a_description_up_to_their_limits",
             t_a_case_holds_a_title_and_a_description_up_to_their_limits},
            {"case_values_are_bounded_at_their_limits", t_case_values_are_bounded_at_their_limits},
            {"a_grant_names_a_case_a_person_a_level_and_an_end_day", t_a_grant_names_a_case_a_person_a_level_and_an_end_day},
            {"a_file_request_names_one_of_six_acts", t_a_file_request_names_one_of_six_acts},
            {"a_view_record_names_an_action_an_outcome_and_a_caller", t_a_view_record_names_an_action_an_outcome_and_a_caller},
            {"profiles_roles_and_relations_are_bounded", t_profiles_roles_and_relations_are_bounded},
            {"entries_actions_and_outcomes_are_bounded", t_entries_actions_and_outcomes_are_bounded},
            {"an_erase_needs_a_reason_of_at_most_512_bytes", t_an_erase_needs_a_reason_of_at_most_512_bytes},
            {"an_item_lists_one_hash_for_each_of_its_parts", t_an_item_lists_one_hash_for_each_of_its_parts},
            {"a_file_request_names_what_was_asked_and_why", t_a_file_request_names_what_was_asked_and_why})
