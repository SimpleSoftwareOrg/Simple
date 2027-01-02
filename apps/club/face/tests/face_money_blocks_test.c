#include <stdio.h>
#include <string.h>

#include "apps/club/face/face_collect_money.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/face_money_stage.h"
#include "apps/club/face/tests/say_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/screenframe/screenframe.h"

enum { MONEY_ARENA_BYTES = 4096, MONEY_SPARE = 1400, MONEY_JSON_BYTES = 32768, MONEY_SAID_BYTES = 4096, MONEY_NAME_BYTES = 32 };

static face_day_kit *money_kit(uint8_t flags, uint32_t width) {
    face_day_kit *kit = face_day_kit_begin("night_money");
    face_money_stage_begin();
    kit->has_money = true;
    kit->night = core_str_from_cstr("2027-01-16");
    kit->ask.wide = width;
    kit->ask.address = core_str_from_cstr("/night/2027-01-16");
    kit->person.flags = flags;
    return kit;
}

static void t_the_block_is_drawn_wide_and_narrow(ctest_t *test) {
    static const char *const says[] = {"\"source\":\"receipts\",\"final\":true,", "\"bar_cents\":290500,\"door_cents\":140550,\"other_cents\":0,",
                                       "\"cash_cents\":142250,\"card_cents\":310000,", "\"till_tip_cents\":21200,\"terminal_tip_cents\":4800,",
                                       "Income, VAT included.", "Paid in cash", "Tips at the till", "Tips on the card terminal"};
    for (uint32_t width = 0; width < DAY_KIT_WIDTHS; width++) {
        face_day_kit *kit = money_kit(MAY_IS_ACTIVE | MAY_IS_OWNER, face_day_kit_widths[width]);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        for (size_t index = 0; index < sizeof says / sizeof says[0]; index++) {
            CHECK_EQ_STR(test, face_day_kit_says(says[index]) ? "" : says[index], "");
        }
    }
}

static void t_a_failed_read_of_the_money_still_has_its_card(ctest_t *test) {
    face_day_kit *kit = money_kit(MAY_IS_ACTIVE | MAY_IS_OWNER, 390);
    kit->has_money = false;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"_seen\":[{}]") && !face_day_kit_says("\"_seen\":[]"));
    CHECK(test, face_day_kit_says("could not be read just now. Load the page again."));
}

static void t_somebody_who_is_no_owner_sees_no_money(ctest_t *test) {
    face_day_kit *kit = money_kit(MAY_IS_ACTIVE, 390);
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, !face_day_kit_says("290500") && !face_day_kit_says("Tips at the till"));
    CHECK_EQ_U64(test, face_money_stage_asked(), 0);
}

static void t_the_cards_of_what_was_sold_are_drawn(ctest_t *test) {
    static const char *const bar[] = {"What the bar sold", "Best sellers", "Together", "\"bar_cents\":290500,\"receipts_cents\":270000,",
                                      "{\"name\":\"Lager\",\"sold_milli\":40000,\"cents\":180000,", "\"visitors_milli\":85000,",
                                      "{\"name\":\"Entry late\",\"unit_cents\":2022,\"sold_milli\":25000,\"cents\":50550,"};
    for (uint32_t width = 0; width < DAY_KIT_WIDTHS; width++) {
        face_day_kit *kit = money_kit(MAY_IS_ACTIVE | MAY_IS_OWNER, face_day_kit_widths[width]);
        face_day_kit_block(kit, "night_bar");
        CHECK(test, face_day_kit_bound(kit));
        face_day_kit_block(kit, "night_door");
        if (!face_day_kit_bound(kit)) return;
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        for (size_t index = 0; index < sizeof bar / sizeof bar[0]; index++) {
            CHECK_EQ_STR(test, face_day_kit_says(bar[index]) ? "" : bar[index], "");
        }
    }
}

static uint32_t weight_at(uint32_t place) {
    const char *from = strstr(face_day_kit_lines(), "\"weight\":[");
    uint32_t value = 0;
    for (uint32_t comma = 0; from != NULL && comma < place; comma++) from = strchr(from + 1, ',');
    if (from != NULL && place == 0) from = strchr(from, '[');
    for (from = from == NULL ? "" : from + 1; *from >= '0' && *from <= '9'; from++) value = value * 10 + (uint32_t)(*from - '0');
    return value;
}

static void t_the_money_page_of_the_fullest_night_fits(ctest_t *test) {
    for (uint32_t width = 0; width < DAY_KIT_WIDTHS; width++) {
        face_day_kit *kit = money_kit(MAY_IS_ACTIVE | MAY_IS_OWNER, face_day_kit_widths[width]);
        face_money_stage_longest();
        face_day_kit_block(kit, "night_bar");
        face_day_kit_block(kit, "night_door");
        CHECK(test, face_day_kit_run(kit) && face_day_kit_says("\"drop\":[]"));
        CHECK(test, weight_at(1) > 0 && weight_at(1) <= SCREENFRAME_ROOM_VALUES);
        CHECK(test, weight_at(2) > 0 && weight_at(2) <= SCREENFRAME_ROOM_BYTES);
        CHECK(test, weight_at(3) > 0 && weight_at(3) + MONEY_SPARE <= SCREENFRAME_ROOM_KEPT);
    }
}

static bool page_of_costs(uint32_t width, face_money_costs costs) {
    face_day_kit *kit = money_kit(MAY_IS_ACTIVE | MAY_IS_OWNER, width);
    face_money_stage_longest();
    face_money_stage_costs(costs);
    kit->costs_page = true;
    face_day_kit_block(kit, "night_left");
    face_day_kit_block(kit, "night_costs");
    face_day_kit_block(kit, "night_tips");
    return face_day_kit_bound(kit) && face_day_kit_run(kit) && face_day_kit_sound(kit);
}

static void t_the_money_page_keeps_every_card_with_the_most_costs(ctest_t *test) {
    static const face_money_costs nights[] = {{.lines = COSTS_LINES_CAP}, {.lines = COSTS_LINES_CAP, .below = COSTS_LINES_CAP / 2},
                                              {.lines = COSTS_LINES_CAP, .unknown = COSTS_LINES_CAP / 2},
                                              {.lines = COSTS_LINES_CAP, .unknown = COSTS_LINES_CAP}, {.lines = 15}, {.lines = 16}};
    char last[MONEY_NAME_BYTES];
    for (size_t index = 0; index < sizeof nights / sizeof nights[0]; index++) {
        (void)snprintf(last, sizeof last, "name, no. %02u\"", nights[index].lines - 1);
        for (uint32_t width = 0; width < DAY_KIT_WIDTHS; width++) {
            CHECK(test, page_of_costs(face_day_kit_widths[width], nights[index]));
            CHECK(test, face_day_kit_says("\"drop\":[]") && !face_day_kit_says("too long for this page"));
            CHECK(test, face_day_kit_says("\"costs_cents\":") && face_day_kit_says("\"till_tip_cents\":") && face_day_kit_says(last));
        }
    }
}

static bool collected_leads;

static bool collected(const face_look *look, bool owner, bool viewer, face_day_answer *answer) {
    static unsigned char place[ROWS_TAIL_MAX];
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[MONEY_ARENA_BYTES];
    static face_day_scratch scratch;
    core_arena_t arena;
    const json_value_t *arguments = NULL;
    const face_day_from from = {.state = face_money_stage_state, .scratch = &scratch};
    face_day_ask ask = {.look = look, .owner = owner, .viewer = viewer, .lead = collected_leads, .now_utc = 1800000000};
    if (!core_arena_init(&arena, bytes, sizeof bytes)) return false;
    if (json_parse(&arena, core_str_from_cstr("{\"night\":\"2027-01-16\",\"month\":\"2027-01\"}"), NULL,
                   (json_output_t){&arguments, NULL}) != JSON_OK) return false;
    ask.arguments = arguments;
    *answer = (face_day_answer){.place = place, .capacity = sizeof place};
    return face_collect_day(&from, &ask, answer);
}

static core_str_t facts_word(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *facts_of(const face_look *look, const face_day_answer *answer) {
    static char json[MONEY_JSON_BYTES];
    static char place[256];
    const rows_words words = {.place = place, .capacity = sizeof place, .shown = facts_word, .broken = core_str_from_cstr("BROKEN")};
    json_writer_t writer;
    core_buf_t out;
    rows_place row = {0};
    rows_data data;
    if (!rows_data_open(&data, answer->place, answer->bytes, look->thing) || !rows_data_next(&data, &row)) return "no row";
    if (!core_buf_init(&out, json, sizeof json) || !json_w_init(&writer, &out)) return "no room";
    return rows_data_write(&data, row, &words, &writer) && json_w_done(&writer) ? core_buf_cstr(&out) : "not written";
}

static bool holds(const face_look *look, const face_day_answer *answer, const char *facts) {
    return strstr(facts_of(look, answer), facts) != NULL;
}

static void t_the_read_is_refused_before_a_state_is_read(ctest_t *test) {
    face_day_answer answer;
    face_money_stage_begin();
    CHECK(test, !collected(&club_look_money_night, false, false, &answer));
    CHECK_EQ_U64(test, answer.bytes, 0);
    CHECK_EQ_U64(test, face_money_stage_asked(), 0);
}

static void t_the_look_only_login_gets_the_income(ctest_t *test) {
    face_day_answer answer;
    face_money_stage_begin();
    CHECK(test, collected(&club_look_money_night, true, true, &answer));
    CHECK(test, holds(&club_look_money_night, &answer, "\"final\":true,"));
    CHECK_EQ_U64(test, face_money_stage_asked(), 2);
}

static void t_the_month_is_read_for_an_owner_alone(ctest_t *test) {
    face_day_answer answer;
    face_money_stage_begin();
    CHECK(test, !collected(&club_look_money_month, true, true, &answer));
    CHECK_EQ_U64(test, answer.bytes, 0);
    CHECK_EQ_U64(test, face_money_stage_asked(), 0);
    (void)collected(&club_look_money_month, true, false, &answer);
    CHECK(test, face_money_stage_asked() > 0);
}

static void t_the_month_writes_the_sign_after_the_amount(ctest_t *test) {
    static const char *const blocks[] = {"month_left", "month_nights", "month_lines", "month_below"};
    for (size_t index = 0; index < sizeof blocks / sizeof blocks[0]; index++) {
        const screenfile_block *block = face_day_kit_read(blocks[index], SCREENFILE_WIDE);
        const char *document = block == NULL ? "" : block->drawn.document;
        CHECK_EQ_STR(test, strstr(document, "juiMoney(value: ") != NULL ? blocks[index] : "no amount", blocks[index]);
        CHECK_EQ_STR(test, strstr(document, "formatMinorUnits") == NULL ? "" : blocks[index], "");
    }
}

typedef struct money_said {
    const char *block;
    const char *month;
    const char *holds;
    const char *misses;
} money_said;

static const char money_month_like[] =
    "\"likes\":{\"line\":{\"name\":\"Paint\",\"cents\":10000,\"result\":\"cost\",\"source\":\"rate\",\"estimated\":false},"
    "\"month\":{\"sides\":[],\"lines\":[],\"more\":[],\"month_estimated\":false,"
    "\"unfinished\":[],\"below\":[],\"more_below\":[],\"month_day\":\"2027-02-01\",\"begun\":true,"
    "\"so_far\":false,\"empty\":false,\"reckoned\":true,\"known\":true,\"whole\":true,\"income_whole\":true,\"estimated\":false,"
    "\"beyond\":false,\"gross_cents\":533500,\"net_cents\":444583,\"tips_cents\":0,\"tips_unknown_count\":0,\"nights_count\":5,\"income_nights_count\":3,"
    "\"to_come_count\":0,\"open_count\":0,\"open_day\":null,\"nights_cents\":45000,\"month_cents\":310000,\"goods_cents\":20000,"
    "\"cost_cents\":375000,\"later_cents\":0,\"later_below_cents\":0,\"incomplete_count\":0,\"further_count\":0,\"unknown_count\":0,"
    "\"goods_whole\":true,\"sold_count\":1858,\"covered_count\":1858,\"no_price_count\":0,\"no_recipe_count\":0,\"uncounted_count\":0}}";

static const money_said money_saids[] = {
    {"month_left", "", "|\xE2\x88\x92" "450.00\xC2\xA0\xE2\x82\xAC|", "not known"},
    {"month_left", "", "|by recipe, for all 1,858 products sold|without waste", "have no recipe"},
    {"month_left", ",\"whole\":false,\"goods_whole\":false,\"goods_cents\":null,\"covered_count\":0,\"no_recipe_count\":2",
     "|by recipe, for 0 of 1,858 products sold, 2 products have no recipe|", "without waste"},
    {"month_left", ",\"whole\":false,\"goods_whole\":false,\"goods_cents\":null", "|What the goods cost is not known yet.", "has not begun"},
    {"month_left", ",\"whole\":false,\"goods_whole\":false,\"sold_count\":0,\"no_price_count\":1",
     "|by recipe, 1 item has no price, it can become more|", " sold"},
    {"month_left", ",\"whole\":false,\"goods_whole\":false,\"goods_cents\":null",
     "|by recipe, for all 1,858 products sold|", "it can become more"},
    {"month_left", ",\"whole\":false,\"goods_whole\":false,\"no_price_count\":1",
     "|by recipe, for all 1,858 products sold, 1 item has no price, it can become more|", " of 1,858"},
    {"month_left", ",\"sold_count\":1,\"covered_count\":1", "|by recipe, for the 1 product sold|", " all "},
    {"month_left", ",\"sold_count\":0,\"covered_count\":0,\"goods_cents\":0", "|by recipe, no products sold|", "without waste"},
    {"month_left", ",\"begun\":false,\"known\":false,\"reckoned\":false", "February has not begun.", "The month"},
    {"month_left", ",\"empty\":true,\"known\":false", "Nothing is entered for February yet.", "entered yet"},
    {"month_left", ",\"known\":false,\"beyond\":true,\"gross_cents\":null,\"net_cents\":null,\"nights_cents\":null,\"month_cents\":null",
     "|Costs of the nights|5 nights|not known|", "the VAT is not entered"},
    {"month_below", "", "### Not in the result", "Tips"},
    {"month_below", ",\"tips_cents\":-1250", "|\xE2\x88\x92" "12.50\xC2\xA0\xE2\x82\xAC", "not known"},
    {"month_below", ",\"tips_cents\":1250", "|Tips|for the staff; tips given on the card terminal's own prompt are not included|12.50", "not known"},
    {"month_below", ",\"tips_cents\":1250,\"tips_unknown_count\":3",
     "|Tips|for the staff; not known for the 3 nights without receipts; tips given on the", "so far"},
    {"month_below", ",\"tips_unknown_count\":1", "; not known for the 1 night without receipts; tips given on the", "nights"},
    {"month_below", ",\"tips_cents\":null", "not included|not known", "\xE2\x82\xAC"},
    {"month_below", ",\"below\":[{\"like\":\"line\"}]", "|Paint|an investment|100.00", "estimate"},
    {"month_below", ",\"below\":[{\"like\":\"line\",\"estimated\":true}]", "|an investment, estimate until the bill is here|100.00", "not known"},
    {"month_below", ",\"below\":[{\"like\":\"line\",\"cents\":null}]", "|an investment|not known yet", "\xE2\x82\xAC"},
    {"month_lines", ",\"lines\":[{\"like\":\"line\",\"result\":\"once\"}]", "|Paint|comes once|100.00", "estimate"},
    {"month_lines", ",\"lines\":[{\"like\":\"line\",\"result\":\"once\",\"estimated\":true}]",
     "|comes once, estimate until the bill is here|100.00", "not known"},
    {"month_lines", ",\"lines\":[{\"like\":\"line\",\"result\":\"aside\",\"estimated\":true}]", "|set aside, not spent, an estimate|100.00", "not known"},
    {"month_lines", ",\"lines\":[{\"like\":\"line\",\"estimated\":true}]", "|estimate, until the bill is here|100.00", "comes once"},
    {"month_lines", ",\"lines\":[{\"like\":\"line\",\"source\":\"no_entry\",\"cents\":null}]", "|no amount entered|not known yet|", "every month"},
    {"month_nights", ",\"nights_count\":0,\"earlier\":[],\"nights\":[{\"id\":\"2027-02-03\",\"to_night\":\"night:2027-02-03\","
     "\"night_day\":\"2027-02-03\",\"events_count\":null,\"event\":null,\"second_event\":null,\"gross_cents\":1920,\"net_cents\":1600,"
     "\"final\":true,\"cost_cents\":null,\"costs\":\"till\",\"only_till\":true}]",
     "|Only the till|16.00\xC2\xA0\xE2\x82\xAC|16.00\xC2\xA0\xE2\x82\xAC", "No night yet."},
    {"month_nights", ",\"nights_count\":0,\"earlier\":[],\"nights\":[{\"id\":\"2027-02-03\",\"to_night\":\"night:2027-02-03\","
     "\"night_day\":\"2027-02-03\",\"events_count\":null,\"event\":null,\"second_event\":null,\"gross_cents\":1920,\"net_cents\":1600,"
     "\"final\":true,\"cost_cents\":null,\"costs\":\"till\",\"only_till\":true}]",
     "Only the till", "nothing took place that day"},
    {"month_nights", ",\"nights_count\":0,\"earlier\":[],\"nights\":[{\"id\":\"2027-02-03\",\"to_night\":\"night:2027-02-03\","
     "\"night_day\":\"2027-02-03\",\"events_count\":null,\"event\":null,\"second_event\":null,\"gross_cents\":1920,\"net_cents\":1600,"
     "\"final\":true,\"cost_cents\":null,\"costs\":\"till\",\"only_till\":true}]",
     "Only the till", "not known"},
    {"month_nights", ",\"nights_count\":0,\"earlier\":[],\"nights\":[{\"id\":\"2027-02-03\",\"to_night\":\"night:2027-02-03\","
     "\"night_day\":\"2027-02-03\",\"events_count\":null,\"event\":null,\"second_event\":null,\"gross_cents\":1920,\"net_cents\":null,"
     "\"final\":true,\"cost_cents\":null,\"costs\":\"till\",\"only_till\":true}]",
     "|Only the till|the VAT is not entered|19.20\xC2\xA0\xE2\x82\xAC", "nothing took place that day"},
    {"month_nights", ",\"nights_count\":0,\"earlier\":[],\"nights\":[{\"id\":\"2027-02-03\",\"to_night\":\"night:2027-02-03\","
     "\"night_day\":\"2027-02-03\",\"events_count\":null,\"event\":null,\"second_event\":null,\"gross_cents\":1920,\"net_cents\":1600,"
     "\"final\":true,\"cost_cents\":0,\"costs\":\"none\",\"only_till\":false}]",
     "|nothing took place that day|", "Only the till"},
    {"month_nights", ",\"nights_count\":0,\"earlier\":[],\"nights\":[]", "No night yet.", "Only the till"},
};

static void t_the_month_says_what_is_not_known(ctest_t *test) {
    static char data[MONEY_SAID_BYTES];
    for (size_t index = 0; index < sizeof money_saids / sizeof money_saids[0]; index++) {
        const money_said *one = &money_saids[index];
        const screenfile_block *block = face_day_kit_read(one->block, SCREENFILE_WIDE);
        int bytes = snprintf(data, sizeof data, "{%s,\"money\":{\"rows\":[{\"like\":\"month\"%s}]}}", money_month_like, one->month);
        CHECK(test, bytes > 0 && (size_t)bytes < sizeof data);
        const char *said = block == NULL ? "no block" : say_kit_said(block->drawn.document, data);
        CHECK_EQ_STR(test, strstr(said, one->holds) != NULL ? one->holds : said, one->holds);
        CHECK_EQ_STR(test, strstr(said, one->misses) == NULL ? "" : said, "");
    }
}

static void t_the_ways_out_of_a_night_s_money_stand_at_the_left(ctest_t *test) {
    const screenfile_block *block = face_day_kit_read("night_money", SCREENFILE_WIDE);
    CHECK(test, block != NULL && strstr(block->drawn.document, "\"children\":[\"costs_go\"],\"juiRows\":true}") != NULL);
    CHECK(test, block != NULL && strstr(block->drawn.document, "\"children\":[\"sold_go\"],\"juiRows\":true}") != NULL);
}

static void t_the_costs_and_the_tips_are_read_for_an_owner_alone(ctest_t *test) {
    static const face_look *const looks[] = {&club_look_money_night_costs, &club_look_money_night_tips};
    face_day_answer answer;
    for (size_t index = 0; index < sizeof looks / sizeof looks[0]; index++) {
        face_money_stage_begin();
        CHECK(test, !collected(looks[index], false, false, &answer));
        CHECK_EQ_U64(test, answer.bytes, 0);
        CHECK(test, !collected(looks[index], true, true, &answer));
        CHECK_EQ_U64(test, answer.bytes, 0);
        CHECK_EQ_U64(test, face_money_stage_asked(), 0);
        (void)collected(looks[index], true, false, &answer);
        CHECK(test, face_money_stage_asked() > 0);
    }
}

static void t_what_was_sold_is_read_for_an_owner_alone(ctest_t *test) {
    static const face_look *const looks[] = {&club_look_money_night_bar, &club_look_money_night_door};
    face_day_answer answer;
    for (size_t index = 0; index < sizeof looks / sizeof looks[0]; index++) {
        face_money_stage_begin();
        CHECK(test, !collected(looks[index], false, false, &answer));
        CHECK_EQ_U64(test, answer.bytes, 0);
        CHECK(test, !collected(looks[index], true, true, &answer));
        CHECK_EQ_U64(test, answer.bytes, 0);
        CHECK_EQ_U64(test, face_money_stage_asked(), 0);
        CHECK(test, collected(looks[index], true, false, &answer));
        CHECK(test, holds(looks[index], &answer, "\"sold\":\"known\","));
        CHECK(test, face_money_stage_asked() > 0);
    }
}

static void t_the_way_to_the_money_page_is_in_the_data_of_an_owner(ctest_t *test) {
    face_day_answer answer;
    face_money_stage_begin();
    CHECK(test, collected(&club_look_money_night, true, false, &answer));
    CHECK(test, !holds(&club_look_money_night, &answer, "money_night:"));
    collected_leads = true;
    CHECK(test, collected(&club_look_money_night, true, false, &answer));
    CHECK(test, holds(&club_look_money_night, &answer, "money_night:2027-01-16"));
    CHECK(test, collected(&club_look_money_night, true, true, &answer));
    CHECK(test, holds(&club_look_money_night, &answer, "\"final\":true,") && !holds(&club_look_money_night, &answer, "money_night"));
    CHECK(test, !collected(&club_look_money_night, false, false, &answer));
    CHECK_EQ_U64(test, answer.bytes, 0);
    collected_leads = false;
}

typedef struct night_case {
    uint8_t source;
    uint8_t lines;
    bool taken;
    bool row;
    int64_t bar_cents;
    const char *bar_says;
    const char *door_says;
} night_case;

static const char unknown[] = "\"sold\":\"unknown\",";
static const char known[] = "\"final\":true,\"sold\":\"known\",";
static const char so_far[] = "\"final\":false,\"sold\":\"known\",";
static const char none[] = "\"final\":true,\"sold\":\"none\",";

static const night_case night_cases[] = {
    {MONEY_SOURCE_RECEIPTS, 3, true, true, 270000, known, known},
    {MONEY_SOURCE_RECEIPTS, 3, false, true, 270000, so_far, so_far},
    {MONEY_SOURCE_RECEIPTS, 0, true, false, 270000, unknown, unknown},
    {MONEY_SOURCE_TOTALS, 0, true, false, 270000, unknown, unknown},
    {MONEY_SOURCE_NONE, 0, false, false, 0, unknown, unknown},
    {MONEY_SOURCE_RECEIPTS, 1, true, true, 290500, "\"bar_cents\":290500,\"receipts_cents\":270000,", unknown},
    {MONEY_SOURCE_RECEIPTS, 2, true, true, 290500, unknown, known},
    {MONEY_SOURCE_RECEIPTS, 2, true, true, 0, none, known},
};

static bool card_says(const face_look *look, const char *facts) {
    face_day_answer answer;
    return collected(look, true, false, &answer) && holds(look, &answer, facts);
}

static void t_the_row_and_the_cards_agree_on_what_is_known(ctest_t *test) {
    face_day_answer answer;
    collected_leads = true;
    for (size_t index = 0; index < sizeof night_cases / sizeof night_cases[0]; index++) {
        const night_case *night = &night_cases[index];
        face_money_stage_night(night->source, night->bar_cents, night->lines, night->taken);
        CHECK(test, collected(&club_look_money_night, true, false, &answer));
        CHECK_EQ_U64(test, holds(&club_look_money_night, &answer, "money_night:"), night->row);
        CHECK(test, card_says(&club_look_money_night_bar, night->bar_says));
        CHECK(test, card_says(&club_look_money_night_door, night->door_says));
        CHECK_EQ_U64(test, night->row, night->bar_says != unknown || night->door_says != unknown);
    }
    collected_leads = false;
}

CTEST_SUITE("face_money_blocks", {"a_failed_read_has_its_card", t_a_failed_read_of_the_money_still_has_its_card},
            {"the_row_and_the_cards_agree", t_the_row_and_the_cards_agree_on_what_is_known},
            {"the_money_page_of_the_fullest_night_fits", t_the_money_page_of_the_fullest_night_fits},
            {"the_money_page_keeps_every_card_with_the_most_costs", t_the_money_page_keeps_every_card_with_the_most_costs},
            {"the_way_to_the_money_page_is_in_the_data_of_an_owner",
             t_the_way_to_the_money_page_is_in_the_data_of_an_owner},
            {"the_month_is_read_for_an_owner_alone", t_the_month_is_read_for_an_owner_alone},
            {"the_month_says_what_is_not_known", t_the_month_says_what_is_not_known},
            {"the_month_writes_the_sign_after_the_amount", t_the_month_writes_the_sign_after_the_amount},
            {"the_ways_out_of_a_night_s_money_stand_at_the_left", t_the_ways_out_of_a_night_s_money_stand_at_the_left},
            {"the_costs_and_the_tips_are_read_for_an_owner_alone", t_the_costs_and_the_tips_are_read_for_an_owner_alone},
            {"what_was_sold_is_read_for_an_owner_alone", t_what_was_sold_is_read_for_an_owner_alone},
            {"the_cards_of_what_was_sold_are_drawn", t_the_cards_of_what_was_sold_are_drawn},
            {"the_block_is_drawn_wide_and_narrow", t_the_block_is_drawn_wide_and_narrow},
            {"somebody_who_is_no_owner_sees_no_money", t_somebody_who_is_no_owner_sees_no_money},
            {"the_read_is_refused_before_a_state_is_read", t_the_read_is_refused_before_a_state_is_read},
            {"the_look_only_login_gets_the_income", t_the_look_only_login_gets_the_income})
