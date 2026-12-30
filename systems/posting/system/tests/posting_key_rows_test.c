#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/keybook/keybook.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/posting_key_room.h"
#include "systems/posting/system/posting_system.h"

enum { KEY_ROWS_TEXT = 8192, KEY_ROWS_RUN = 8, KEY_ROWS_HEX = 2 * KEYBOOK_FINGERPRINT_BYTES + 1 };

static const char KEY_ROWS_MARK[] = "7046831952:MarkedValueThatMustNeverBeSeenAbc";

static posting_key_room key_rows_room;
static keybook key_rows_book;
static char key_rows_text[KEY_ROWS_TEXT];

static bool posting_key_rows_marked(void) {
    for (size_t place = 0u; place + KEY_ROWS_RUN < sizeof KEY_ROWS_MARK; place++) {
        char part[KEY_ROWS_RUN + 1] = {0};
        memcpy(part, KEY_ROWS_MARK + place, KEY_ROWS_RUN);
        if (strstr(key_rows_text, part) != NULL) return true;
    }
    return false;
}

static void posting_key_rows_hex(const uint8_t *bytes, size_t count, char *hex) {
    for (size_t index = 0u; index < count; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", bytes[index]);
}

static void posting_key_rows_screen(ctest_t *test, const keybook_fact *fact) {
    posting_key_row row = {.number = 1u, .account = KEYBOOK_ACCOUNT_TEST, .form = KEYBOOK_FORM_BOT_TOKEN, .source = fact->source,
                           .change = fact->change, .person = fact->person, .seconds = fact->seconds, .set = fact->set};
    posting_key_ask ask = {.rows = &row, .row_count = 1u, .room = &key_rows_room, .person = 1u};
    core_buf_t text;
    memcpy(row.check_code, fact->fingerprint, sizeof row.check_code);
    row.service = core_str_from_cstr("Telegram");
    row.title = core_str_from_cstr("Bot token");
    memset(key_rows_text, 0, sizeof key_rows_text);
    CHECK(test, core_buf_init(&text, key_rows_text, sizeof key_rows_text - 1u));
    CHECK(test, posting_key_screen(&posting_system, &ask, &text));
}

static void t_posting_key_rows_the_screen_holds_the_check_code_and_nothing_more_of_a_value(ctest_t *test) {
    static const uint8_t salt[KEYBOOK_SALT_BYTES] = {3u, 1u, 4u};
    keybook_by who = {.person = 1u, .seconds = 1800000060u, .source = KEYBOOK_SOURCE_PERSON};
    core_str_t name = core_str_from_cstr(posting_keys_rules[0].name);
    keybook_fact fact;
    char code[KEY_ROWS_HEX] = {0};
    char rest[KEY_ROWS_HEX] = {0};
    CHECK_EQ_I64(test, keybook_new(&key_rows_book, salt), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_set(&key_rows_book, name, core_str_from_cstr(KEY_ROWS_MARK), &who), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_facts(&key_rows_book, name, &fact), KEYBOOK_OK);
    posting_key_rows_screen(test, &fact);
    posting_key_rows_hex(fact.fingerprint, POSTING_KEY_CHECK_BYTES, code);
    posting_key_rows_hex(fact.fingerprint + POSTING_KEY_CHECK_BYTES, KEYBOOK_FINGERPRINT_BYTES - POSTING_KEY_CHECK_BYTES, rest);
    CHECK(test, strstr(key_rows_text, code) != NULL);
    CHECK(test, strstr(key_rows_text, rest) == NULL);
    CHECK(test, !posting_key_rows_marked());
}

enum { KEY_ROOM_EMAIL = 254, KEY_ROOM_KEY_BYTES = 8, KEY_ROOM_ROUND = 4 };
enum { KEY_ROOM_COMPONENTS = 480, KEY_ROOM_VALUES = 1000 - 16, KEY_ROOM_BYTES = 24576 - 1024 };

static const uint64_t KEY_ROOM_LATE = 4102444799u;

typedef struct key_room_count {
    size_t components;
    size_t values;
    size_t bytes;
} key_room_count;

static size_t posting_key_room_string(const char *text, key_room_count *count) {
    size_t length = 1u;
    while (text[length] != '\0' && text[length] != '"') length += text[length] == '\\' ? 2u : 1u;
    size_t inside = length - 1u;
    count->bytes += KEY_ROOM_KEY_BYTES + (inside + KEY_ROOM_ROUND - 1u) / KEY_ROOM_ROUND * KEY_ROOM_ROUND;
    if (text[length + 1u] != ':') count->values++;
    return length + 1u;
}

static key_room_count posting_key_room_counted(const char *text) {
    key_room_count count = {0};
    for (size_t place = 0u; text[place] != '\0';) {
        char here = text[place];
        if (strncmp(text + place, "\"component\":", 12u) == 0) count.components++;
        if (here == '"') {
            place += posting_key_room_string(text + place, &count);
        } else if (strchr("{}[]:,\n ", here) != NULL) {
            if (here == '{' || here == '[') count.values++;
            place++;
        } else {
            count.values++;
            place += strcspn(text + place, ",}]\n");
        }
    }
    return count;
}

static void posting_key_room_row(size_t index, bool set, posting_key_row *row) {
    const keybook_rule *rule = &posting_keys_rules[index];
    *row = (posting_key_row){.service = core_str_from_cstr(rule->service), .title = core_str_from_cstr(rule->title),
                             .hint = core_str_from_cstr(rule->hint), .number = rule->number, .account = rule->account,
                             .form = rule->form, .change = UINT32_MAX, .person = 2u, .seconds = KEY_ROOM_LATE,
                             .source = KEYBOOK_SOURCE_PERSON, .set = set, .removed = !set, .has_previous = true};
    memset(row->check_code, 0xff, sizeof row->check_code);
}

static void posting_key_room_full(ctest_t *test, bool set) {
    static posting_key_row rows[POSTING_KEYS_ROWS];
    static char email[KEY_ROOM_EMAIL + 1];
    static char page[65536];
    posting_key_ask ask = {.rows = rows, .row_count = POSTING_KEYS_ROWS, .room = &key_rows_room, .person = 1u};
    core_buf_t text;
    memset(email, 'a', KEY_ROOM_EMAIL);
    ask.email = core_str_from_cstr(email);
    ask.run = core_str_from_cstr("00112233445566778899aabbccddeeff");
    for (size_t index = 0u; index < POSTING_KEYS_ROWS; index++) posting_key_room_row(index, set, &rows[index]);
    memset(page, 0, sizeof page);
    CHECK(test, core_buf_init(&text, page, sizeof page - 1u));
    CHECK(test, posting_key_screen(&posting_system, &ask, &text));
    key_room_count count = posting_key_room_counted(page);
    CHECK(test, count.components > 0u && count.components <= KEY_ROOM_COMPONENTS);
    CHECK(test, count.values > 0u && count.values <= KEY_ROOM_VALUES);
    CHECK(test, count.bytes > 0u && count.bytes <= KEY_ROOM_BYTES);
}

static void t_posting_key_rows_the_fullest_page_stays_inside_what_the_screen_takes(ctest_t *test) {
    posting_key_room_full(test, true);
    posting_key_room_full(test, false);
}

CTEST_SUITE("posting_key_rows",
            {"the_screen_holds_the_check_code_and_nothing_more_of_a_value",
             t_posting_key_rows_the_screen_holds_the_check_code_and_nothing_more_of_a_value},
            {"the_fullest_page_stays_inside_what_the_screen_takes",
             t_posting_key_rows_the_fullest_page_stays_inside_what_the_screen_takes})
