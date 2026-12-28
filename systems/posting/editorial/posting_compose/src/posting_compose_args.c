#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/posting/editorial/posting_compose/src/posting_compose_internal.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

static const int64_t COMPOSE_FIRST_START_UTC = 1;
static const int64_t COMPOSE_LAST_START_UTC = 7258031999;

static const char *const COMPOSE_NAMES[] = {"key", "channel", "lang", "brand", "start_utc", "text", "image_url", "events"};
static const args_keys COMPOSE_KEYS = {
    .names = COMPOSE_NAMES, .count = 8, .echo = ARGS_ECHO_NONE,
    .before = "Refused: unknown argument; the arguments are key, channel, lang, brand, start_utc, text, image_url, events and week.\n"};

static const char *const COMPOSE_WEEK_NAMES[] = {"week", "channel", "lang", "brand", "links", "with_picture"};
static const args_keys COMPOSE_WEEK_KEYS = {
    .names = COMPOSE_WEEK_NAMES, .count = 6, .echo = ARGS_ECHO_NONE,
    .before = "Refused: to propose a week give only week, channel, lang, brand, links and with_picture.\n"};

static const char *const COMPOSE_REPLACE_NAMES[] = {"post_id", "image_url"};
static const args_keys COMPOSE_REPLACE_KEYS = {
    .names = COMPOSE_REPLACE_NAMES, .count = 2, .echo = ARGS_ECHO_NONE,
    .before = "Refused: to replace a picture give only post_id and image_url.\n"};

static const char POST_RULE[] = "Refused: post_id must be the 32 hex digits of a post; use waiting to find it.\n";
static const char IMAGE_MISSING[] = "Refused: give image_url, the new picture's public address, together with post_id.\n";
static const char IMAGE_RULE[] = "Refused: image_url must be one address as text; a post takes one picture here.\n";

static const args_field POST_FIELD = {.name = "post_id", .missing = POST_RULE, .wrong = POST_RULE};
static const args_field IMAGE_FIELD = {.name = "image_url", .missing = NULL, .wrong = IMAGE_RULE};
static const args_field NEW_IMAGE_FIELD = {.name = "image_url", .missing = IMAGE_MISSING, .wrong = IMAGE_RULE};

static const char KEY_RULE[] = "Refused: key must be 1..64 characters of a-z, 0-9 and -.\n";
static const char LANG_RULE[] = "Refused: lang must be two lowercase letters.\n";
static const char TEXT_RULE[] = "Refused: text must be 1..8192 bytes of UTF-8.\n";
static const char TEXT_MISSING[] = "Refused: the text is missing or empty. Call compose again with text set to the words of the post.\n";
static const char CHANNEL_RULE[] = "Refused: channel must be 1..16.\n";
static const char BRAND_RULE[] = "Refused: brand must be 1..8.\n";
static const char START_RULE[] = "Refused: start_utc must be UTC seconds after 0 and before 7258032000.\n";
static const char WEEK_RULE[] = "Refused: week must be a real date written YYYY-MM-DD.\n";
static const char LINKS_RULE[] = "Refused: links must be true or false.\n";
static const char WITH_PICTURE_RULE[] = "Refused: with_picture must be true or false.\n";

static const args_field KEY_FIELD = {.name = "key", .missing = KEY_RULE, .wrong = KEY_RULE};
static const args_field LANG_FIELD = {.name = "lang", .missing = LANG_RULE, .wrong = LANG_RULE};
static const args_field TEXT_FIELD = {.name = "text", .missing = TEXT_MISSING, .wrong = TEXT_RULE};
static const args_field WEEK_FIELD = {.name = "week", .missing = WEEK_RULE, .wrong = WEEK_RULE};
static const args_field LINKS_FIELD = {.name = "links", .missing = NULL, .wrong = LINKS_RULE};
static const args_field WITH_PICTURE_FIELD = {.name = "with_picture", .missing = NULL, .wrong = WITH_PICTURE_RULE};
static const args_field CHANNEL_FIELD = {.name = "channel", .missing = CHANNEL_RULE, .wrong = CHANNEL_RULE,
                                         .low = 1, .high = EDITORIAL_CHANNELS_MAX};
static const args_field BRAND_FIELD = {.name = "brand", .missing = BRAND_RULE, .wrong = BRAND_RULE,
                                       .low = 1, .high = EDITORIAL_BRANDS_MAX};

static void read_start(args_reader *reader, posting_compose_input *input) {
    args_field field = {.name = "start_utc", .missing = START_RULE, .wrong = START_RULE,
                        .low = COMPOSE_FIRST_START_UTC, .high = COMPOSE_LAST_START_UTC};
    (void)args_i64(reader, &field, &input->start_utc);
}

static bool lower_letter(unsigned char letter) {
    return letter >= 'a' && letter <= 'z';
}

static bool key_valid(core_str_t key) {
    if (key.len == 0 || key.len > POSTING_COMPOSE_KEY_MAX) return false;
    for (size_t index = 0; index < key.len; index++) {
        unsigned char letter = (unsigned char)key.ptr[index];
        bool digit = letter >= '0' && letter <= '9';
        if (!lower_letter(letter) && !digit && letter != '-') return false;
    }
    return true;
}

static void read_key(args_reader *reader, posting_compose_input *input) {
    if (args_string(reader, &KEY_FIELD, &input->key) != ARGS_GIVEN) return;
    if (!key_valid(input->key)) args_fail(reader, KEY_RULE);
}

static void read_lang(args_reader *reader, posting_compose_input *input) {
    core_str_t lang = {NULL, 0};
    if (args_string(reader, &LANG_FIELD, &lang) != ARGS_GIVEN) return;
    if (lang.len != EDITORIAL_LANG_BYTES || !lower_letter((unsigned char)lang.ptr[0]) ||
        !lower_letter((unsigned char)lang.ptr[1])) {
        args_fail(reader, LANG_RULE);
        return;
    }
    memcpy(input->lang, lang.ptr, EDITORIAL_LANG_BYTES);
}

static void read_small(args_reader *reader, const args_field *field, uint8_t *out) {
    uint64_t value = 0;
    if (args_u64(reader, field, &value) != ARGS_GIVEN) return;
    if (value > UINT8_MAX) {
        args_fail(reader, field->wrong);
        return;
    }
    memcpy(out, &value, sizeof *out);
}

static void read_text(args_reader *reader, posting_compose_input *input) {
    if (args_string(reader, &TEXT_FIELD, &input->text) != ARGS_GIVEN) return;
    if (!posting_utf8_says_something(input->text.ptr, input->text.len)) args_fail(reader, TEXT_MISSING);
}

static bool refuse_words(const posting_compose_run *run, const core_buf_t *words) {
    posting_compose_answer answer = {.words = {.ptr = words->data, .len = words->len},
                                     .audit_outcome = POSTING_AUDIT_INVALID, .reason = POSTING_REASON_BAD_ARGS};
    posting_compose_answer_call(run, &answer);
    return false;
}

static bool text_fits(const posting_compose_run *run, core_str_t text) {
    if (text.len <= EDITORIAL_TEXT_MAX) return true;
    posting_compose_refuse(run, POSTING_AUDIT_REFUSED, POSTING_REASON_TOO_LONG, TEXT_RULE);
    return false;
}

static bool text_is_clean(const posting_compose_run *run, core_str_t *text) {
    posting_view_buf words = {.data = run->scratch->text, .cap = sizeof run->scratch->text};
    posting_compose_answer answer = {.audit_outcome = POSTING_AUDIT_REFUSED, .reason = POSTING_REASON_UNSEEN_SIGN};
    text_signs_found *signs = &run->scratch->signs;
    *signs = text_signs_look(*text);
    if (signs->tabs + signs->breaks + signs->refused == 0u) return true;
    if (text_signs_clean(text, run->scratch->text, sizeof run->scratch->text)) return true;
    text_signs_say_refused(&words, *text, signs);
    posting_view_buf_raw(&words, "\n", 1u);
    answer.words = (core_str_t){words.data, words.used};
    posting_compose_answer_call(run, &answer);
    return false;
}

static void read_post_id(args_reader *reader, posting_compose_input *input) {
    core_str_t shown = {NULL, 0};
    if (args_string(reader, &POST_FIELD, &shown) != ARGS_GIVEN) return;
    if (!posting_fields_parse_hex(shown, input->post_id, EDITORIAL_ID_BYTES)) args_fail(reader, POST_RULE);
}

static void read_replacement(args_reader *reader, posting_compose_input *input) {
    input->replacing = true;
    (void)args_known(reader, &COMPOSE_REPLACE_KEYS);
    read_post_id(reader, input);
    input->pictured = args_string(reader, &NEW_IMAGE_FIELD, &input->image) == ARGS_GIVEN;
}

static void read_week_day(args_reader *reader, posting_compose_input *input) {
    core_str_t shown = {NULL, 0};
    int32_t day_num = 0;
    int32_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    if (args_string(reader, &WEEK_FIELD, &shown) != ARGS_GIVEN) return;
    if (!eutime_day_from_text(shown, &day_num)) {
        args_fail(reader, WEEK_RULE);
        return;
    }
    posting_zone_civil_from_day(day_num, &year, &month, &day);
    if (day_num < 0 || year < POSTING_ZONE_FIRST_YEAR || year > POSTING_ZONE_LAST_YEAR) {
        args_fail(reader, WEEK_RULE);
        return;
    }
    input->week_day = day_num;
}

static void read_week(args_reader *reader, posting_compose_input *input) {
    input->proposing = true;
    input->links = true;
    input->with_picture = false;
    (void)args_known(reader, &COMPOSE_WEEK_KEYS);
    read_week_day(reader, input);
    read_small(reader, &CHANNEL_FIELD, &input->channel);
    read_lang(reader, input);
    if (args_value(reader, "brand") != NULL) read_small(reader, &BRAND_FIELD, &input->brand);
    (void)args_bool(reader, &LINKS_FIELD, &input->links);
    (void)args_bool(reader, &WITH_PICTURE_FIELD, &input->with_picture);
}

static void read_events(args_reader *reader, posting_compose_input *input) {
    const json_value_t *events = args_value(reader, "events");
    if (events != NULL && !named_nights_read(events, &input->names)) args_fail(reader, named_nights_form());
}

static void read_new_post(args_reader *reader, posting_compose_input *input) {
    (void)args_known(reader, &COMPOSE_KEYS);
    read_key(reader, input);
    read_small(reader, &CHANNEL_FIELD, &input->channel);
    read_lang(reader, input);
    read_small(reader, &BRAND_FIELD, &input->brand);
    read_start(reader, input);
    read_text(reader, input);
    read_events(reader, input);
    input->pictured = args_string(reader, &IMAGE_FIELD, &input->image) == ARGS_GIVEN;
}

static void read_fields(args_reader *reader, posting_compose_input *input) {
    if (args_value(reader, "week") != NULL) {
        read_week(reader, input);
        return;
    }
    if (args_value(reader, "post_id") != NULL) {
        read_replacement(reader, input);
        return;
    }
    read_new_post(reader, input);
}

bool posting_compose_parse(const posting_compose_run *run, core_str_t tail, posting_compose_input *input) {
    args_reader reader;
    core_arena_t arena;
    core_buf_t words;
    if (!core_arena_init(&arena, run->scratch->arena, sizeof run->scratch->arena) ||
        !core_buf_init(&words, run->scratch->words, sizeof run->scratch->words) ||
        !args_open(&reader, &arena, tail, &words)) {
        posting_compose_refuse(run, POSTING_AUDIT_INVALID, POSTING_REASON_BAD_ARGS,
                               "Refused: the arguments must be one JSON object in valid UTF-8.\n");
        return false;
    }
    read_fields(&reader, input);
    if (args_failing(&reader)) return refuse_words(run, &words);
    return text_fits(run, input->text) && text_is_clean(run, &input->text);
}
