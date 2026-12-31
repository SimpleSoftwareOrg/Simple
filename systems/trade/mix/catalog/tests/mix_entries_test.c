#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/trade/mix/catalog/mix_catalog.h"

enum { HEAD_BYTES = 32, LINE_BYTES = 36, PAYLOAD_ROOM = 32 + 65 * 36 };

static unsigned char payload[PAYLOAD_ROOM];

static uint32_t receipt_with_lines(uint8_t lines) {
    mix_put_receipt_lines head;
    mix_receipt_line line;
    memset(payload, 0, sizeof payload);
    memset(&head, 0, sizeof head);
    head = (mix_put_receipt_lines){.receipt = 5001, .night = 20462, .complete_utc = 1767992472, .total_cents = 950,
                                   .cash_register = 2, .status = 1, .kind = 1, .flags = 1, .parts = 1, .line_count = lines};
    memcpy(payload, &head, sizeof head);
    memset(&line, 0, sizeof line);
    memcpy(line.inventory, "1001", 4);
    line.quantity_milli = 2000;
    line.unit_cents = 475;
    line.line_cents = 950;
    line.line_status = 1;
    for (uint32_t index = 0; index < lines; index++) memcpy(payload + HEAD_BYTES + index * LINE_BYTES, &line, sizeof line);
    return HEAD_BYTES + (uint32_t)lines * LINE_BYTES;
}

static void t_the_catalog_is_trade_mix_with_its_entry_and_the_libraries(ctest_t *test) {
    static const ev_entry *const listed[MIX_ENTRY_COUNT] = {&mix_put_receipt_lines_entry, &clock_tick_entry, &call_asked_entry,
                                                            &call_reply_entry, &declare_row_entry, &clock_wake_entry,
                                                            &mix_night_sold_entry, &mix_backfill_wanted_entry,
                                                            &mix_entries_set_entry, &mix_scheme_set_entry,
                                                            &mix_free_set_entry};
    CHECK_EQ_STR(test, mix_catalog.name, "trade.mix");
    CHECK_EQ_U64(test, mix_catalog.scope, 1);
    CHECK_EQ_U64(test, mix_catalog.entry_count, 11);
    for (uint16_t index = 0; index < MIX_ENTRY_COUNT; index++) CHECK(test, evcat_entry(&mix_catalog, 4096 + index) == listed[index]);
    CHECK(test, evcat_entry(&mix_catalog, 4096 + MIX_ENTRY_COUNT) == NULL);
    CHECK_EQ_U64(test, MIX_PUT_RECEIPT_LINES, 4096);
    CHECK_EQ_U64(test, MIX_CLOCK_TICK, 4097);
    CHECK_EQ_U64(test, MIX_CALL_ASKED, 4098);
    CHECK_EQ_U64(test, MIX_CALL_REPLY, 4099);
    CHECK_EQ_U64(test, MIX_DECLARE_ROW, 4100);
    CHECK_EQ_U64(test, MIX_CLOCK_WAKE, 4101);
    CHECK_EQ_U64(test, MIX_NIGHT_SOLD, 4102);
    CHECK_EQ_U64(test, MIX_BACKFILL_WANTED, 4103);
    CHECK_EQ_U64(test, MIX_ENTRIES_SET, 4104);
    CHECK_EQ_U64(test, MIX_SCHEME_SET, 4105);
    CHECK_EQ_U64(test, MIX_FREE_SET, 4106);
    CHECK_EQ_U64(test, mix_catalog.library_count, 3);
    CHECK(test, mix_catalog.libraries[0] == &clock_library && mix_catalog.libraries[1] == &call_library);
    CHECK(test, mix_catalog.libraries[2] == &declare_library);
    CHECK_EQ_STR(test, mix_put_receipt_lines_entry.name, "mix.put_receipt_lines");
    CHECK_EQ_U64(test, mix_put_receipt_lines_entry.border, EV_EXTERNAL);
}

static void t_the_table_holds_eight_read_only_sales_tools_and_three_setters(ctest_t *test) {
    static const char *const names[MIX_TOOLS] = {"get_sales_status", "list_sales_receipts", "list_sales_products",
                                                 "list_sales_categories", "list_sales_hours", "backfill_sales_lines",
                                                 "list_sales_attendance", "list_sales_nights", "set_sales_entries",
                                                 "set_sales_scheme", "list_sales_schemes", "set_free_entrances"};
    CHECK_EQ_U64(test, mix_table.tool_count, MIX_TOOLS);
    CHECK_EQ_U64(test, MIX_TOOLS, 12);
    CHECK_EQ_U64(test, MIX_TOOL_COUNT, MIX_TOOLS);
    CHECK_EQ_U64(test, MIX_TOOL_BACKFILL, 5);
    CHECK_EQ_U64(test, MIX_TOOL_ATTENDANCE, 6);
    CHECK_EQ_U64(test, MIX_TOOL_NIGHTS, 7);
    CHECK_EQ_U64(test, MIX_TOOL_ENTRIES, 8);
    CHECK_EQ_U64(test, MIX_TOOL_SET_SCHEME, 9);
    CHECK_EQ_U64(test, MIX_TOOL_SCHEMES, 10);
    CHECK_EQ_U64(test, MIX_TOOL_SET_FREE, 11);
    CHECK(test, mix_table.tools == mix_rows);
    for (uint16_t tool = 0; tool < MIX_TOOLS; tool++) {
        bool setter = tool == MIX_TOOL_BACKFILL || tool == MIX_TOOL_ENTRIES || tool == MIX_TOOL_SET_SCHEME || tool == MIX_TOOL_SET_FREE;
        CHECK_EQ_STR(test, mix_rows[tool].name, names[tool]);
        CHECK_EQ_U64(test, mix_rows[tool].annotations, setter ? DECLARE_IDEMPOTENT : DECLARE_READ_ONLY);
    }
}

static bool backfill_valid(int32_t from_night, int32_t to_night) {
    mix_backfill_wanted wanted = {.from_night = from_night, .to_night = to_night};
    unsigned char bytes[sizeof wanted];
    memcpy(bytes, &wanted, sizeof wanted);
    return evcat_values(&mix_backfill_wanted_entry, bytes, sizeof bytes) == EVCAT_VALID;
}

static void t_a_backfill_request_names_two_nights_in_money_range(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mix_backfill_wanted), 8);
    CHECK_EQ_STR(test, mix_backfill_wanted_entry.name, "mix.backfill_wanted");
    CHECK_EQ_U64(test, mix_backfill_wanted_entry.border, EV_EXTERNAL);
    CHECK(test, backfill_valid(20400, 20491));
    CHECK(test, backfill_valid(10957, 47481));
    CHECK(test, !backfill_valid(20400, 47482));
    CHECK(test, !backfill_valid(10956, 20491));
}

static bool entries_valid(uint8_t count, uint8_t reserved) {
    mix_entries_set entries = {.pos_ids = {701, 702, UINT32_MAX}, .count = count, .reserved = {0, reserved, 0}};
    unsigned char bytes[sizeof entries];
    memcpy(bytes, &entries, sizeof entries);
    if (evcat_layout(&mix_entries_set_entry, bytes, sizeof bytes) != EVCAT_VALID) return false;
    return evcat_values(&mix_entries_set_entry, bytes, sizeof bytes) == EVCAT_VALID;
}

static void t_an_entry_list_holds_at_most_eight_products(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mix_entries_set), 36);
    CHECK_EQ_U64(test, offsetof(mix_entries_set, count), 32);
    CHECK_EQ_STR(test, mix_entries_set_entry.name, "mix.entries_set");
    CHECK_EQ_U64(test, mix_entries_set_entry.border, EV_INTERNAL);
    CHECK(test, entries_valid(0, 0));
    CHECK(test, entries_valid(8, 0));
    CHECK(test, !entries_valid(9, 0));
    CHECK(test, !entries_valid(3, 1));
}

static bool scheme_valid(uint8_t count, int32_t price_cents, uint8_t visitors) {
    unsigned char bytes[sizeof(mix_scheme_set) + 9 * sizeof(mix_scheme_row)] = {0};
    mix_scheme_set head = {.night = 20462, .count = count};
    mix_scheme_row row = {.who = "couple", .pos_id = 701, .price_cents = price_cents, .visitors = visitors};
    uint32_t length = sizeof head + count * sizeof row;
    memcpy(bytes, &head, sizeof head);
    for (uint32_t index = 0; index < count; index++) memcpy(bytes + sizeof head + index * sizeof row, &row, sizeof row);
    if (evcat_layout(&mix_scheme_set_entry, bytes, length) != EVCAT_VALID) return false;
    return evcat_values(&mix_scheme_set_entry, bytes, length) == EVCAT_VALID;
}

static void t_a_scheme_holds_at_most_eight_rows_of_one_to_ten_visitors(ctest_t *test) {
    CHECK_EQ_STR(test, mix_scheme_set_entry.name, "mix.scheme_set");
    CHECK_EQ_U64(test, mix_scheme_set_entry.border, EV_INTERNAL);
    CHECK(test, scheme_valid(0, 0, 0));
    CHECK(test, scheme_valid(8, 2000, 2));
    CHECK(test, !scheme_valid(9, 2000, 2));
    CHECK(test, scheme_valid(1, MIX_SCHEME_ANY_PRICE, 10));
    CHECK(test, !scheme_valid(1, -2, 1));
    CHECK(test, !scheme_valid(1, 100001, 1));
    CHECK(test, !scheme_valid(1, 500, 0));
    CHECK(test, !scheme_valid(1, 500, 11));
}

static void t_a_receipt_holds_zero_to_sixty_four_lines_of_thirty_six_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mix_put_receipt_lines), 32);
    CHECK_EQ_U64(test, sizeof(mix_receipt_line), 36);
    CHECK_EQ_U64(test, evcat_payload_max(&mix_put_receipt_lines_entry), 32 + 64 * 36);
    CHECK_EQ_I64(test, evcat_values(&mix_put_receipt_lines_entry, payload, receipt_with_lines(0)), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&mix_put_receipt_lines_entry, payload, receipt_with_lines(64)), EVCAT_VALID);
    CHECK(test, evcat_layout(&mix_put_receipt_lines_entry, payload, receipt_with_lines(65)) != EVCAT_VALID);
    CHECK(test, evcat_layout(&mix_put_receipt_lines_entry, payload, receipt_with_lines(3) - 36) != EVCAT_VALID);
}

static bool value_valid(size_t offset, const void *value, size_t bytes) {
    uint32_t length = receipt_with_lines(1);
    memcpy(payload + offset, value, bytes);
    return evcat_values(&mix_put_receipt_lines_entry, payload, length) == EVCAT_VALID;
}

static void t_line_values_are_bounded_at_their_limits(ctest_t *test) {
    static const int32_t quantities[] = {1000000, -1000000, 1000001, -1000001};
    static const int32_t units[] = {100000000, -100000000, 100000001, -100000001};
    static const int32_t lines[] = {1000000000, -1000000000, 1000000001, -1000000001};
    size_t line = HEAD_BYTES;
    for (uint32_t index = 0; index < 4; index++) {
        CHECK(test, value_valid(line + offsetof(mix_receipt_line, quantity_milli), &quantities[index], 4) == (index < 2));
        CHECK(test, value_valid(line + offsetof(mix_receipt_line, unit_cents), &units[index], 4) == (index < 2));
        CHECK(test, value_valid(line + offsetof(mix_receipt_line, line_cents), &lines[index], 4) == (index < 2));
    }
}

static void t_head_values_are_bounded_at_their_limits(ctest_t *test) {
    static const int32_t nights[] = {10957, 47481, 10956, 47482};
    static const int32_t totals[] = {1000000000, -1000000000, 1000000001, -1000000001};
    static const uint8_t registers[] = {1, 3, 0, 4};
    static const uint8_t kinds[] = {1, 3, 0, 4};
    static const uint8_t statuses[] = {1, 5, 0, 6};
    for (uint32_t index = 0; index < 4; index++) {
        CHECK(test, value_valid(offsetof(mix_put_receipt_lines, night), &nights[index], 4) == (index < 2));
        CHECK(test, value_valid(offsetof(mix_put_receipt_lines, total_cents), &totals[index], 4) == (index < 2));
        CHECK(test, value_valid(offsetof(mix_put_receipt_lines, cash_register), &registers[index], 1) == (index < 2));
        CHECK(test, value_valid(offsetof(mix_put_receipt_lines, kind), &kinds[index], 1) == (index < 2));
        CHECK(test, value_valid(offsetof(mix_put_receipt_lines, status), &statuses[index], 1) == (index < 2));
    }
}

static void t_parts_flags_and_receipt_are_bounded(ctest_t *test) {
    static const uint8_t line_flags[] = {0, 1, 2, 255};
    static const uint8_t parts[] = {1, 16, 0, 17};
    static const uint8_t part[] = {0, 15, 16, 255};
    static const uint8_t flags[] = {0, 3, 4, 255};
    static const uint32_t receipts[] = {1, UINT32_MAX, 0, 0};
    for (uint32_t index = 0; index < 4; index++) {
        CHECK(test, value_valid(offsetof(mix_put_receipt_lines, parts), &parts[index], 1) == (index < 2));
        CHECK(test, value_valid(offsetof(mix_put_receipt_lines, part), &part[index], 1) == (index < 2));
        CHECK(test, value_valid(offsetof(mix_put_receipt_lines, flags), &flags[index], 1) == (index < 2));
        CHECK(test, value_valid(offsetof(mix_put_receipt_lines, receipt), &receipts[index], 4) == (index < 2));
        CHECK(test, value_valid(HEAD_BYTES + offsetof(mix_receipt_line, line_flags), &line_flags[index], 1) == (index < 2));
    }
}

static bool free_raw_valid(const mix_free_set *head, uint32_t length) {
    unsigned char bytes[MIX_FREE_SET_BYTES + MIX_FREE_REASON_MAX + 2] = {0};
    memcpy(bytes, head, sizeof *head);
    if (length > sizeof *head) memset(bytes + sizeof *head, 'x', length - sizeof *head);
    if (evcat_layout(&mix_free_set_entry, bytes, length) != EVCAT_VALID) return false;
    return evcat_values(&mix_free_set_entry, bytes, length) == EVCAT_VALID;
}

static bool free_valid(int32_t night, uint16_t people, uint8_t reason_bytes, uint8_t reserved) {
    mix_free_set head = {.night = night, .people = people, .reason_bytes = reason_bytes, .reserved = reserved};
    return free_raw_valid(&head, (uint32_t)sizeof head + reason_bytes);
}

static void t_free_entrances_bound_night_people_and_reason(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mix_free_set), 8);
    CHECK_EQ_STR(test, mix_free_set_entry.name, "mix.free_set");
    CHECK_EQ_U64(test, mix_free_set_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, mix_free_set_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, mix_free_set_entry.tail_max_bytes, 200);
    CHECK(test, free_valid(10957, 0, 0, 0) && free_valid(47481, 2000, 200, 0));
    CHECK(test, !free_valid(10956, 1, 0, 0) && !free_valid(47482, 1, 0, 0));
    CHECK(test, !free_valid(20462, 2001, 0, 0) && !free_valid(20462, 1, 201, 0) && !free_valid(20462, 1, 0, 1));
}

static void t_free_entrances_refuse_a_tail_of_another_length(ctest_t *test) {
    mix_free_set zero_note = {.night = 20462, .people = 1, .reason_bytes = 0};
    mix_free_set two_note = {.night = 20462, .people = 1, .reason_bytes = 2};
    mix_free_set full_note = {.night = 20462, .people = 1, .reason_bytes = MIX_FREE_REASON_MAX};
    CHECK(test, !free_raw_valid(&zero_note, MIX_FREE_SET_BYTES - 1u) && !free_raw_valid(&zero_note, MIX_FREE_SET_BYTES + 1u));
    CHECK(test, !free_raw_valid(&two_note, MIX_FREE_SET_BYTES) && !free_raw_valid(&full_note, MIX_FREE_SET_BYTES + MIX_FREE_REASON_MAX + 1u));
}

CTEST_SUITE("mix_entries",
            {"the_catalog_is_trade_mix_with_its_entry_and_the_libraries", t_the_catalog_is_trade_mix_with_its_entry_and_the_libraries},
            {"the_table_holds_eight_read_only_sales_tools_and_three_setters", t_the_table_holds_eight_read_only_sales_tools_and_three_setters},
            {"a_backfill_request_names_two_nights_in_money_range", t_a_backfill_request_names_two_nights_in_money_range},
            {"an_entry_list_holds_at_most_eight_products", t_an_entry_list_holds_at_most_eight_products},
            {"a_scheme_holds_at_most_eight_rows_of_one_to_ten_visitors", t_a_scheme_holds_at_most_eight_rows_of_one_to_ten_visitors},
            {"free_entrances_bound_night_people_and_reason", t_free_entrances_bound_night_people_and_reason},
            {"free_entrances_refuse_a_tail_of_another_length", t_free_entrances_refuse_a_tail_of_another_length},
            {"a_receipt_holds_zero_to_sixty_four_lines_of_thirty_six_bytes",
             t_a_receipt_holds_zero_to_sixty_four_lines_of_thirty_six_bytes},
            {"line_values_are_bounded_at_their_limits", t_line_values_are_bounded_at_their_limits},
            {"head_values_are_bounded_at_their_limits", t_head_values_are_bounded_at_their_limits},
            {"parts_flags_and_receipt_are_bounded", t_parts_flags_and_receipt_are_bounded})
