#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/keybook/keybook.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/posting_system.h"

enum { KEY_ROWS_TEXT = 8192, KEY_ROWS_RUN = 8, KEY_ROWS_HEX = 2 * KEYBOOK_FINGERPRINT_BYTES + 1 };

static const char KEY_ROWS_MARK[] = "7046831952:MarkedValueThatMustNeverBeSeenAbc";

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
    posting_key_ask ask = {.rows = &row, .row_count = 1u, .person = 1u};
    core_buf_t text;
    memcpy(row.check_code, fact->fingerprint, sizeof row.check_code);
    row.service = core_str_from_cstr("Telegram");
    row.title = core_str_from_cstr("Bot token");
    memset(key_rows_text, 0, sizeof key_rows_text);
    CHECK(test, core_buf_init(&text, key_rows_text, sizeof key_rows_text - 1u));
    CHECK(test, posting_key_screen(NULL, &ask, &text));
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

CTEST_SUITE("posting_key_rows",
            {"the_screen_holds_the_check_code_and_nothing_more_of_a_value",
             t_posting_key_rows_the_screen_holds_the_check_code_and_nothing_more_of_a_value})
