#include <string.h>

#include "apps/club/face/face_collect_money.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/face_money_stage.h"
#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"

enum { MONEY_ARENA_BYTES = 4096 };

#define EURO "\xC2\xA0\xE2\x82\xAC"

static face_day_kit *money_kit(uint32_t shifts, uint8_t flags, uint32_t width) {
    face_day_kit *kit = face_day_kit_begin("night_money");
    if (!face_money_stage_begin(shifts)) return NULL;
    face_day_kit_block(kit, "night_shifts_pay");
    kit->has_money = true;
    kit->night = core_str_from_cstr("2027-01-16");
    kit->ask.wide = width;
    kit->ask.address = core_str_from_cstr("/night/2027-01-16");
    kit->person.flags = flags;
    return kit;
}

static void t_both_blocks_are_drawn_wide_and_narrow(ctest_t *test) {
    static const char *const says[] = {"4,310.50" EURO, "Income, VAT included. All receipts are in.", "Tips on the card terminal",
                                       "Pay of the shifts", "Ivo Example", "22:00 to 05:00", "77.77" EURO, "Remains after pay",
                                       "Before goods, rent and VAT."};
    for (uint32_t width = 0; width < DAY_KIT_WIDTHS; width++) {
        face_day_kit *kit = money_kit(2, MAY_IS_ACTIVE | MAY_IS_OWNER, face_day_kit_widths[width]);
        CHECK(test, kit != NULL && face_day_kit_run(kit) && face_day_kit_sound(kit));
        for (size_t index = 0; index < sizeof says / sizeof says[0]; index++) {
            CHECK_EQ_STR(test, face_day_kit_says(says[index]) ? "" : says[index], "");
        }
    }
}

static void t_forty_shifts_are_drawn(ctest_t *test) {
    face_day_kit *kit = money_kit(41, MAY_IS_ACTIVE | MAY_IS_OWNER, 390);
    CHECK(test, kit != NULL && face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Ivo Example"), NIGHT_SHEET_SHIFTS_SHOWN);
    CHECK(test, face_day_kit_says("1 more shift is not shown."));
}

static void t_somebody_who_is_no_owner_sees_no_money(ctest_t *test) {
    face_day_kit *kit = money_kit(2, MAY_IS_ACTIVE, 390);
    CHECK(test, kit != NULL && face_day_kit_run(kit));
    CHECK(test, !face_day_kit_says("4,310.50") && !face_day_kit_says("77.77") && !face_day_kit_says("Ivo Example"));
    CHECK_EQ_U64(test, face_money_stage_asked(), 0);
}

static bool collected(const face_look *look, bool owner, bool viewer, face_day_answer *answer) {
    static unsigned char place[ROWS_TAIL_MAX];
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[MONEY_ARENA_BYTES];
    static face_day_scratch scratch;
    core_arena_t arena;
    const json_value_t *arguments = NULL;
    const face_day_from from = {.state = face_money_stage_state, .scratch = &scratch};
    face_day_ask ask = {.look = look, .owner = owner, .viewer = viewer, .now_utc = 1800000000};
    if (!core_arena_init(&arena, bytes, sizeof bytes)) return false;
    if (json_parse(&arena, core_str_from_cstr("{\"night\":\"2027-01-16\"}"), NULL, &arguments, NULL) != JSON_OK) return false;
    ask.arguments = arguments;
    *answer = (face_day_answer){.place = place, .capacity = sizeof place};
    return face_collect_day(&from, &ask, answer);
}

static bool holds(const face_day_answer *answer, const char *words) {
    size_t length = strlen(words);
    for (size_t offset = 0; offset + length <= answer->bytes; offset++) {
        if (memcmp(answer->place + offset, words, length) == 0) return true;
    }
    return false;
}

static void t_the_reads_are_refused_before_a_state_is_read(ctest_t *test) {
    face_day_answer answer;
    CHECK(test, face_money_stage_begin(2));
    CHECK(test, !collected(&club_look_money_night, false, false, &answer));
    CHECK(test, !collected(&club_look_money_night_shifts, false, false, &answer));
    CHECK(test, !collected(&club_look_money_night_shifts, true, true, &answer));
    CHECK_EQ_U64(test, answer.bytes, 0);
    CHECK_EQ_U64(test, face_money_stage_asked(), 0);
}

static void t_the_look_only_login_gets_the_income_and_no_pay(ctest_t *test) {
    face_day_answer answer;
    CHECK(test, face_money_stage_begin(2));
    CHECK(test, collected(&club_look_money_night, true, true, &answer));
    CHECK(test, holds(&answer, "All receipts are in."));
    CHECK(test, !holds(&answer, "77.77") && !holds(&answer, "Ivo Example") && !holds(&answer, "Remains"));
    CHECK_EQ_U64(test, face_money_stage_asked(), 3);
    CHECK(test, collected(&club_look_money_night_shifts, true, false, &answer));
    CHECK(test, holds(&answer, "77.77") && holds(&answer, "Ivo Example"));
}

CTEST_SUITE("face_money_blocks",
            {"both_blocks_are_drawn_wide_and_narrow", t_both_blocks_are_drawn_wide_and_narrow},
            {"forty_shifts_are_drawn", t_forty_shifts_are_drawn},
            {"somebody_who_is_no_owner_sees_no_money", t_somebody_who_is_no_owner_sees_no_money},
            {"the_reads_are_refused_before_a_state_is_read", t_the_reads_are_refused_before_a_state_is_read},
            {"the_look_only_login_gets_the_income_and_no_pay", t_the_look_only_login_gets_the_income_and_no_pay})
