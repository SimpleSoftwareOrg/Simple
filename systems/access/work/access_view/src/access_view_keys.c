#include <stdbool.h>
#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/access/work/access_view/src/access_view_glue.h"

static const char access_view_hex[] = "0123456789abcdef";

static const char *const access_view_key_actions[] = {
    [KEYRING_SET] = "set",
    [KEYRING_BACK] = "brought back",
    [KEYRING_REMOVED] = "removed",
    [KEYRING_RENEWED] = "renewed",
    [KEYRING_FOUND_AT_START] = "found at the start",
    [KEYRING_MISSING_AT_START] = "missing at the start",
};

static bool access_view_key_empty(const keyring_key *key) {
    for (uint32_t index = 0; index < KEYRING_FINGERPRINT_BYTES; index++) {
        if (key->fingerprint[index] != 0u) return false;
    }
    return true;
}

const char *access_view_key_state(const keyring_key *key) {
    if (key->stale != 0u) return "replace it at its source";
    return key->copies == 0u && key->version != 0u ? "only on one machine yet" : NULL;
}

void access_view_put_key_name(rows *builder, const keyring_key *key, bool data) {
    core_str_t sealed = core_str_from_cstr("name sealed");
    core_str_t text = sealed;
    if (key->name_held != KEYRING_SEALED) {
        uint32_t length = access_view_cut(key->name_bytes, KEYRING_NAME_MOST);
        text = (core_str_t){key->name, length};
    }
    if (data) rows_text_data(builder, ACCESS_VIEW_KEY_NAME, text);
    else rows_text(builder, ACCESS_VIEW_KEY_NAME, text);
}

void access_view_put_key_mark(rows *builder, const keyring_key *key, bool data) {
    char text[20] = "fingerprint ";
    core_str_t shown = core_str_from_cstr("no value");
    if (!access_view_key_empty(key)) {
        for (uint32_t index = 0; index < 4u; index++) {
            uint8_t byte = key->fingerprint[index];
            text[12u + index * 2u] = access_view_hex[byte >> 4u];
            text[13u + index * 2u] = access_view_hex[byte & 15u];
        }
        shown = (core_str_t){text, 20u};
    }
    if (data) rows_text_data(builder, ACCESS_VIEW_KEY_MARK, shown);
    else rows_text(builder, ACCESS_VIEW_KEY_MARK, shown);
}

static uint32_t access_view_keys_count(const access_view_subject *subject, uint64_t after, bool all) {
    uint32_t count = access_view_cut(subject->world.book->count, KEYRING_KEYS_MOST);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        const keyring_key *row = &subject->world.book->rows[index];
        if (!all && row->key <= after) continue;
        if (access_view_sees(&subject->asker, SIGHT_KEY_NAME, row->whose)) found++;
    }
    return found;
}

static access_view_pick access_view_next_key(const access_view_subject *subject, uint64_t after) {
    uint32_t count = access_view_cut(subject->world.book->count, KEYRING_KEYS_MOST);
    access_view_pick best = {0};
    for (uint32_t index = 0; index < count; index++) {
        const keyring_key *row = &subject->world.book->rows[index];
        if (access_view_sees(&subject->asker, SIGHT_KEY_NAME, row->whose)) access_view_pick_step(&best, after, row->key, index);
    }
    return best;
}

static void access_view_put_key_action(rows *builder, const keyring_key *key) {
    const char *action = key->action >= KEYRING_SET && key->action <= KEYRING_MISSING_AT_START ? access_view_key_actions[key->action] : "changed";
    rows_literal(builder, action);
    if (key->person != 0u) {
        rows_literal(builder, " by person ");
        rows_unsigned(builder, ACCESS_VIEW_KEY_BY, key->person);
    }
    rows_literal(builder, " on ");
    access_view_put_moment(builder, ACCESS_VIEW_KEY_SINCE, key->changed_us);
    rows_literal(builder, ".\n");
}

static void access_view_put_key_head(rows *builder, const keyring_key *key) {
    rows_literal(builder, key->form == KEYRING_LOGIN ? "Login " : "Key ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_ID, key->key);
    rows_literal(builder, ", ");
    access_view_put_key_name(builder, key, false);
    rows_literal(builder, ", version ");
    if (key->version == 0u) rows_literal(builder, "not known");
    else rows_unsigned(builder, ACCESS_VIEW_KEY_VERSION, key->version);
    rows_literal(builder, ", ");
    access_view_put_key_mark(builder, key, false);
    rows_literal(builder, ", ");
    access_view_put_key_action(builder, key);
}

static void access_view_put_key_uses(rows *builder, const keyring_key *key) {
    bool any = false;
    for (uint32_t place = 0; place < KEYRING_PLACES_MOST; place++) {
        if (key->uses[place].times == 0u) continue;
        any = true;
        rows_begin(builder, ACCESS_VIEW_SHAPE_KEY_PLACE);
        rows_literal(builder, "  used at place ");
        rows_unsigned(builder, ACCESS_VIEW_KEY_PLACE, place);
        rows_literal(builder, ", last on ");
        access_view_put_moment(builder, ACCESS_VIEW_KEY_USED, key->uses[place].last_us);
        rows_literal(builder, "\n");
    }
    if (!any) rows_literal(builder, "  not used yet\n");
}

static void access_view_put_key(rows *builder, const keyring_key *key) {
    rows_begin(builder, ACCESS_VIEW_SHAPE_KEY);
    access_view_put_key_head(builder, key);
    access_view_put_key_uses(builder, key);
    if (key->copies == 0u && key->version != 0u) rows_literal(builder, "  only on one machine yet\n");
    if (key->stale != 0u) rows_literal(builder, "  replace it at its source\n");
}

static uint32_t access_view_fill_keys_rows(rows *builder, const access_view_subject *subject, uint64_t *last) {
    uint32_t shown = 0;
    for (;;) {
        access_view_pick next = access_view_next_key(subject, *last);
        rows mark = *builder;
        if (!next.found) break;
        access_view_put_key(builder, &subject->world.book->rows[next.index]);
        if (!access_view_budget_ok(builder)) {
            rows_restore(builder, &mark);
            break;
        }
        *last = next.key;
        shown++;
    }
    return shown;
}

void access_view_fill_keys(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t total = access_view_keys_count(view_subject, 0, true);
    uint64_t last = view_subject->number;
    uint32_t after_total = access_view_keys_count(view_subject, last, false);
    uint32_t shown;
    rows_begin(builder, ACCESS_VIEW_SHAPE_HEAD);
    words_put_count(builder, ACCESS_VIEW_KEY_COUNT, total, &(words_noun){"key", "keys"});
    rows_literal(builder, ".\n");
    shown = access_view_fill_keys_rows(builder, view_subject, &last);
    if (shown < after_total) access_view_put_more(builder, after_total - shown, last);
}

static uint32_t access_view_openers_count(const access_view_subject *subject) {
    if (!access_view_sees(&subject->asker, SIGHT_MACHINE, 0u)) return 0u;
    return access_view_cut(subject->world.openers->count, KEYRING_OPENERS_MOST);
}

static void access_view_put_opener(rows *builder, const keyring_opener *row) {
    rows_begin(builder, ACCESS_VIEW_SHAPE_OPENER);
    rows_literal(builder, "Opener ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_ID, row->opener);
    if (row->kind == KEYRING_PAPER) {
        rows_literal(builder, ": paper, added by person ");
    } else {
        rows_literal(builder, ": machine ");
        rows_unsigned(builder, ACCESS_VIEW_KEY_MACHINE, row->machine);
        rows_literal(builder, ", added by person ");
    }
    rows_unsigned(builder, ACCESS_VIEW_KEY_BY, row->person);
    rows_literal(builder, " on ");
    access_view_put_moment(builder, ACCESS_VIEW_KEY_SINCE, row->added_us);
    rows_literal(builder, ".\n");
}

void access_view_fill_openers(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t total = access_view_openers_count(view_subject);
    uint32_t shown = 0;
    rows_begin(builder, ACCESS_VIEW_SHAPE_HEAD);
    words_put_count(builder, ACCESS_VIEW_KEY_COUNT, total, &(words_noun){"opener", "openers"});
    rows_literal(builder, ".\n");
    for (uint32_t index = 0; index < total; index++) {
        rows mark = *builder;
        access_view_put_opener(builder, &view_subject->world.openers->rows[index]);
        if (!access_view_budget_ok(builder)) {
            rows_restore(builder, &mark);
            break;
        }
        shown++;
    }
    if (shown < total) access_view_put_more_plain(builder, total - shown);
}
