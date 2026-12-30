#include <stdbool.h>
#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/access/work/access_view/src/access_view_glue.h"

static bool access_view_passkey_visible(const access_view_subject *subject, const passkeys_key *row) {
    return row->person == subject->asker.person && access_view_sees(&subject->asker, SIGHT_PERSON, row->person);
}

static uint32_t access_view_passkeys_count(const access_view_subject *subject) {
    uint32_t count = access_view_cut(subject->world.keys->count, PASSKEYS_KEYS_MOST);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (access_view_passkey_visible(subject, &subject->world.keys->rows[index])) found++;
    }
    return found;
}

static void access_view_put_passkey(rows *builder, const passkeys_key *row) {
    rows_begin(builder, ACCESS_VIEW_SHAPE_PASSKEY);
    rows_literal(builder, "Passkey ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_ID, row->key);
    if (row->used_us <= 0) {
        rows_literal(builder, ": not used yet.\n");
        return;
    }
    rows_literal(builder, ": last used ");
    access_view_put_moment(builder, ACCESS_VIEW_KEY_USED, row->used_us);
    rows_literal(builder, ".\n");
}

static uint32_t access_view_fill_passkeys_rows(rows *builder, const access_view_subject *subject, uint32_t count) {
    uint32_t shown = 0;
    for (uint32_t index = 0; index < count; index++) {
        const passkeys_key *row = &subject->world.keys->rows[index];
        rows mark = *builder;
        if (!access_view_passkey_visible(subject, row)) continue;
        access_view_put_passkey(builder, row);
        if (!access_view_budget_ok(builder)) {
            rows_restore(builder, &mark);
            break;
        }
        shown++;
    }
    return shown;
}

void access_view_fill_passkeys(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t count = access_view_cut(view_subject->world.keys->count, PASSKEYS_KEYS_MOST);
    uint32_t total = access_view_passkeys_count(view_subject);
    uint32_t shown;
    rows_begin(builder, ACCESS_VIEW_SHAPE_HEAD);
    words_put_count(builder, ACCESS_VIEW_KEY_COUNT, total, &(words_noun){"passkey of yours", "passkeys of yours"});
    rows_literal(builder, ".\n");
    shown = access_view_fill_passkeys_rows(builder, view_subject, count);
    if (shown < total) access_view_put_more_plain(builder, total - shown);
}

const char *access_view_session_where(uint8_t kind) {
    if (kind == PASSKEYS_BROWSER) return "browser";
    return kind == PASSKEYS_WINDOW ? "window" : "program";
}

static bool access_view_session_visible(const access_view_subject *subject, const passkeys_session *row) {
    if (row->person != subject->asker.person) return false;
    return access_view_sees(&subject->asker, SIGHT_PERSON, row->person) && passkeys_session_good(row, subject->now_us);
}

static uint32_t access_view_sessions_count(const access_view_subject *subject) {
    uint32_t count = access_view_cut(subject->world.sessions->count, PASSKEYS_SESSIONS_MOST);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (access_view_session_visible(subject, &subject->world.sessions->rows[index])) found++;
    }
    return found;
}

static void access_view_put_session(rows *builder, const passkeys_session *row) {
    rows_begin(builder, ACCESS_VIEW_SHAPE_SESSION);
    rows_literal(builder, "Session ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_ID, row->session);
    rows_literal(builder, ": ");
    rows_literal(builder, access_view_session_where(row->kind));
    rows_literal(builder, ", passkey ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_NUMBER, row->key);
    rows_literal(builder, ", until ");
    access_view_put_moment(builder, ACCESS_VIEW_KEY_UNTIL, row->until_us);
    rows_literal(builder, ".\n");
}

static uint32_t access_view_fill_sessions_rows(rows *builder, const access_view_subject *subject, uint32_t count) {
    uint32_t shown = 0;
    for (uint32_t index = 0; index < count; index++) {
        const passkeys_session *row = &subject->world.sessions->rows[index];
        rows mark = *builder;
        if (!access_view_session_visible(subject, row)) continue;
        access_view_put_session(builder, row);
        if (!access_view_budget_ok(builder)) {
            rows_restore(builder, &mark);
            break;
        }
        shown++;
    }
    return shown;
}

void access_view_fill_sessions(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t count = access_view_cut(view_subject->world.sessions->count, PASSKEYS_SESSIONS_MOST);
    uint32_t total = access_view_sessions_count(view_subject);
    uint32_t shown;
    rows_begin(builder, ACCESS_VIEW_SHAPE_HEAD);
    words_put_count(builder, ACCESS_VIEW_KEY_COUNT, total, &(words_noun){"session of yours", "sessions of yours"});
    rows_literal(builder, ".\n");
    shown = access_view_fill_sessions_rows(builder, view_subject, count);
    if (shown < total) access_view_put_more_plain(builder, total - shown);
}
