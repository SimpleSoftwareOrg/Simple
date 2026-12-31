#include <stdio.h>
#include <string.h>

#include "apps/club/face/face_collect_money.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/face_money_stage.h"
#include "apps/club/face/tests/say_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/sim/testfit/testfit.h"
#include "lib/view/screenframe/screenframe.h"
#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

enum {
    CHECK_NIGHT = SHEET_KIT_NIGHT,
    CHECK_ARENA_BYTES = 4096,
    CHECK_JSON_BYTES = 32768,
    CHECK_SPARE = 1400,
    CHECK_SALE_TYPE = 5,
    CHECK_AT_2310 = 40200,
    CHECK_AT_2341 = 42060,
    CHECK_AT_0012 = 43920,
    CHECK_AT_0105 = 47100,
    CHECK_MANY_GROUPS = 15,
    CHECK_TWELVE = VIEW_CARD_SHEET_GROUPS_MAX,
    CHECK_SHAPE_MISSING = 2,
    CHECK_SHAPE_EXTRA = 3
};

static const char CHECK_EVERY[] = "Every card payment is in the till.";
static const char CHECK_ENTER[] = "Enter these as card payments in the till.";
static const char CHECK_EXTRA_HEAD[] = "In the till, but not at the bank";
static const char CHECK_MISSING_LINE[] = "3 \xC3\x97 10.00\xC2\xA0\xE2\x82\xAC \xC2\xB7 23:41, 00:12, 01:05";
static const char CHECK_EXTRA_LINE[] = "2 \xC3\x97 9.00\xC2\xA0\xE2\x82\xAC \xC2\xB7 23:10, 23:11";

static void clear_books(void) {
    memset(sheet_kit_bank(), 0, sizeof(money_bank_bank));
    memset(sheet_kit_sales(), 0, sizeof(money_sales_shared_sales));
}

static int64_t check_moment(int64_t offset_s) {
    return eutime_night_start_utc(CHECK_NIGHT, MONEY_BANK_UTC_OFFSET_S) + offset_s;
}

static void add_bank_night(int64_t delta) {
    money_bank_bank *bank = sheet_kit_bank();
    if (bank->n_nights == 0) {
        bank->night[0] = (money_bank_night){.night = CHECK_NIGHT};
        bank->n_nights = 1;
    }
    bank->night[0].sales++;
    bank->night[0].amount_cents += delta;
}

static void add_sale(uint32_t number, int64_t offset_s, int32_t cents) {
    money_bank_bank *bank = sheet_kit_bank();
    uint32_t slot = bank->kept_next % MONEY_BANK_KEPT_CAP;
    bank_cardpay_sale sale = {.ins_utc = check_moment(offset_s), .night = CHECK_NIGHT, .amount_cents = cents,
                              .status = BANK_SALE_FINISHED, .type = CHECK_SALE_TYPE, .flags = BANK_SALE_TILL};
    memcpy(sale.sale_id, &number, sizeof number);
    sale.sale_id[sizeof number] = 1u;
    bank->kept[slot] = sale;
    bank->kept_next = (slot + 1u) % MONEY_BANK_KEPT_CAP;
    if (bank->n_kept < MONEY_BANK_KEPT_CAP) bank->n_kept++;
    add_bank_night(cents);
}

static void add_sales_night(int64_t delta) {
    money_sales_shared_sales *sales = sheet_kit_sales();
    if (sales->n_nights == 0) {
        sales->nights[0] = (money_sales_shared_night){.night = CHECK_NIGHT, .source = MONEY_SOURCE_RECEIPTS};
        sales->n_nights = 1;
    }
    sales->nights[0].receipts++;
    sales->nights[0].card_cents += delta;
}

static void add_receipt(uint32_t number, int64_t offset_s, int32_t cents) {
    money_sales_shared_sales *sales = sheet_kit_sales();
    uint32_t slot = sales->kept_next % MONEY_SALES_SHARED_KEPT_CAP;
    money_sales_shared_kept receipt = {.receipt = number, .night = CHECK_NIGHT, .complete_utc = check_moment(offset_s),
                                       .card_cents = cents, .reg = MONEY_REG_BAR, .status = MONEY_RECEIPT_COMPLETE,
                                       .kind = MONEY_RECEIPT_SALE};
    sales->kept[slot] = receipt;
    sales->kept_next = (slot + 1u) % MONEY_SALES_SHARED_KEPT_CAP;
    if (sales->n_kept < MONEY_SALES_SHARED_KEPT_CAP) sales->n_kept++;
    add_sales_night(cents);
}

static void mark_final(void) {
    int64_t end_utc = eutime_night_start_utc(CHECK_NIGHT + 1, MONEY_BANK_UTC_OFFSET_S);
    sheet_kit_bank()->taken_up_to_utc = end_utc;
    sheet_kit_sales()->taken_up_to_utc = end_utc;
}

static face_day_kit *check_kit(const may_person *person, uint32_t width) {
    face_day_kit *kit = face_day_kit_begin("till_check");
    face_money_stage_begin();
    clear_books();
    kit->has_money = true;
    kit->night = core_str_from_cstr("2027-01-16");
    kit->ask.wide = width;
    kit->ask.address = core_str_from_cstr("/night/2027-01-16");
    kit->person = *person;
    return kit;
}

static may_person area_person(uint16_t area) {
    may_person person = {.person = STAGE_BORIS, .flags = MAY_IS_ACTIVE, .count = 1};
    person.rights[0] = (may_right){.area = area, .level = MAY_SEE};
    return person;
}

static const may_person OWNER_PERSON = {.person = STAGE_ANNA, .flags = MAY_IS_ACTIVE | MAY_IS_OWNER};
static const may_person PLAIN_PERSON = {.person = STAGE_BORIS + 1, .flags = MAY_IS_ACTIVE};

static bool collect_check(bool owner, bool viewer, face_day_answer *answer) {
    static unsigned char place[ROWS_TAIL_MAX];
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char arena_bytes[CHECK_ARENA_BYTES];
    static face_day_scratch scratch;
    core_arena_t arena;
    const json_value_t *arguments = NULL;
    const face_day_from from = {.state = face_money_stage_state, .scratch = &scratch};
    face_day_ask ask = {.look = &club_look_bank_card_check, .owner = owner,
                        .viewer = viewer, .now_utc = 1800000000};
    if (!core_arena_init(&arena, arena_bytes, sizeof arena_bytes)) return false;
    if (json_parse(&arena, core_str_from_cstr("{\"night\":\"2027-01-16\"}"), NULL,
                   (json_output_t){&arguments, NULL}) != JSON_OK) return false;
    ask.arguments = arguments;
    *answer = (face_day_answer){.place = place, .capacity = sizeof place};
    return face_collect_day(&from, &ask, answer);
}

static core_str_t word_as_is(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static void open_check(json_writer_t *writer) {
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("check"));
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("rows"));
    json_w_begin_array(writer);
}

static const char *check_data_json(const face_day_answer *answer) {
    static char out_bytes[CHECK_JSON_BYTES];
    static char word_place[128];
    const rows_words words = {.place = word_place, .capacity = sizeof word_place, .shown = word_as_is,
                              .broken = core_str_from_cstr("BROKEN")};
    core_buf_t out;
    json_writer_t writer;
    rows_data data;
    rows_place row = {0};
    if (!rows_data_open(&data, answer->place, answer->bytes, &view_card_check_table)) return "bad open";
    if (!rows_data_next(&data, &row)) return "{\"check\":{\"rows\":[]}}";
    if (!core_buf_init(&out, out_bytes, sizeof out_bytes) || !json_w_init(&writer, &out)) return "no room";
    open_check(&writer);
    if (!rows_data_write(&data, row, &words, &writer)) return "bad write";
    json_w_end_array(&writer);
    json_w_end_object(&writer);
    json_w_end_object(&writer);
    return json_w_done(&writer) ? core_buf_cstr(&out) : "not done";
}

static const char *drawn_words(ctest_t *test, const face_day_answer *answer) {
    const screenfile_block *block = face_day_kit_read("till_check", SCREENFILE_WIDE);
    const char *data = check_data_json(answer);
    CHECK(test, block != NULL);
    return block == NULL ? "" : say_kit_said(block->drawn.document, data);
}

static void seed_missing_and_extra(void) {
    add_sale(1, CHECK_AT_2310, 12500);
    add_receipt(1, CHECK_AT_2310, 12500);
    add_sale(2, CHECK_AT_0105, 1000);
    add_sale(3, CHECK_AT_2341, 1000);
    add_sale(4, CHECK_AT_0012, 1000);
    add_receipt(2, CHECK_AT_2310, 900);
    add_receipt(3, CHECK_AT_2310 + 60, 900);
    mark_final();
}

static void t_check_table_is_open_and_without_totals(ctest_t *test) {
    for (uint32_t index = 0; index < view_card_check_table.column_count; index++) {
        const char *name = view_card_check_table.columns[index].name;
        CHECK_EQ_U64(test, view_card_check_table.columns[index].class, ROWS_CLASS_OPEN);
        CHECK(test, strstr(name, "viva_cents") == NULL && strstr(name, "receipts_cents") == NULL);
        CHECK(test, strstr(name, "missing_cents") == NULL && strstr(name, "extra_cents") == NULL);
        CHECK(test, strstr(name, "missing_count") == NULL && strstr(name, "extra_count") == NULL);
    }
}

static void t_check_is_read_by_owners_alone(ctest_t *test) {
    may_person night = area_person(PEOPLE_AREA_NIGHT);
    may_asking asking = {.person = &night, .now_s = 1800000000, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    CHECK(test, rows_table_sound(&view_card_check_table) && rows_table_facts(&view_card_check_table));
    CHECK(test, rows_table_ids(&view_card_check_table, 1) && rows_table_ids(&view_card_check_table, 2));
    CHECK(test, rows_table_ids(&view_card_check_table, 3));
    CHECK(test, !may_decide(&front_needs, &asking, core_str_from_cstr("bank.card_check")).allowed);
    asking.person = &OWNER_PERSON;
    CHECK(test, may_decide(&front_needs, &asking, core_str_from_cstr("bank.card_check")).allowed);
}

static void t_four_situations_are_drawn_in_plain_english(ctest_t *test) {
    face_day_answer answer;
    const char *said;
    clear_books();
    add_sale(1, CHECK_AT_2310, 12500);
    add_receipt(1, CHECK_AT_2310, 12500);
    mark_final();
    CHECK(test, collect_check(true, false, &answer));
    CHECK_EQ_STR(test, drawn_words(test, &answer), CHECK_EVERY);
    clear_books();
    seed_missing_and_extra();
    CHECK(test, collect_check(true, false, &answer));
    said = drawn_words(test, &answer);
    CHECK(test, strstr(said, CHECK_MISSING_LINE) != NULL && strstr(said, CHECK_ENTER) != NULL);
    CHECK(test, strstr(said, CHECK_EXTRA_HEAD) != NULL && strstr(said, CHECK_EXTRA_LINE) != NULL);
    CHECK(test, strstr(said, CHECK_EVERY) == NULL);
}

static void check_incomplete(ctest_t *test, const char *expected) {
    face_day_answer answer;
    const char *said;
    CHECK(test, collect_check(true, false, &answer));
    said = drawn_words(test, &answer);
    CHECK(test, strstr(said, expected) != NULL && strstr(said, CHECK_EVERY) == NULL);
}

static void t_incomplete_facts_never_say_all_payments_are_in(ctest_t *test) {
    clear_books();
    add_sale(1, CHECK_AT_2310, 1000);
    sheet_kit_sales()->taken_up_to_utc = eutime_night_start_utc(CHECK_NIGHT + 1, MONEY_BANK_UTC_OFFSET_S);
    check_incomplete(test, "Card terminal payments have not been read yet.");
    sheet_kit_bank()->taken_up_to_utc = check_moment(CHECK_AT_2310);
    check_incomplete(test, "Card terminal payments are not all in yet.");
    clear_books();
    add_sale(1, CHECK_AT_2310, 1000);
    sheet_kit_bank()->taken_up_to_utc = eutime_night_start_utc(CHECK_NIGHT + 1, MONEY_BANK_UTC_OFFSET_S);
    check_incomplete(test, "Till receipts have not been read yet.");
    sheet_kit_sales()->nights[0] = (money_sales_shared_night){.night = CHECK_NIGHT, .source = MONEY_SOURCE_TOTALS};
    sheet_kit_sales()->n_nights = 1;
    check_incomplete(test, "Only totals are kept for this night, not each receipt.");
}

static void t_truncated_night_is_flagged_and_not_complete(ctest_t *test) {
    face_day_answer answer;
    const char *said;
    clear_books();
    for (uint32_t index = 1; index <= CARDPAY_NIGHT_SALES_MAX; index++) {
        add_sale(index, index, 500);
        add_receipt(index, index, 500);
    }
    add_sale(CARDPAY_NIGHT_SALES_MAX + 1u, CARDPAY_NIGHT_SALES_MAX + 1, 900);
    mark_final();
    CHECK(test, collect_check(true, false, &answer));
    said = drawn_words(test, &answer);
    CHECK(test, strstr(said, "Not every payment could be checked") != NULL && strstr(said, CHECK_EVERY) == NULL);
}

static void check_is_doubtful(ctest_t *test, const char *expected) {
    face_day_answer answer;
    const char *said;
    CHECK(test, collect_check(true, false, &answer));
    said = drawn_words(test, &answer);
    CHECK(test, strstr(said, expected) != NULL && strstr(said, "Look there before you enter one.") != NULL);
    CHECK(test, strstr(said, CHECK_ENTER) == NULL && strstr(said, CHECK_EVERY) == NULL);
}

static void t_a_doubtful_till_never_says_enter_these(ctest_t *test) {
    clear_books();
    add_sale(1, CHECK_AT_2310, 1000);
    mark_final();
    check_is_doubtful(test, "No till receipts are known for this night.");
    add_receipt(1, CHECK_AT_2310, 2500);
    sheet_kit_sales()->nights[0].open = 1;
    check_is_doubtful(test, "Some till receipts are still open.");
    sheet_kit_sales()->nights[0].source = MONEY_SOURCE_NONE;
    check_is_doubtful(test, "No till receipts are known for this night.");
    clear_books();
    add_sale(1, CHECK_AT_2310, 1000);
    for (uint32_t index = 1; index <= CARDPAY_NIGHT_RECEIPTS_MAX + 1u; index++) add_receipt(index, index, 500);
    mark_final();
    check_is_doubtful(test, "Not every payment could be checked");
}

static void t_money_given_back_is_not_a_payment_to_enter(ctest_t *test) {
    face_day_answer answer;
    const char *said;
    clear_books();
    seed_missing_and_extra();
    add_sale(9, CHECK_AT_2341, -700);
    add_sale(10, CHECK_AT_2341, 0);
    CHECK(test, collect_check(true, false, &answer));
    said = drawn_words(test, &answer);
    CHECK(test, strstr(said, CHECK_MISSING_LINE) != NULL && strstr(said, CHECK_ENTER) != NULL);
    CHECK(test, strstr(said, "7.00") == NULL && strstr(said, "0.00\xC2\xA0\xE2\x82\xAC \xC2\xB7 23:41\n") == NULL);
    CHECK(test, strstr(check_data_json(&answer), "\"cents\":0,") == NULL);
}

static void check_learns_nothing(ctest_t *test, const may_person *person) {
    static char empty_reply[PAGEBLOCKS_LINES_BYTES];
    face_day_kit *kit = check_kit(person, 390);
    CHECK(test, face_day_kit_run(kit));
    memcpy(empty_reply, face_day_kit_lines(), sizeof empty_reply);
    kit = check_kit(person, 390);
    seed_missing_and_extra();
    CHECK(test, face_day_kit_run(kit));
    CHECK_EQ_STR(test, face_day_kit_lines(), empty_reply);
}

static void t_only_an_owner_sees_and_others_learn_nothing(ctest_t *test) {
    static may_person person;
    face_day_answer answer;
    check_learns_nothing(test, &PLAIN_PERSON);
    person = area_person(PEOPLE_AREA_NIGHT);
    check_learns_nothing(test, &person);
    person = area_person(PEOPLE_AREA_BANK);
    check_learns_nothing(test, &person);
    CHECK(test, !collect_check(false, false, &answer) && answer.bytes == 0);
    CHECK(test, !collect_check(true, true, &answer) && answer.bytes == 0);
}

static void t_an_owner_sees_the_groups_without_totals(ctest_t *test) {
    static const char *const hidden[] = {"15500", "155.00", "13400", "134.00", "3000", "30.00", "1800", "18.00",
                                         "viva_cents", "receipts_cents", "missing_cents", "extra_cents"};
    face_day_kit *kit = check_kit(&OWNER_PERSON, 1280);
    seed_missing_and_extra();
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"cents\":1000,\"times_count\":3,\"times\":\"23:41, 00:12, 01:05\""));
    CHECK(test, face_day_kit_says("\"cents\":900,\"times_count\":2,\"times\":\"23:10, 23:11\""));
    for (size_t bad = 0; bad < sizeof hidden / sizeof hidden[0]; bad++) {
        CHECK_EQ_STR(test, face_day_kit_says(hidden[bad]) ? hidden[bad] : "", "");
    }
}

static void t_while_receipts_are_missing_nobody_is_told_to_enter(ctest_t *test) {
    face_day_answer answer;
    const char *said;
    clear_books();
    seed_missing_and_extra();
    sheet_kit_sales()->taken_up_to_utc = check_moment(CHECK_AT_0105);
    CHECK(test, collect_check(true, false, &answer));
    said = drawn_words(test, &answer);
    CHECK(test, strstr(said, "Till receipts are not all in yet.") != NULL && strstr(said, CHECK_MISSING_LINE) != NULL);
    CHECK(test, strstr(said, "Look there before you enter one.") != NULL && strstr(said, CHECK_ENTER) == NULL);
}

static void t_while_the_bank_is_not_all_in_no_receipt_is_doubted(ctest_t *test) {
    face_day_answer answer;
    const char *said;
    clear_books();
    seed_missing_and_extra();
    sheet_kit_bank()->taken_up_to_utc = check_moment(CHECK_AT_0105);
    CHECK(test, collect_check(true, false, &answer));
    said = drawn_words(test, &answer);
    CHECK(test, strstr(said, "Card terminal payments are not all in yet.") != NULL);
    CHECK(test, strstr(said, CHECK_EXTRA_HEAD) == NULL && strstr(said, CHECK_EXTRA_LINE) == NULL);
}

static void seed_groups(uint32_t count) {
    clear_books();
    for (uint32_t index = 1; index <= count; index++) {
        add_sale(index, (int64_t)index * 60 + CHECK_AT_2310, testfit_i32((uint64_t)index * 100u));
        add_receipt(index, (int64_t)index * 60 + CHECK_AT_2310, testfit_i32((uint64_t)(index + 50u) * 100u));
    }
    mark_final();
}

static void t_twelve_and_fifteen_groups_show_cap_and_more(ctest_t *test) {
    face_day_answer answer;
    rows_data data;
    rows_place row = {0};
    const char *said;
    seed_groups(CHECK_TWELVE);
    CHECK(test, collect_check(true, false, &answer));
    said = drawn_words(test, &answer);
    CHECK(test, strstr(said, "More amounts") == NULL && strstr(check_data_json(&answer), "\"missing_cut\":false") != NULL);
    seed_groups(CHECK_MANY_GROUPS);
    CHECK(test, collect_check(true, false, &answer));
    said = drawn_words(test, &answer);
    CHECK(test, strstr(said, "More amounts not shown: 3") != NULL);
    CHECK(test, rows_data_open(&data, answer.place, answer.bytes, &view_card_check_table) && rows_data_next(&data, &row));
    CHECK_EQ_U64(test, rows_data_rest(&data, row, CHECK_SHAPE_MISSING), CHECK_MANY_GROUPS - CHECK_TWELVE);
    CHECK_EQ_U64(test, rows_data_rest(&data, row, CHECK_SHAPE_EXTRA), CHECK_MANY_GROUPS - CHECK_TWELVE);
}

static uint32_t weight_at(uint32_t place) {
    const char *from = strstr(face_day_kit_lines(), "\"weight\":[");
    uint32_t value = 0;
    for (uint32_t comma = 0; from != NULL && comma < place; comma++) from = strchr(from + 1, ',');
    if (from != NULL && place == 0) from = strchr(from, '[');
    for (from = from == NULL ? "" : from + 1; *from >= '0' && *from <= '9'; from++) {
        value = value * 10u + (uint32_t)(*from - '0');
    }
    return value;
}

static void t_an_empty_night_is_silent(ctest_t *test) {
    face_day_answer answer;
    clear_books();
    CHECK(test, collect_check(true, false, &answer) && answer.bytes == 0);
}

static void check_full_page(ctest_t *test, uint32_t width) {
    face_day_kit *kit = check_kit(&OWNER_PERSON, width);
    seed_groups(CHECK_MANY_GROUPS);
    face_day_kit_block(kit, "night_plan");
    face_day_kit_block(kit, "night_money");
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("\"drop\":[]"));
    CHECK(test, weight_at(1) > 0 && weight_at(1) <= SCREENFRAME_ROOM_VALUES);
    CHECK(test, weight_at(2) > 0 && weight_at(2) <= SCREENFRAME_ROOM_BYTES);
    CHECK(test, weight_at(3) > 0 && weight_at(3) + CHECK_SPARE <= SCREENFRAME_ROOM_KEPT);
}

static void t_a_full_page_fits_its_weight(ctest_t *test) {
    for (uint32_t width = 0; width < DAY_KIT_WIDTHS; width++) check_full_page(test, face_day_kit_widths[width]);
}

CTEST_SUITE("face_card_check",
            {"check_table_is_open_and_without_totals", t_check_table_is_open_and_without_totals},
            {"check_is_read_by_owners_alone", t_check_is_read_by_owners_alone},
            {"four_situations_are_drawn_in_plain_english", t_four_situations_are_drawn_in_plain_english},
            {"incomplete_facts_never_say_all_payments_are_in", t_incomplete_facts_never_say_all_payments_are_in},
            {"truncated_night_is_flagged_and_not_complete", t_truncated_night_is_flagged_and_not_complete},
            {"only_an_owner_sees_and_others_learn_nothing", t_only_an_owner_sees_and_others_learn_nothing},
            {"an_owner_sees_the_groups_without_totals", t_an_owner_sees_the_groups_without_totals},
            {"while_receipts_are_missing_nobody_is_told_to_enter", t_while_receipts_are_missing_nobody_is_told_to_enter},
            {"a_doubtful_till_never_says_enter_these", t_a_doubtful_till_never_says_enter_these},
            {"money_given_back_is_not_a_payment_to_enter", t_money_given_back_is_not_a_payment_to_enter},
            {"while_the_bank_is_not_all_in_no_receipt_is_doubted", t_while_the_bank_is_not_all_in_no_receipt_is_doubted},
            {"twelve_and_fifteen_groups_show_cap_and_more", t_twelve_and_fifteen_groups_show_cap_and_more},
            {"an_empty_night_is_silent", t_an_empty_night_is_silent},
            {"a_full_page_fits_its_weight", t_a_full_page_fits_its_weight})
