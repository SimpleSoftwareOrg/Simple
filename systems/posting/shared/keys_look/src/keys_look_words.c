#include "systems/posting/shared/keys_look/src/keys_look_words.h"

#include "lib/base/core/hex.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"

enum { KEYS_LOOK_MARK_SHOWN = 4, KEYS_LOOK_WORD_SEEN = 2 };

static const int64_t KEYS_LOOK_LAST_SECOND = 4294967294;

static const char KEYS_LOOK_SMALL[] = "abcdefghijklmnopqrstuvwxyz";

static const char *const KEYS_LOOK_MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                               "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

static void keys_look_start(keys_look_words *words) {
    CORE_BUF_START(&words->buf, words->bytes);
}

static core_str_t keys_look_done(const keys_look_words *words) {
    return (core_str_t){.ptr = words->bytes, .len = core_buf_len(&words->buf)};
}

static void keys_look_say(keys_look_words *words, const char *text) {
    core_buf_put_str(&words->buf, core_str_from_cstr(text));
}

static void keys_look_plain_byte(keys_look_words *words, const char *place) {
    unsigned char raw = (unsigned char)*place;
    core_buf_put(&words->buf, core_ascii_control(raw) ? "?" : place, 1u);
}

static void keys_look_plain(keys_look_words *words, core_str_t text) {
    size_t offset = 0;
    while (offset < text.len && !core_buf_overflow(&words->buf)) {
        size_t good = posting_utf8_prefix(text.ptr + offset, text.len - offset, text.len - offset);
        for (size_t index = 0; index < good; index++) {
            keys_look_plain_byte(words, text.ptr + offset + index);
        }
        offset += good;
        if (offset < text.len) {
            core_buf_put_char(&words->buf, '?');
            offset++;
        }
    }
}

core_str_t keys_look_clean(keys_look_words *words, core_str_t text) {
    keys_look_start(words);
    keys_look_plain(words, text);
    return keys_look_done(words);
}

static bool keys_look_within(uint32_t letter, uint32_t low, uint32_t high) {
    return letter >= low && letter <= high;
}

static bool keys_look_is_word(core_str_t title) {
    if (title.len < KEYS_LOOK_WORD_SEEN) return false;
    return keys_look_within((unsigned char)title.ptr[0], 'A', 'Z') && keys_look_within((unsigned char)title.ptr[1], 'a', 'z');
}

core_str_t keys_look_title(keys_look_words *words, const keys_look_key *key) {
    core_str_t title = key->title;
    keys_look_start(words);
    keys_look_plain(words, key->service);
    keys_look_say(words, " ");
    if (keys_look_is_word(title)) {
        uint32_t letter = (unsigned char)title.ptr[0];
        core_buf_put_char(&words->buf, KEYS_LOOK_SMALL[letter - 'A']);
        title = (core_str_t){.ptr = title.ptr + 1, .len = title.len - 1u};
    }
    keys_look_plain(words, title);
    if (key->account == KEYBOOK_ACCOUNT_TEST) keys_look_say(words, ", test");
    if (key->account == KEYBOOK_ACCOUNT_LIVE) keys_look_say(words, ", live");
    if (key->account == KEYBOOK_ACCOUNT_STAFF) keys_look_say(words, ", staff group only");
    return keys_look_done(words);
}

static void keys_look_two_digits(keys_look_words *words, uint32_t value) {
    if (value < CORE_DECIMAL_BASE) keys_look_say(words, "0");
    core_buf_put_u64(&words->buf, value);
}

static void keys_look_stamp(keys_look_words *words, const keys_look_ask *ask, uint64_t seconds) {
    posting_zone_setting zone = {0};
    post_local_date date;
    if (ask->has_zone) zone = ask->zone;
    if (seconds == 0u || seconds > (uint64_t)KEYS_LOOK_LAST_SECOND) return;
    if (!posting_zone_local_date(&zone, (int64_t)seconds, &date)) return;
    if (date.month < 1u || date.month > sizeof KEYS_LOOK_MONTHS / sizeof KEYS_LOOK_MONTHS[0]) return;
    keys_look_say(words, " on ");
    core_buf_put_u64(&words->buf, date.day);
    keys_look_say(words, " ");
    keys_look_say(words, KEYS_LOOK_MONTHS[date.month - 1u]);
    keys_look_say(words, ", ");
    keys_look_two_digits(words, date.hour);
    keys_look_say(words, ":");
    keys_look_two_digits(words, date.minute);
    if (!ask->has_zone) keys_look_say(words, " UTC");
}

static void keys_look_mark(keys_look_words *words, const keys_look_key *key) {
    char shown[CORE_HEX_SIGNS_OF_BYTE * KEYS_LOOK_MARK_SHOWN];
    keys_look_say(words, ". Check code ");
    core_hex_write(shown, key->fingerprint, KEYS_LOOK_MARK_SHOWN);
    core_buf_put(&words->buf, shown, sizeof shown);
    keys_look_say(words, " (not the key)");
}

core_str_t keys_look_when(keys_look_words *words, const keys_look_ask *ask, const keys_look_key *key) {
    keys_look_start(words);
    if (!key->set) {
        keys_look_plain(words, key->hint);
        return keys_look_done(words);
    }
    if (key->source == KEYBOOK_SOURCE_SERVER) {
        keys_look_say(words, "Set on the server");
    } else {
        keys_look_say(words, key->person == ask->person && ask->person != 0u ? "Set by you" : "Set by another owner");
        keys_look_stamp(words, ask, key->seconds);
    }
    keys_look_mark(words, key);
    return keys_look_done(words);
}

core_str_t keys_look_who(keys_look_words *words, core_str_t email) {
    keys_look_start(words);
    keys_look_say(words, "Signed in as ");
    keys_look_plain(words, email);
    keys_look_say(words, ". A saved key can never be read again.");
    return keys_look_done(words);
}

core_str_t keys_look_use(keys_look_words *words, core_str_t used_by) {
    keys_look_start(words);
    keys_look_say(words, "Used by: ");
    keys_look_plain(words, used_by);
    return keys_look_done(words);
}
