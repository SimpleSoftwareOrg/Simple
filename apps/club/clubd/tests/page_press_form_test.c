#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/enter_income_form.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "apps/club/face/pages.h"
#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screendoc/screendoc.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum { FORM_TEXT_BYTES = 16384, FORM_TYPED = 4, FORM_NIGHT = 20831, FORM_LOOK_BYTES = 128 };

typedef struct form_typed {
    const char *field;
    const char *json;
} form_typed;

static const char FORM_ON[] = "PAGE_BLOCKS=on\nPAGE_PRESS=knowhow,money\n";
static const char FORM_AND_POSTS[] = "PAGE_BLOCKS=on\nPAGE_PRESS=posting,money\n";
static const char form_unable[] = "{\"outcome\":\"not_done\",\"words\":\"No question could be opened just now. Try again.\"}";
static const char form_next_number[] = "42434445464748494a4b4c4d4e4f5051";
static const char FORM_HEAD[] =
    "{\"surfaceId\":\"x\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":"
    "{\"simple_screen\":{\"title\":\"Enter\",\"icon\":\"edit\",\"sources\":{}}}},\"components\":";
static const form_typed form_night[FORM_TYPED] = {
    {"/form/date", "\"2027-01-13\""}, {"/form/bar", "70050"}, {"/form/door", "28000"}, {"/form/visitors", "\"40\""}};

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char form_arena[SCREENDOC_ARENA_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char form_check_arena[SCREENDOC_ARENA_BYTES];
static char form_text[FORM_TEXT_BYTES];
static char form_body[PAGE_ASK_BODY_MAX];
static screendoc form_doc;

static const json_value_t *form_get(const json_value_t *value, const char *key) {
    return json_obj_get(value, core_str_from_cstr(key));
}

static const json_value_t *form_parts(void) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    CORE_ARENA_START(&arena, form_arena);
    return json_parse(&arena, core_str_from_cstr((const char *)enter_income_form), NULL,
                      (json_output_t){&root, NULL}) == JSON_OK ? form_get(root, "document") : NULL;
}

static const char *form_judged(void) {
    static char reasons[SCREENDOC_REASONS_BYTES];
    core_buf_t text;
    core_buf_t said;
    core_arena_t arena;
    CORE_BUF_START(&text, form_text);
    CORE_BUF_START(&said, reasons);
    CORE_ARENA_START(&arena, form_check_arena);
    core_buf_put_str(&text, core_str_from_cstr(FORM_HEAD));
    if (!json_write(&text, form_parts())) return "no parts";
    core_buf_put_char(&text, '}');
    const screendoc_input input = {.text = core_buf_str(&text), .screen = core_str_from_cstr("x"), .rules = &club_documents, .arena = &arena};
    return screendoc_check(&form_doc, &input, &said) ? "" : core_buf_cstr(&said);
}

static const json_value_t *form_event(void) {
    const json_value_t *parts = form_parts();
    for (size_t index = 0; index < json_len(parts); index++) {
        const json_value_t *event = form_get(form_get(json_at(parts, index), "action"), "event");
        if (event != NULL) return event;
    }
    return NULL;
}

static const char *form_value_of(const form_typed *typed, core_str_t path) {
    for (uint32_t index = 0; index < FORM_TYPED; index++) {
        if (core_str_eq(core_str_from_cstr(typed[index].field), path)) return typed[index].json;
    }
    return "null";
}

static const char *form_press(const form_typed *typed) {
    const json_value_t *event = form_event();
    const json_value_t *context = form_get(event, "context");
    core_str_t text = {0};
    core_buf_t body;
    CORE_BUF_START(&body, form_body);
    if (!json_get_str(form_get(event, "name"), &text)) return "";
    core_buf_put_str(&body, core_str_from_cstr("{\"tap\":\""));
    core_buf_put_str(&body, text);
    core_buf_put_str(&body, core_str_from_cstr("\",\"fields\":{"));
    for (size_t index = 0; index < json_len(context); index++) {
        if (index > 0) core_buf_put_char(&body, ',');
        core_buf_put_char(&body, '"');
        core_buf_put_str(&body, json_key_at(context, index));
        core_buf_put_str(&body, core_str_from_cstr("\":"));
        if (!json_get_str(form_get(json_at(context, index), "@path"), &text)) return "";
        core_buf_put_str(&body, core_str_from_cstr(form_value_of(typed, text)));
    }
    core_buf_put_str(&body, core_str_from_cstr("},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}"));
    return core_buf_cstr(&body);
}

static const money_sales_shared_night *form_night_now(void) {
    uint32_t bytes = 0;
    const money_sales_shared_sales *sales = hostsim_state(&clubd_kit_sim, CLUB_MONEY, "money.sales_shared", &bytes);
    return bytes == sizeof *sales ? money_sales_shared_night_of(sales, FORM_NIGHT) : NULL;
}

static bool form_nothing_written(void) {
    return page_ask_in_log(MCP_PRESS_ASKED) == 0;
}

static bool form_asked(void) {
    return page_ask_start(FORM_ON) && page_ask_send(form_press(form_night), "page01") == 200 && page_ask_read_number(page_ask_number);
}

static void t_a_form_that_is_only_a_document_is_asked(ctest_t *test) {
    CHECK_EQ_STR(test, form_judged(), "");
    CHECK(test, form_asked());
    CHECK(test, page_kit_says("{\"outcome\":\"ask\",\"number\":\"") && page_kit_says("\"title\":\"Save the income?\""));
    CHECK(test, page_kit_says("\"lines\":[\"Date: 2027-01-13\",\"Bar: 700.50 euro\",\"Door: 280.00 euro\",\"Visitors: 40\"]"));
    CHECK(test, page_kit_says("\"more\":[\"Nothing is entered for this night yet.\""));
    CHECK(test, page_kit_says("\"yes\":\"Save the income\",\"no\":\"Not now\",\"wait_ms\":1500}"));
    CHECK(test, form_nothing_written());
}

static void t_a_form_that_is_only_a_document_is_done_after_the_yes(ctest_t *test) {
    CHECK(test, form_asked());
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    const money_sales_shared_night *night = form_night_now();
    CHECK(test, night != NULL && night->bar_cents == 70050 && night->door_cents == 28000 && night->visitors == 40);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 1);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ANSWERED), 1);
}

static void t_a_yes_counts_once_and_not_too_early(ctest_t *test) {
    CHECK(test, form_asked());
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"early\""));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"done\""));
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 1);
}

static void t_a_question_lapses_and_can_be_put_away(ctest_t *test) {
    CHECK(test, form_asked());
    CHECK_EQ_U64(test, page_ask_no(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"closed\""));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK(test, form_asked());
    page_ask_pass(PAGE_ASK_LIFE_MS + 1);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK(test, form_nothing_written());
}

static void form_asks_nothing(ctest_t *test, uint16_t status) {
    CHECK_EQ_U64(test, status, 200);
    CHECK_EQ_STR(test, page_kit_reply, form_unable);
    CHECK(test, form_nothing_written());
}

static bool form_hangs_up(void) {
    return hostsim_client_end(&clubd_kit_sim, clubd_kit_sim.client_count, hostsim_now(&clubd_kit_sim)) && page_kit_wait();
}

static void t_no_question_opens_when_drawing_a_number_fails(ctest_t *test) {
    CHECK(test, page_ask_start(FORM_ON));
    page_ask_random_fail = true;
    form_asks_nothing(test, page_ask_send(form_press(form_night), "page01"));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes("00000000000000000000000000000000", "page01"), 400);
    CHECK(test, form_hangs_up());
    CHECK_EQ_U64(test, page_ask_yes(form_next_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK(test, form_nothing_written());
    page_ask_random_fail = false;
    CHECK_EQ_U64(test, page_ask_send(form_press(form_night), "page01"), 200);
    CHECK(test, page_ask_read_number(page_ask_number));
    CHECK_EQ_STR(test, page_ask_number, form_next_number);
}

static void t_a_repeated_draw_gives_no_second_question(ctest_t *test) {
    CHECK(test, form_asked());
    page_ask_random_repeats = true;
    form_asks_nothing(test, page_ask_send(form_press(form_night), "page01"));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    CHECK_EQ_U64(test, page_ask_send(form_press(form_night), "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, form_unable);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 1);
}

static void t_a_post_and_a_form_never_share_a_number(ctest_t *test) {
    const char *post = posts_kit_numbers[POSTS_KIT_WAITING];
    CHECK(test, page_ask_start(FORM_AND_POSTS) && page_ask_compute_hash(post, page_ask_hash));
    CHECK_EQ_U64(test, page_ask_tap_post(post, page_ask_hash, "page01"), 200);
    CHECK(test, page_ask_read_number(page_ask_number));
    page_ask_random_repeats = true;
    form_asks_nothing(test, page_ask_send(form_press(form_night), "page01"));
    page_ask_random_repeats = false;
    CHECK_EQ_U64(test, page_ask_send(form_press(form_night), "page01"), 200);
    CHECK(test, page_ask_read_number(page_ask_number));
    page_ask_random_repeats = true;
    form_asks_nothing(test, page_ask_tap_post(post, page_ask_hash, "page01"));
}

static void t_faults_stand_at_their_fields(ctest_t *test) {
    static const form_typed typed[FORM_TYPED] = {
        {"/form/date", "\"2027-13-01\""}, {"/form/bar", "-5"}, {"/form/door", "null"}, {"/form/visitors", "\"many\""}};
    CHECK(test, page_ask_start(FORM_ON));
    CHECK_EQ_U64(test, page_ask_send(form_press(typed), "page01"), 200);
    CHECK(test, page_kit_says("{\"outcome\":\"faults\",\"words\":\"Nothing changed yet. Look at the marked fields.\",\"faults\":{\"date\":\""));
    CHECK(test, page_kit_says("\",\"bar\":\"") && page_kit_says("\",\"door\":\"") && page_kit_says("\",\"visitors\":\""));
    CHECK(test, form_nothing_written());
}

static void t_a_person_without_the_right_changes_nothing(ctest_t *test) {
    CHECK(test, form_asked());
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_send(form_press(form_night), "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"Refused: only an owner can do this. Nothing changed.\"}");
    CHECK_EQ_U64(test, page_ask_send(form_press(form_night), NULL), 401);
    CHECK(test, form_nothing_written());
}

static void t_what_changed_meanwhile_takes_no_yes(ctest_t *test) {
    CHECK(test, form_asked());
    CHECK(test, keys_kit_call("caller01", "money", "\"action\":\"set_income\",\"date\":\"2027-01-13\",\"bar\":1,\"door\":2"));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"Something changed meanwhile, so nothing was done. "
                                       "Press the button again to see how it stands now.\"}");
    CHECK(test, form_nothing_written());
    CHECK_EQ_I64(test, form_night_now()->bar_cents, 100);
}

static void t_a_look_knows_the_yes_by_the_number_of_its_question(ctest_t *test) {
    static const char *const ends[] = {"\"outcome\":\"unknown\"", "\"outcome\":\"done\""};
    char target[FORM_LOOK_BYTES];
    CHECK(test, form_asked());
    CHECK(test, snprintf(target, sizeof target, "/look?at=/&wide=412&line=38&was=%s", page_ask_number) < FORM_LOOK_BYTES);
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_kit_get(target, "page01"), 200);
    CHECK(test, page_kit_says(ends[0]) && !page_kit_says(ends[1]));
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_U64(test, page_kit_get(target, "page01"), 200);
    CHECK(test, page_kit_says(ends[1]) && page_kit_says(page_ask_number));
}

static void t_a_page_from_before_learns_what_another_saved(ctest_t *test) {
    CHECK(test, page_ask_start(FORM_ON));
    CHECK(test, keys_kit_call("caller01", "money", "\"action\":\"set_income\",\"date\":\"2027-01-13\",\"bar\":100,\"door\":200"));
    CHECK_EQ_U64(test, page_ask_send(form_press(form_night), "page01"), 200);
    CHECK(test, page_kit_says("Stands now: bar 100.00 euro, door 200.00 euro") && !page_kit_says("Nothing is entered"));
    CHECK_EQ_I64(test, form_night_now()->bar_cents, 10000);
}

static void t_a_page_opens_only_what_is_opened_for_pages(ctest_t *test) {
    static const char *const refused[] = {
        ("{\"tap\":\"money.set_income\",\"fields\":{\"date\":\"2027-01-13\",\"bar\":1,\"door\":1,\"confirm\":true},"
         "\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}"),
        "{\"tap\":\"money.set_income\",\"thing\":\"1\",\"seen\":\"1\",\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"tap\":\"money.set_cost\",\"fields\":{\"line\":\"Cleaning\",\"seen\":4},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"tap\":\"money.set_cost\",\"fields\":{\"line\":\"Cleaning\",\"take_back\":true},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"tap\":\"money.set_salaried_person\",\"fields\":{},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"tap\":\"posting.schedule\",\"fields\":{},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"tap\":\"posting.approve\",\"fields\":{},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"tap\":\"notifications.mark_done\",\"fields\":{},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}"};
    CHECK(test, page_ask_start(FORM_ON));
    for (size_t index = 0; index < sizeof refused / sizeof *refused; index++) {
        CHECK_EQ_U64(test, page_ask_send(refused[index], "page01"), 200);
        CHECK_EQ_STR(test, page_kit_reply, page_ask_no_button);
    }
    CHECK(test, page_ask_start(page_ask_off_lines));
    CHECK_EQ_U64(test, page_ask_send(form_press(form_night), "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_button);
    CHECK(test, form_nothing_written());
}

static bool form_cost_ready(void) {
    return page_ask_start(FORM_ON) &&
           keys_kit_call("caller01", "money", "\"action\":\"add_cost_line\",\"name\":\"Cleaning\",\"how\":\"per_night\",\"confirm\":true,\"seen\":0");
}

static uint16_t form_cost(const char *fields) {
    int written = snprintf(form_body, sizeof form_body, "{\"tap\":\"money.set_cost\",\"fields\":%s,\"number\":\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\"}", fields);
    return written > 0 && (size_t)written < sizeof form_body ? page_ask_send(form_body, "page01") : 0;
}

static void t_a_cost_is_shown_before_it_is_saved(ctest_t *test) {
    CHECK(test, form_cost_ready());
    CHECK_EQ_U64(test, form_cost("{\"line\":\"Cleaning\",\"date\":\"2027-01-13\",\"amount\":6000}"), 200);
    CHECK(test, page_kit_says("{\"outcome\":\"faults\",") && page_kit_says("\"faults\":{\"vat\":\""));
    CHECK_EQ_U64(test, form_cost("{\"line\":\"Cleaning\",\"date\":\"2027-01-13\",\"amount\":6000,\"vat\":\"20\"}"), 200);
    CHECK(test, page_kit_says("\"title\":\"Save the cost?\"") && page_kit_says("\"Amount: 60.00 euro\"") && !page_kit_says("confirm"));
    CHECK(test, page_ask_read_number(page_ask_number));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
}

CTEST_SUITE("page_press_form",
            {"a_form_that_is_only_a_document_is_asked", t_a_form_that_is_only_a_document_is_asked},
            {"a_form_that_is_only_a_document_is_done_after_the_yes", t_a_form_that_is_only_a_document_is_done_after_the_yes},
            {"a_yes_counts_once_and_not_too_early", t_a_yes_counts_once_and_not_too_early},
            {"a_question_lapses_and_can_be_put_away", t_a_question_lapses_and_can_be_put_away},
            {"no_question_opens_when_drawing_a_number_fails", t_no_question_opens_when_drawing_a_number_fails},
            {"a_repeated_draw_gives_no_second_question", t_a_repeated_draw_gives_no_second_question},
            {"a_post_and_a_form_never_share_a_number", t_a_post_and_a_form_never_share_a_number},
            {"faults_stand_at_their_fields", t_faults_stand_at_their_fields},
            {"a_person_without_the_right_changes_nothing", t_a_person_without_the_right_changes_nothing},
            {"what_changed_meanwhile_takes_no_yes", t_what_changed_meanwhile_takes_no_yes},
            {"a_look_knows_the_yes_by_the_number_of_its_question", t_a_look_knows_the_yes_by_the_number_of_its_question},
            {"a_page_from_before_learns_what_another_saved", t_a_page_from_before_learns_what_another_saved},
            {"a_page_opens_only_what_is_opened_for_pages", t_a_page_opens_only_what_is_opened_for_pages},
            {"a_cost_is_shown_before_it_is_saved", t_a_cost_is_shown_before_it_is_saved})
