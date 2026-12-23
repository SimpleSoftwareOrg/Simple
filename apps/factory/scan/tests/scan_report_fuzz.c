#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/factory/scan/scan_report.h"
#include "systems/factory_work/run/report/report.h"

enum { FUZZ_TEXT = 1024, FUZZ_ITEMS = 20, FUZZ_NIBBLE = 15 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char fuzz_key[] = "fake-model-key-0123456789/ABCDEF";
static const char fuzz_second[] = "fake-second-tok-9876543210/ZYXWV";
static const char fuzz_id_head[] = "eyJhbGciOiJub25lIn0";
static const char fuzz_id_tail[] = "fake-id-payload-0123456789.sig01";
static const char fuzz_renew_acc[] = "ya29.AbCdEfGhIjKlMnOp";
static const char fuzz_renew_ref[] = "1//0AbCdEfGhIjKlMnOpQrStUvWx";
static scan_key key;
static scan_tokens fuzz_tokens;
static scan_room room;
static scan_room again;
static char text[FUZZ_TEXT];

static void require(bool holds) {
    if (!holds) abort();
}

static size_t put(size_t used, const char *word) {
    size_t len = strlen(word);
    require(used + len < sizeof text);
    memcpy(text + used, word, len + 1u);
    return used + len;
}

static size_t put_letter(size_t used, char letter, uint8_t choice) {
    static const char digits[] = "0123456789abcdef";
    char escaped[] = "\\u0000";
    char bare[] = {letter, 0};
    if (choice % 3u == 1u && letter == '/') return put(used, "\\/");
    if (choice % 3u != 2u) return put(used, bare);
    escaped[4] = digits[(uint8_t)letter >> 4];
    escaped[5] = digits[(uint8_t)letter & FUZZ_NIBBLE];
    return put(used, escaped);
}

static void every_spelling_is_found(const uint8_t *data, size_t size) {
    size_t from = size > 0u ? data[0] % (key.len - SCAN_STRETCH + 1u) : 0u;
    size_t used = put(0, "{\"checks\":[{\"result\":\"passed\",\"command\":\"");
    for (size_t index = 0; index < SCAN_STRETCH; index++) {
        used = put_letter(used, fuzz_key[from + index], size > index + 1u ? data[index + 1u] : 0u);
        if (size > 17u && data[17] % SCAN_STRETCH == index) used = put(used, "\"},{\"command\":\"");
    }
    used = put(used, "\"}]}");
    require(scan_report(&key, &room, (const unsigned char *)text, used) == SCAN_FOUND);
}

static size_t same_command(const report_check *row, size_t used) {
    require(used + row->len <= room.used);
    for (size_t index = 0; index < row->len; index++) {
        require(row->command[index] == '?' || row->command[index] == room.text[used + index]);
    }
    return used + row->len;
}

static void the_shown_commands_start_the_scanned_ones(const uint8_t *data, size_t size) {
    static report_reader reader;
    static report got;
    size_t used = 0;
    if (!report_read(&reader, data, size, &got)) return;
    require(scan_report_shown(&room, data, size));
    for (uint32_t row = 0; row < got.checks && row < REPORT_CHECKS; row++) used = same_command(&got.rows[row], used);
    require(got.checks <= REPORT_CHECKS ? used == room.used : used <= room.used);
}

static void lists_hide_no_command(const uint8_t *data, size_t size) {
    static const char *const items[] = {"[]", "1", "\"x\"", "null", "{\"command\":\"one\"}", "{\"command\":[\"two\"]}",
                                        "[{\"command\":\"three\"}]", "{\"command\":\"four\",\"command\":\"five\"}"};
    size_t used = put(0, "{\"checks\":[null");
    for (size_t index = 0; index < size && index < FUZZ_ITEMS; index++) {
        used = put(put(used, ","), items[data[index] % (sizeof items / sizeof items[0])]);
    }
    used = put(used, "]}");
    the_shown_commands_start_the_scanned_ones((const uint8_t *)text, used);
    used = put(used - 2u, ",{\"command\":\"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxfake-model-k zz\"},{\"command\":\"ey-01234\"}]}");
    require(scan_report(&key, &room, (const unsigned char *)text, used) == SCAN_FOUND);
}

static void fuzz_load_tokens(void) {
    memset(&fuzz_tokens, 0, sizeof fuzz_tokens);
    fuzz_tokens.has_refresh = true;
    fuzz_tokens.count = 3u;
    memcpy(fuzz_tokens.items[0].bytes, fuzz_key, sizeof fuzz_key - 1u);
    fuzz_tokens.items[0].len = sizeof fuzz_key - 1u;
    memcpy(fuzz_tokens.items[1].bytes, fuzz_second, sizeof fuzz_second - 1u);
    fuzz_tokens.items[1].len = sizeof fuzz_second - 1u;
    memcpy(fuzz_tokens.items[2].bytes, fuzz_id_tail, sizeof fuzz_id_tail - 1u);
    fuzz_tokens.items[2].len = sizeof fuzz_id_tail - 1u;
}

static void fuzz_tokens_check(const uint8_t *data, size_t size) {
    uint8_t tok_said = scan_report_tokens(&fuzz_tokens, &room, data, size);
    size_t used;
    memset(&again, UINT8_MAX, sizeof again);
    require(tok_said <= SCAN_UNCHECKED && scan_report_tokens(&fuzz_tokens, &again, data, size) == tok_said);
    used = put(put(put(0, "{\"note\":\""), fuzz_id_head), "\"}");
    require(scan_report_tokens(&fuzz_tokens, &room, (const unsigned char *)text, used) == SCAN_CLEAN);
    used = put(put(put(0, "{\"a\":\""), fuzz_renew_acc), "\"}");
    require(scan_report_tokens(&fuzz_tokens, &room, (const unsigned char *)text, used) == SCAN_FOUND);
    used = put(put(put(0, "{\"a\":\""), fuzz_renew_ref), "\"}");
    require(scan_report_tokens(&fuzz_tokens, &room, (const unsigned char *)text, used) == SCAN_FOUND);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t said;
    require(scan_key_take((const unsigned char *)fuzz_key, sizeof fuzz_key - 1u, &key));
    fuzz_load_tokens();
    said = scan_report(&key, &room, data, size);
    memset(&again, UINT8_MAX, sizeof again);
    require(said <= SCAN_UNCHECKED && scan_report(&key, &again, data, size) == said);
    every_spelling_is_found(data, size);
    the_shown_commands_start_the_scanned_ones(data, size);
    lists_hide_no_command(data, size);
    fuzz_tokens_check(data, size);
    return 0;
}
