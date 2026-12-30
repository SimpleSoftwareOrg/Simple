#include "systems/posting/system/walks/tests/posting_advice_kit.h"

#include <string.h>

#include "systems/posting/editorial/schedule/schedule_choice.h"
#include "systems/posting/system/tests/posting_kit_checks.h"

enum {
    ADVICE_ROW_HEX = 32,
    ADVICE_ROW_BYTE_PAIRS = 16
};

static bool advice_row_is_hex_byte(unsigned char byte) {
    return (byte >= (unsigned char)'0' && byte <= (unsigned char)'9') ||
           (byte >= (unsigned char)'a' && byte <= (unsigned char)'f');
}

static bool advice_row_hex_at(const char *text) {
    for (size_t index = 0u; index < ADVICE_ROW_HEX; index++) {
        const unsigned char byte = (unsigned char)text[index];
        if (byte == '\0' || !advice_row_is_hex_byte(byte)) {
            return false;
        }
    }
    return true;
}

static const char *advice_row_find_label(const char *row, const char *label, size_t length) {
    const char *cursor = row;
    for (;;) {
        cursor = strstr(cursor, label);
        if (cursor == NULL) {
            break;
        }
        if ((cursor == row || cursor[-1] == ' ') && advice_row_hex_at(cursor + length)) {
            return cursor + length;
        }
        cursor += length;
    }
    return NULL;
}

static const char *advice_row_direct_post(const char *row) {
    const char *found;
    if (strncmp(row, "post ", 5u) == 0 && advice_row_hex_at(row + 5u)) {
        return row + 5u;
    }
    found = advice_row_find_label(row, "post_id=", 8u);
    if (found != NULL) {
        return found;
    }
    return advice_row_find_label(row, "post=", 5u);
}

static uint8_t advice_row_hex_digit(unsigned char byte) {
    if (byte >= (unsigned char)'0' && byte <= (unsigned char)'9') {
        return posting_kit_u8((uint64_t)(byte - (unsigned char)'0'));
    }
    if (byte >= (unsigned char)'a' && byte <= (unsigned char)'f') {
        return posting_kit_u8((uint64_t)(byte - (unsigned char)'a') + 10u);
    }
    return 0u;
}

static void advice_row_parse_pub(const char *text, uint8_t out_bytes[EDITORIAL_ID_BYTES]) {
    for (size_t index = 0u; index < ADVICE_ROW_BYTE_PAIRS; index++) {
        const uint8_t first = advice_row_hex_digit((unsigned char)text[index * 2u]);
        const uint8_t second = advice_row_hex_digit((unsigned char)text[index * 2u + 1u]);
        out_bytes[index] = posting_kit_u8((uint64_t)first * 16u + (uint64_t)second);
    }
}

static bool advice_row_pub_is_own(const char *pub_hex) {
    uint8_t pub_bytes[EDITORIAL_ID_BYTES];
    char own_hex[WALK_HEX];
    char post_hex[WALK_HEX];
    const publications_book *book = posting_bench_pubs(approval_kit_bench());
    advice_row_parse_pub(pub_hex, pub_bytes);
    walk_name_post(own_hex);
    if (book != NULL) {
        const publications_record *record = publications_by_id(book, pub_bytes);
        if (record != NULL) {
            walk_hex(record->post_id, post_hex);
            return strcmp(post_hex, own_hex) == 0;
        }
    }
    return strncmp(pub_hex, walk_now()->started, ADVICE_ROW_HEX) == 0 ||
           strncmp(pub_hex, walk_now()->pack, ADVICE_ROW_HEX) == 0;
}

bool advice_line_should_skip(const char *line) {
    if (!advice_needs_lead_check(line)) {
        return true;
    }
    if (advice_row_is_other_post(line)) {
        advice_bump_other_post();
        return true;
    }
    return false;
}

bool advice_row_is_other_post(const char *row) {
    char own_hex[WALK_HEX];
    const char *direct = advice_row_direct_post(row);
    const char *pub;
    walk_name_post(own_hex);
    if (direct != NULL) {
        return strncmp(direct, own_hex, ADVICE_ROW_HEX) != 0;
    }
    pub = advice_row_find_label(row, "pub_id=", 7u);
    if (pub == NULL) {
        return false;
    }
    return !advice_row_pub_is_own(pub);
}

static bool advice_quiet_pub_id(const char *pub, uint8_t out[EDITORIAL_ID_BYTES]) {
    uint8_t pub_bytes[EDITORIAL_ID_BYTES];
    const publications_book *book;
    const publications_record *record;
    if (!advice_row_hex_at(pub)) return false;
    book = posting_bench_pubs(approval_kit_bench());
    advice_row_parse_pub(pub, pub_bytes);
    if (book == NULL) return false;
    record = publications_by_id(book, pub_bytes);
    if (record == NULL) return false;
    memcpy(out, record->post_id, EDITORIAL_ID_BYTES);
    return true;
}

static bool advice_quiet_row_id(const char *row, uint8_t out[EDITORIAL_ID_BYTES]) {
    const char *direct = advice_row_direct_post(row);
    const char *pub = advice_row_find_label(row, "pub_id=", 7u);
    char own_hex[WALK_HEX];
    if (direct != NULL) {
        advice_row_parse_pub(direct, out);
        return true;
    }
    if (pub != NULL && advice_quiet_pub_id(pub, out)) return true;
    walk_name_post(own_hex);
    advice_row_parse_pub(own_hex, out);
    return false;
}

static const posts_entry *advice_quiet_post_entry(const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_state *posts = posting_bench_posts(approval_kit_bench());
    if (posts == NULL) {
        return NULL;
    }
    for (uint32_t index = 0u; index < posts->count && index < POSTS_CAP; index++) {
        if (memcmp(posts->entries[index].post_id, post_id, EDITORIAL_ID_BYTES) == 0) {
            return &posts->entries[index];
        }
    }
    return NULL;
}

bool advice_quiet_claim_right(const char *row) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posts_entry *entry;
    const rules_state *rules = posting_bench_rules(approval_kit_bench());
    const posting_content_state *content = posting_bench_content(approval_kit_bench());
    (void)advice_quiet_row_id(row, post_id);
    entry = advice_quiet_post_entry(post_id);
    if (entry == NULL || rules == NULL || content == NULL) {
        return false;
    }
    return schedule_choice_all_days_quiet(rules, content, entry, walk_clock());
}
