#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/form_setup/tests/form_setup_bench.h"

static const char PARTS_REFUSAL[] =
    "Refused: parts must be a list of title, date, short, full, lineup, dress and prices, each at most once.\n";
static const char VARIANTS_REFUSAL[] =
    "Refused: variants must be a list of at most 4 different picture names of a-z, 0-9 and -, 32 bytes each.\n";

typedef struct form_route_case {
    const char *args;
    const char *reply;
} form_route_case;

static void form_route_open(ctest_t *test) {
    CHECK(test, form_setup_bench_open());
    form_setup_bench_route(3u, 1u, "bg");
}

static bool form_route_sent(editorial_route_form_set *form) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (form_setup_bench_count(EDITORIAL_ROUTE_FORM_SET) != 1u) return false;
    if (!form_setup_bench_output(EDITORIAL_ROUTE_FORM_SET, &head, &payload) || head.len != 140u) return false;
    memcpy(form, payload, sizeof *form);
    return editorial_route_form_valid(form);
}

static void form_route_refused(ctest_t *test, const char *args, const char *reply) {
    CHECK_EQ_I64(test, form_setup_bench_submit(args), EVTEST_OK);
    CHECK_EQ_STR(test, form_setup_bench_reply(), reply);
    CHECK(test, form_setup_bench_failed());
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_ROUTE_FORM_SET), 0u);
}

static void form_route_table(ctest_t *test, const form_route_case *cases, size_t count) {
    for (size_t index = 0u; index < count; index++) form_route_refused(test, cases[index].args, cases[index].reply);
}

static void t_an_owner_sets_a_form_and_hears_what_the_next_draft_looks_like(ctest_t *test) {
    editorial_route_form_set form;
    editorial_setup_audited audit;
    form_route_open(test);
    CHECK_EQ_I64(test, form_setup_bench_submit(
        "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[\"title\",\"date\",\"short\"],"
        "\"date_style\":\"short\",\"lang_two\":\"en\",\"text_max_chars\":1024,\"image_max\":1,"
        "\"variants\":[\"square\",\"portrait\"]}"), EVTEST_OK);
    CHECK_EQ_STR(test, form_setup_bench_reply(),
                 "Drafts for route 3: title, short date, short text, no prices, Bulgarian and English, "
                 "text up to 1024 characters, at most 1 picture, square before portrait.\n");
    CHECK(test, !form_setup_bench_failed());
    CHECK(test, form_route_sent(&form));
    CHECK_EQ_U64(test, form.route_id, 3u);
    CHECK_EQ_U64(test, form.parts, 7u);
    CHECK_EQ_U64(test, form.date_style, 0u);
    CHECK_EQ_U64(test, form.image_max, 1u);
    CHECK_EQ_U64(test, form.variant_count, 2u);
    CHECK_EQ_U64(test, form.enabled, 1u);
    CHECK_EQ_U64(test, form.text_max_chars, 1024u);
    CHECK_EQ_MEM(test, form.lang_two, 2u, "en", 2u);
    CHECK_EQ_STR(test, form.variants, "square");
    CHECK_EQ_STR(test, form.variants + 32, "portrait");
    CHECK(test, form_setup_bench_audit(&audit));
    CHECK_EQ_U64(test, audit.setting_kind, 18u);
    CHECK_EQ_U64(test, audit.outcome, EDITORIAL_SETUP_OUTCOME_ALLOWED);
}

static void t_the_smallest_and_the_largest_form_are_taken(ctest_t *test) {
    static const editorial_channel_desc google = {.service = 3u};
    editorial_route_form_set form;
    form_route_open(test);
    form_setup_bench_channel(1u, &google);
    form_setup_bench_route(64u, 16u, "en");
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],"
                                               "\"date_style\":\"long\",\"image_max\":0,\"text_max_chars\":80}"),
                 EVTEST_OK);
    CHECK(test, form_route_sent(&form));
    CHECK_EQ_STR(test, form_setup_bench_reply(),
                 "Drafts for route 3: an empty text, Bulgarian, text up to 80 characters, no pictures.\n");
    CHECK_EQ_I64(test, form_setup_bench_submit(
        "{\"kind\":\"route_form\",\"route_id\":64,\"channel\":16,\"parts\":[\"title\",\"date\",\"short\",\"full\","
        "\"lineup\",\"dress\",\"prices\"],\"date_style\":\"long\",\"image_max\":4,\"text_max_chars\":8192,"
        "\"variants\":[\"a\",\"b\",\"c\",\"abcdefghijklmnopqrstuvwxyz012345\"]}"), EVTEST_OK);
    CHECK(test, form_route_sent(&form));
    CHECK_EQ_U64(test, form.parts, 127u);
    CHECK_EQ_U64(test, form.variant_count, 4u);
    CHECK_EQ_STR(test, form_setup_bench_reply(),
                 "Drafts for route 64: title, long date, short text, full text, line-up, dress code, prices, English, "
                 "text up to 8192 characters, at most 4 pictures, a before b before c before "
                 "abcdefghijklmnopqrstuvwxyz012345.\n");
}

static void t_each_address_field_is_checked(ctest_t *test) {
    static const form_route_case cases[] = {
        {"{\"kind\":\"route_form\",\"route_id\":0,\"channel\":1}", "Refused: route_id must be 1..64.\n"},
        {"{\"kind\":\"route_form\",\"route_id\":65,\"channel\":1}", "Refused: route_id must be 1..64.\n"},
        {"{\"kind\":\"route_form\",\"route_id\":\"3\",\"channel\":1}", "Refused: route_id must be 1..64.\n"},
        {"{\"kind\":\"route_form\",\"channel\":1}", "Refused: route_id must be 1..64.\n"},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":0}", "Refused: channel must be 1..16.\n"},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":17}", "Refused: channel must be 1..16.\n"},
        {"{\"kind\":\"route_form\",\"route_id\":3}", "Refused: channel must be 1..16.\n"},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"enabled\":1}",
         "Refused: enabled must be true or false.\n"},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"story\":true}",
         "Refused: route_form takes only route_id, channel, enabled, parts, date_style, lang_two, text_max_chars, "
         "image_max and variants.\n"},
    };
    form_route_open(test);
    form_route_table(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_parts_and_date_style_are_checked(ctest_t *test) {
    static const form_route_case cases[] = {
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"date_style\":\"short\",\"image_max\":1}",
         PARTS_REFUSAL},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":\"title\"}", PARTS_REFUSAL},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[\"price\"]}", PARTS_REFUSAL},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[1]}", PARTS_REFUSAL},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[\"date\",\"date\"]}", PARTS_REFUSAL},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"image_max\":0}",
         "Refused: date_style must be short or long.\n"},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"full\"}",
         "Refused: date_style must be short or long.\n"},
    };
    form_route_open(test);
    form_route_table(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_form_with_parts_needs_the_title_or_the_date(ctest_t *test) {
    static const char neither[] = "Refused: parts needs title or date: a draft needs the title or the date, otherwise a "
                                  "long text can leave nothing to post.\n";
    form_route_open(test);
    form_route_refused(test,
                       "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[\"short\",\"full\",\"lineup\","
                       "\"dress\",\"prices\"],\"date_style\":\"long\",\"image_max\":0}", neither);
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,"
                                               "\"parts\":[\"date\",\"full\"],\"date_style\":\"long\",\"image_max\":0}"),
                 EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_ROUTE_FORM_SET), 1u);
}

static void t_the_second_language_and_the_numbers_are_checked(ctest_t *test) {
    static const form_route_case cases[] = {
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\","
         "\"lang_two\":\"EN\",\"image_max\":0}", "Refused: lang_two must be two lowercase letters, such as en or bg.\n"},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\","
         "\"lang_two\":\"eng\",\"image_max\":0}", "Refused: lang_two must be two lowercase letters, such as en or bg.\n"},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\"}",
         "Refused: image_max must be 0..4.\n"},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\",\"image_max\":5}",
         "Refused: image_max must be 0..4.\n"},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\",\"image_max\":0,"
         "\"text_max_chars\":-1}", "Refused: text_max_chars must be 0 (the channel's own) or up to 8192.\n"},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\",\"image_max\":0,"
         "\"text_max_chars\":8193}", "Refused: text_max_chars must be 0 (the channel's own) or up to 8192.\n"},
    };
    form_route_open(test);
    form_route_table(test, cases, sizeof cases / sizeof cases[0]);
}

static evtest_rc form_route_length(uint32_t chars, const char *lang) {
    char args[192];
    (void)snprintf(args, sizeof args, "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[\"title\"],"
                   "\"date_style\":\"long\",\"image_max\":0,%s\"text_max_chars\":%u}", lang, chars);
    return form_setup_bench_submit(args);
}

static void form_route_length_is(ctest_t *test, uint32_t chars, const char *lang, const char *refusal) {
    CHECK_EQ_I64(test, form_route_length(chars, lang), EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_ROUTE_FORM_SET), refusal == NULL ? 1u : 0u);
    if (refusal != NULL) CHECK_EQ_STR(test, form_setup_bench_reply(), refusal);
}

static void t_a_text_limit_too_small_for_a_date_and_a_title_is_refused(ctest_t *test) {
    static const char two[] = "\"lang_two\":\"en\",";
    form_route_open(test);
    form_route_length_is(test, 1u, "",
                         "Refused: text_max_chars 1: the smallest is 80, or 0 for the channel's own limit.\n");
    form_route_length_is(test, 79u, "",
                         "Refused: text_max_chars 79: the smallest is 80, or 0 for the channel's own limit.\n");
    form_route_length_is(test, 80u, "", NULL);
    form_route_length_is(test, 166u, two, "Refused: text_max_chars 166: with two languages the smallest is 167, "
                                          "or 0 for the channel's own limit.\n");
    form_route_length_is(test, 167u, two, NULL);
    form_route_length_is(test, 0u, two, NULL);
}

static void t_picture_names_are_checked(ctest_t *test) {
    static const form_route_case cases[] = {
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\",\"image_max\":1,"
         "\"variants\":\"square\"}", VARIANTS_REFUSAL},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\",\"image_max\":1,"
         "\"variants\":[\"a\",\"b\",\"c\",\"d\",\"e\"]}", VARIANTS_REFUSAL},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\",\"image_max\":1,"
         "\"variants\":[\"abcdefghijklmnopqrstuvwxyz0123456\"]}", VARIANTS_REFUSAL},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\",\"image_max\":1,"
         "\"variants\":[\"Square\"]}", VARIANTS_REFUSAL},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\",\"image_max\":1,"
         "\"variants\":[\"\"]}", VARIANTS_REFUSAL},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\",\"image_max\":2,"
         "\"variants\":[\"square\",\"square\"]}", VARIANTS_REFUSAL},
        {"{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\",\"image_max\":0,"
         "\"variants\":[\"square\"]}", "Refused: variants need image_max above 0.\n"},
    };
    form_route_open(test);
    form_route_table(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_form_needs_a_set_route_of_that_channel(ctest_t *test) {
    editorial_setup_audited audit;
    form_route_open(test);
    form_route_refused(test,
                       "{\"kind\":\"route_form\",\"route_id\":4,\"channel\":1,\"parts\":[],\"date_style\":\"long\","
                       "\"image_max\":0}", "Refused: route 4 is not set.\n");
    form_route_refused(test,
                       "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":2,\"parts\":[],\"date_style\":\"long\","
                       "\"image_max\":0}", "Refused: route 3 belongs to channel 1, not 2.\n");
    CHECK(test, form_setup_bench_audit(&audit));
    CHECK_EQ_U64(test, audit.outcome, EDITORIAL_SETUP_OUTCOME_INVALID);
    form_route_refused(test,
                       "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\","
                       "\"lang_two\":\"bg\",\"image_max\":0}",
                       "Refused: lang_two adds nothing to route 3, which writes in bg; one of the two languages must "
                       "be bg and the other not.\n");
}

static void t_what_the_channel_cannot_send_is_refused_with_the_reason(ctest_t *test) {
    editorial_channel_desc desc = {.image_min = 1u, .image_max = 2u, .text_max_chars = 4096u,
                                   .caption_max_chars = 1024u};
    form_route_open(test);
    form_setup_bench_channel(1u, &desc);
    form_route_refused(test,
                       "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\","
                       "\"image_max\":3}", "Refused: image_max 3: channel 1 sends at most 2 pictures.\n");
    form_route_refused(test,
                       "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\","
                       "\"image_max\":0}", "Refused: image_max 0: channel 1 needs at least 1 picture.\n");
    form_route_refused(test,
                       "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\","
                       "\"image_max\":2,\"text_max_chars\":1025}",
                       "Refused: text_max_chars 1025: channel 1 takes at most 1024 characters under a picture.\n");
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[\"title\"],"
                                               "\"date_style\":\"long\",\"image_max\":2,\"text_max_chars\":1024}"),
                 EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_ROUTE_FORM_SET), 1u);
}

static void t_a_channel_without_pictures_or_limits(ctest_t *test) {
    editorial_channel_desc desc = {.text_max_chars = 100u, .caption_max_chars = 50u};
    form_route_open(test);
    form_setup_bench_channel(1u, &desc);
    form_route_refused(test,
                       "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\","
                       "\"image_max\":0,\"text_max_chars\":101}",
                       "Refused: text_max_chars 101: channel 1 takes at most 100 characters.\n");
    form_route_refused(test,
                       "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\","
                       "\"image_max\":1}", "Refused: image_max 1: channel 1 sends at most 0 pictures.\n");
    desc.flags = EDITORIAL_CHAN_IMAGE_UNLIMITED | EDITORIAL_CHAN_TEXT_UNLIMITED;
    form_setup_bench_channel(1u, &desc);
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[\"title\"],"
                                               "\"date_style\":\"long\",\"image_max\":4,\"text_max_chars\":8192}"),
                 EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_ROUTE_FORM_SET), 1u);
}

static void t_an_empty_parts_list_needs_a_channel_with_the_events_own_fields(ctest_t *test) {
    static const char bare[] = "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[],\"date_style\":\"long\","
                               "\"image_max\":0}";
    static const char refusal[] = "Refused: an empty parts list gives a post without a text. Only a channel that sends the "
                                  "event's title, date and button as its own fields (Google event posts) takes it; name "
                                  "title or date in parts.\n";
    editorial_channel_desc desc = {.service = 1u};
    form_route_open(test);
    form_route_refused(test, bare, refusal);
    form_setup_bench_channel(1u, &desc);
    form_route_refused(test, bare, refusal);
    desc.service = 3u;
    form_setup_bench_channel(1u, &desc);
    CHECK_EQ_I64(test, form_setup_bench_submit(bare), EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_ROUTE_FORM_SET), 1u);
}

static void t_an_owner_removes_a_form(ctest_t *test) {
    static const char remove[] = "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"enabled\":false}";
    posting_route_form held = {.route_id = 3u, .channel = 1u, .enabled = 1u};
    editorial_route_form_set form;
    editorial_setup_audited audit;
    form_route_open(test);
    form_route_refused(test, remove, "Not found: that route has no form for that channel.\n");
    CHECK(test, form_setup_bench_audit(&audit));
    CHECK_EQ_U64(test, audit.outcome, EDITORIAL_SETUP_OUTCOME_NOT_FOUND);
    CHECK(test, posting_route_take_form(&form_setup_bench_content()->places, &held));
    CHECK_EQ_I64(test, form_setup_bench_submit(remove), EVTEST_OK);
    CHECK_EQ_STR(test, form_setup_bench_reply(), "Drafts for route 3: as before.\n");
    CHECK(test, form_route_sent(&form));
    CHECK_EQ_U64(test, form.enabled, 0u);
    CHECK_EQ_U64(test, form.image_max, 0u);
    form_route_refused(test,
                       "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"enabled\":false,\"image_max\":0}",
                       "Refused: enabled false removes the form; give only route_id and channel with it.\n");
}

static void t_only_an_active_owner_and_only_these_kinds(ctest_t *test) {
    form_route_open(test);
    CHECK_EQ_I64(test, form_setup_bench_call("{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,"
                                             "\"enabled\":false}", 2u, 18u), EVTEST_OK);
    CHECK_EQ_STR(test, form_setup_bench_reply(), "Refused: only an active owner may use posting setup actions.\n");
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_ROUTE_FORM_SET), 0u);
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"route_story\",\"route_id\":3,\"channel\":1}"), EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_CALL_REPLY), 0u);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_SETUP_AUDITED), 0u);
    CHECK_EQ_I64(test, form_setup_bench_call("{\"kind\":\"route_form\"}", 1u, 17u), EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_CALL_REPLY), 0u);
}

CTEST_SUITE("form_setup_route",
            {"an_owner_sets_a_form_and_hears_what_the_next_draft_looks_like",
             t_an_owner_sets_a_form_and_hears_what_the_next_draft_looks_like},
            {"the_smallest_and_the_largest_form_are_taken", t_the_smallest_and_the_largest_form_are_taken},
            {"each_address_field_is_checked", t_each_address_field_is_checked},
            {"parts_and_date_style_are_checked", t_parts_and_date_style_are_checked},
            {"a_form_with_parts_needs_the_title_or_the_date", t_a_form_with_parts_needs_the_title_or_the_date},
            {"the_second_language_and_the_numbers_are_checked", t_the_second_language_and_the_numbers_are_checked},
            {"a_text_limit_too_small_for_a_date_and_a_title_is_refused",
             t_a_text_limit_too_small_for_a_date_and_a_title_is_refused},
            {"picture_names_are_checked", t_picture_names_are_checked},
            {"a_form_needs_a_set_route_of_that_channel", t_a_form_needs_a_set_route_of_that_channel},
            {"what_the_channel_cannot_send_is_refused_with_the_reason",
             t_what_the_channel_cannot_send_is_refused_with_the_reason},
            {"a_channel_without_pictures_or_limits", t_a_channel_without_pictures_or_limits},
            {"an_owner_removes_a_form", t_an_owner_removes_a_form},
            {"an_empty_parts_list_needs_a_channel_with_the_events_own_fields",
             t_an_empty_parts_list_needs_a_channel_with_the_events_own_fields},
            {"only_an_active_owner_and_only_these_kinds", t_only_an_active_owner_and_only_these_kinds})
