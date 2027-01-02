#include <string.h>

#include "apps/club/clubd/press_form/press_form.h"
#include "apps/club/face/deeds/deeds_all.h"
#include "apps/club/face/presses/club_presses.h"
#include "ctest/ctest.h"

enum { TABLE_TEXT_BYTES = 8192, TABLE_BITS_MAX = 32 };

typedef struct table_counts {
    uint32_t needed;
    uint32_t offered;
    uint32_t money;
    uint32_t days;
    uint32_t lists;
} table_counts;

static pressfields table_fields;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char table_arena[PRESSFIELDS_ARENA_BYTES];
static char table_text[TABLE_TEXT_BYTES];

static const front_press_name *table_name(const char *action) {
    return press_form_named(core_str_from_cstr(action));
}

static const char *table_told(const char *action) {
    core_buf_t text;
    CORE_BUF_START(&text, table_text);
    return press_form_tell(table_name(action), &text) ? core_buf_cstr(&text) : "nothing";
}

static bool table_open(const front_press_name *name) {
    return name->opened == FRONT_PRESS_AT_ONCE || name->opened == FRONT_PRESS_ASKED;
}

static uint32_t table_place(const screendoc_press *press, core_str_t field) {
    uint32_t place = 0;
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    while (place < count && !core_str_eq(core_str_from_cstr(press->takes[place]), field)) place++;
    return place;
}

static bool table_unique_takes(const screendoc_press *press) {
    uint32_t count = (uint32_t)press->take_count + (press->fields ? press->may_count : 0u);
    for (uint32_t outer = 0; outer < count; outer++) {
        for (uint32_t inner = 0; inner < outer; inner++) {
            if (core_str_eq(core_str_from_cstr(press->takes[inner]), core_str_from_cstr(press->takes[outer]))) return false;
        }
    }
    return true;
}

static void table_check_bit_flags(ctest_t *test, const screendoc_press *press, const pressfields_field *field, table_counts *counts) {
    uint32_t place = table_place(press, field->name);
    bool day_bit = (press->days >> place & 1u) != 0;
    CHECK_EQ_U64(test, press->money >> place & 1u, field->kind == PRESSFIELDS_MONEY);
    CHECK_EQ_U64(test, press->lists >> place & 1u, field->kind == PRESSFIELDS_ROWS);
    CHECK(test, day_bit == (field->kind == PRESSFIELDS_DAY) || (day_bit && field->kind == PRESSFIELDS_MONTH));
    if (field->kind == PRESSFIELDS_MONEY) counts->money |= UINT32_C(1) << place;
    if (day_bit) counts->days |= UINT32_C(1) << place;
    if (field->kind == PRESSFIELDS_ROWS) counts->lists |= UINT32_C(1) << place;
}

static void table_check_one(ctest_t *test, const screendoc_press *press, const pressfields_field *field, table_counts *counts) {
    uint32_t place = table_place(press, field->name);
    CHECK(test, place < (uint32_t)press->take_count + press->may_count && place < TABLE_BITS_MAX);
    CHECK_EQ_U64(test, place < press->take_count, field->required);
    if (place < TABLE_BITS_MAX) table_check_bit_flags(test, press, field, counts);
    counts->needed += field->required ? 1u : 0u;
    counts->offered++;
}

static table_counts table_check_fields(ctest_t *test, const screendoc_press *press) {
    table_counts counts = {0};
    for (uint32_t index = 0; index < table_fields.count; index++) {
        const pressfields_field *field = &table_fields.rows[index];
        if (field->filled != PRESSFIELDS_SERVER && field->kind != PRESSFIELDS_NOT_HERE) table_check_one(test, press, field, &counts);
    }
    return counts;
}

static void table_check(ctest_t *test, const screendoc_press *press, const front_press_name *name) {
    core_arena_t arena;
    CHECK(test, core_arena_init(&arena, table_arena, sizeof table_arena));
    CHECK(test, press_form_describe(name, &table_fields, &arena));
    table_counts counts = table_check_fields(test, press);
    CHECK_EQ_U64(test, press->take_count, counts.needed);
    CHECK_EQ_U64(test, (uint32_t)press->take_count + press->may_count, counts.offered);
    CHECK_EQ_U64(test, press->money, counts.money);
    CHECK_EQ_U64(test, press->days, counts.days);
    CHECK_EQ_U64(test, press->lists, counts.lists);
    CHECK(test, table_unique_takes(press));
    CHECK(test, press->fields || (press->money == 0 && press->days == 0 && press->lists == 0));
    CHECK_EQ_U64(test, press->at_once != NULL, name->opened == FRONT_PRESS_AT_ONCE);
    CHECK_EQ_STR(test, press->word, face_deed_named(&club_deeds, name->deed)->verb);
}

static void t_the_table_of_the_checker_is_what_the_actions_say(ctest_t *test) {
    uint32_t open = 0;
    for (uint32_t index = 0; index < CLUB_PRESSES; index++) {
        const front_press_name *name = table_name(club_presses[index].name);
        CHECK(test, name != NULL && table_open(name));
        if (name != NULL) table_check(test, &club_presses[index], name);
    }
    for (uint32_t index = 0; index < FRONT_PRESS_RULES; index++) open += table_open(&front_press_names[index]) ? 1u : 0u;
    CHECK_EQ_U64(test, open, CLUB_PRESSES + 2u);
}

static bool table_named_open(const char *name) {
    return table_name(name) != NULL && table_open(table_name(name));
}

static bool table_of_screens(const char *name) {
    return strncmp(name, "screens.", strlen("screens.")) == 0;
}

static void t_no_document_can_place_keep_or_discard(ctest_t *test) {
    CHECK(test, table_named_open("screens.keep"));
    CHECK(test, table_named_open("screens.drop"));
    for (uint32_t index = 0; index < CLUB_PRESSES; index++) CHECK(test, !table_of_screens(club_presses[index].name));
    CHECK(test, strstr(table_told("screens.drop"), "\"asks_first\":true") != NULL);
    CHECK(test, strstr(table_told("screens.keep"), "\"asks_first\":true") != NULL);
    CHECK(test, strstr(table_told("screens.keep"), "seen") == NULL);
    CHECK(test, strstr(table_told("screens.keep"), "confirm") == NULL);
}

static void t_an_action_tells_what_it_asks_for(ctest_t *test) {
    const char *told = table_told("money.set_income");
    CHECK(test, strstr(told, "{\"action\":\"money.set_income\",\"button\":\"Save the income\",\"who\":\"owners\",\"asks_first\":true,") == told);
    CHECK(test, strstr(told, "{\"name\":\"bar\",\"kind\":\"money\",\"required\":true,\"least\":0,") != NULL);
    told = table_told("money.set_cost");
    CHECK(test, strstr(told, "\"choices_from\":\"money.list_costs\"") != NULL && strstr(told, "\"choices\":[\"cash\",\"bank\"]") != NULL);
    CHECK(test, strstr(told, "confirm") == NULL && strstr(told, "take_back") == NULL && strstr(told, "seen") == NULL);
    CHECK_EQ_STR(test, table_told("posting.schedule"), "nothing");
    CHECK_EQ_STR(test, table_told("posting.approve"), "nothing");
}

CTEST_SUITE("press_form_table",
            {"the_table_of_the_checker_is_what_the_actions_say", t_the_table_of_the_checker_is_what_the_actions_say},
            {"no_document_can_place_keep_or_discard", t_no_document_can_place_keep_or_discard},
            {"an_action_tells_what_it_asks_for", t_an_action_tells_what_it_asks_for})
