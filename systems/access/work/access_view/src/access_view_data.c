#include <stdbool.h>
#include <stdint.h>

#include "systems/access/work/access_view/src/access_view_glue.h"

enum { ACCESS_VIEW_DATA_US_PER_S = 1000000 };

static void access_view_data_moment(rows *builder, uint8_t key, int64_t time_us) {
    if (access_view_moment_known(time_us)) rows_signed_data(builder, key, time_us / ACCESS_VIEW_DATA_US_PER_S);
}

static void access_view_data_by(rows *builder, const access_view_taken *taken, const people_team_row *row) {
    const access_view_took *took = access_view_took_of(taken, row->act, access_view_team_ref(row->person, row->project));
    if (took != NULL) rows_unsigned_data(builder, ACCESS_VIEW_KEY_BY, took->by_person);
}

static access_view_pick access_view_data_next_person(const access_view_subject *subject, uint64_t after) {
    uint32_t count = access_view_cut(subject->world.members->count, PEOPLE_MOST);
    access_view_pick best = {0};
    for (uint32_t index = 0; index < count; index++) {
        const people_person *row = &subject->world.members->rows[index];
        if (access_view_sees(&subject->asker, SIGHT_PERSON, row->person)) access_view_pick_step(&best, after, row->person, index);
    }
    return best;
}

static void access_view_data_person_teams(rows *builder, const access_view_subject *subject, uint32_t person) {
    uint32_t teams_count = access_view_cut(subject->world.teams->count, PEOPLE_TEAM_ROWS_MOST);
    for (uint32_t index = 0; index < teams_count; index++) {
        const people_team_row *team = &subject->world.teams->rows[index];
        if (team->person != person) continue;
        rows_begin(builder, ACCESS_VIEW_SHAPE_PERSON_TEAM);
        rows_unsigned_data(builder, ACCESS_VIEW_KEY_PROJECT, team->project);
        access_view_data_moment(builder, ACCESS_VIEW_KEY_SINCE, team->since_us);
        access_view_data_by(builder, subject->world.taken, team);
    }
}

void access_view_data_people(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint64_t last = view_subject->number;
    for (;;) {
        access_view_pick next = access_view_data_next_person(view_subject, last);
        if (!next.found) break;
        const people_person *person = &view_subject->world.members->rows[next.index];
        rows_begin(builder, ACCESS_VIEW_SHAPE_PERSON);
        rows_unsigned_data(builder, ACCESS_VIEW_KEY_ID, person->person);
        rows_text_data(builder, ACCESS_VIEW_KEY_ROLE, core_str_from_cstr(person->owner != 0u ? "owner" : "member"));
        access_view_data_person_teams(builder, view_subject, person->person);
        last = next.key;
    }
}

static access_view_pick access_view_data_next_project(const access_view_subject *subject, uint64_t after) {
    uint32_t count = access_view_cut(subject->world.teams->count, PEOPLE_TEAM_ROWS_MOST);
    access_view_pick best = {0};
    for (uint32_t index = 0; index < count; index++) {
        const people_team_row *row = &subject->world.teams->rows[index];
        if (access_view_sees(&subject->asker, SIGHT_PERSON, row->person)) access_view_pick_step(&best, after, row->project, index);
    }
    return best;
}

void access_view_data_teams(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t count = access_view_cut(view_subject->world.teams->count, PEOPLE_TEAM_ROWS_MOST);
    uint64_t last = view_subject->number;
    for (;;) {
        access_view_pick next = access_view_data_next_project(view_subject, last);
        if (!next.found) break;
        rows_begin(builder, ACCESS_VIEW_SHAPE_PROJECT);
        rows_unsigned_data(builder, ACCESS_VIEW_KEY_ID, next.key);
        for (uint32_t index = 0; index < count; index++) {
            const people_team_row *row = &view_subject->world.teams->rows[index];
            if (row->project != next.key || !access_view_sees(&view_subject->asker, SIGHT_PERSON, row->person)) continue;
            rows_begin(builder, ACCESS_VIEW_SHAPE_PROJECT_PERSON);
            rows_unsigned_data(builder, ACCESS_VIEW_KEY_PERSON, row->person);
            access_view_data_moment(builder, ACCESS_VIEW_KEY_SINCE, row->since_us);
            access_view_data_by(builder, view_subject->world.taken, row);
        }
        last = next.key;
    }
}

void access_view_data_invitations(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t count = access_view_cut(view_subject->world.invites->count, PEOPLE_INVITES_MOST);
    if (!access_view_sees(&view_subject->asker, SIGHT_PERSON, 0u)) return;
    for (uint32_t index = 0; index < count; index++) {
        const people_invite *row = &view_subject->world.invites->rows[index];
        if (view_subject->now_us != INT64_MIN && view_subject->now_us >= row->until_us) continue;
        rows_begin(builder, ACCESS_VIEW_SHAPE_INVITATION);
        rows_unsigned_data(builder, ACCESS_VIEW_KEY_ID, row->invite);
        rows_unsigned_data(builder, ACCESS_VIEW_KEY_BY, row->by_person);
        access_view_data_moment(builder, ACCESS_VIEW_KEY_UNTIL, row->until_us);
    }
}

void access_view_data_passkeys(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t count = access_view_cut(view_subject->world.keys->count, PASSKEYS_KEYS_MOST);
    for (uint32_t index = 0; index < count; index++) {
        const passkeys_key *row = &view_subject->world.keys->rows[index];
        if (row->person != view_subject->asker.person || !access_view_sees(&view_subject->asker, SIGHT_PERSON, row->person)) continue;
        rows_begin(builder, ACCESS_VIEW_SHAPE_PASSKEY);
        rows_unsigned_data(builder, ACCESS_VIEW_KEY_ID, row->key);
        if (row->used_us > 0) access_view_data_moment(builder, ACCESS_VIEW_KEY_USED, row->used_us);
    }
}

void access_view_data_sessions(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t count = access_view_cut(view_subject->world.sessions->count, PASSKEYS_SESSIONS_MOST);
    for (uint32_t index = 0; index < count; index++) {
        const passkeys_session *row = &view_subject->world.sessions->rows[index];
        if (row->person != view_subject->asker.person || !access_view_sees(&view_subject->asker, SIGHT_PERSON, row->person)) continue;
        if (!passkeys_session_good(row, view_subject->now_us)) continue;
        rows_begin(builder, ACCESS_VIEW_SHAPE_SESSION);
        rows_unsigned_data(builder, ACCESS_VIEW_KEY_ID, row->session);
        rows_text_data(builder, ACCESS_VIEW_KEY_KIND, core_str_from_cstr(access_view_session_where(row->kind)));
        rows_unsigned_data(builder, ACCESS_VIEW_KEY_NUMBER, row->key);
        access_view_data_moment(builder, ACCESS_VIEW_KEY_UNTIL, row->until_us);
    }
}

static uint32_t access_view_data_acts_left(const access_view_subject *subject, uint64_t after) {
    uint32_t found = 0;
    for (uint32_t index = 0;; index++) {
        const acts_open *act = acts_listed(subject->world.waiting, index);
        if (act == NULL) break;
        if (act->act > after && access_view_sees_act(subject, act)) found++;
    }
    return found;
}

static const acts_open *access_view_data_next_act(const access_view_subject *subject, uint64_t after) {
    const acts_open *best = NULL;
    for (uint32_t index = 0;; index++) {
        const acts_open *act = acts_listed(subject->world.waiting, index);
        if (act == NULL) break;
        if (act->act <= after || !access_view_sees_act(subject, act)) continue;
        if (best == NULL || act->act < best->act) best = act;
    }
    return best;
}

static size_t access_view_data_digits(uint32_t value, char digits[10]) {
    static const char table[] = "0123456789";
    size_t count = 0;
    do {
        digits[count] = table[value % 10u];
        count++;
        value /= 10u;
    } while (value != 0u);
    return count;
}

static void access_view_put_data_act_kind(rows *builder, uint16_t kind) {
    const char *name = access_view_act_kind_name(kind);
    char text[28] = "kind ";
    char digits[10];
    size_t count;
    size_t length = 5;
    if (name != NULL) {
        rows_text_data(builder, ACCESS_VIEW_KEY_KIND, core_str_from_cstr(name));
        return;
    }
    count = access_view_data_digits(kind, digits);
    while (count > 0u) {
        count--;
        text[length] = digits[count];
        length++;
    }
    rows_text_data(builder, ACCESS_VIEW_KEY_KIND, (core_str_t){text, length});
}

static void access_view_put_data_act(rows *builder, const acts_open *act) {
    uint32_t text_len = access_view_cut(act->text_bytes, ACTS_TEXT_MOST);
    rows_begin(builder, ACCESS_VIEW_SHAPE_ACT);
    rows_unsigned_data(builder, ACCESS_VIEW_KEY_ID, act->act);
    access_view_put_data_act_kind(builder, act->kind);
    rows_text_data(builder, ACCESS_VIEW_KEY_CLASS, core_str_from_cstr(access_view_act_class_name(act->asker_class)));
    rows_unsigned_data(builder, ACCESS_VIEW_KEY_BY, act->asker);
    access_view_data_moment(builder, ACCESS_VIEW_KEY_UNTIL, act->until_us);
    rows_text_data(builder, ACCESS_VIEW_KEY_TEXT, (core_str_t){act->text, text_len});
    access_view_put_page(builder, ACCESS_VIEW_KEY_DO, act->act, true);
    if (act->person != 0u) rows_unsigned_data(builder, ACCESS_VIEW_KEY_PERSON, act->person);
}

void access_view_data_acts(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint64_t last = view_subject->number;
    uint32_t left = access_view_data_acts_left(view_subject, last);
    for (;;) {
        const acts_open *act = access_view_data_next_act(view_subject, last);
        if (act == NULL) break;
        if (builder->used > ACCESS_VIEW_DATA_MOST) {
            rows_rest(builder, ACCESS_VIEW_SHAPE_ACT, left);
            return;
        }
        access_view_put_data_act(builder, act);
        last = act->act;
        if (left > 0u) left--;
    }
}

static access_view_pick access_view_data_next_key(const access_view_subject *subject, uint64_t after) {
    uint32_t count = access_view_cut(subject->world.book->count, KEYRING_KEYS_MOST);
    access_view_pick best = {0};
    for (uint32_t index = 0; index < count; index++) {
        const keyring_key *row = &subject->world.book->rows[index];
        if (access_view_sees(&subject->asker, SIGHT_KEY_NAME, row->whose)) access_view_pick_step(&best, after, row->key, index);
    }
    return best;
}

static void access_view_put_data_key(rows *builder, const keyring_key *key) {
    const char *state = access_view_key_state(key);
    rows_begin(builder, ACCESS_VIEW_SHAPE_KEY);
    rows_unsigned_data(builder, ACCESS_VIEW_KEY_ID, key->key);
    access_view_put_key_name(builder, key, true);
    rows_unsigned_data(builder, ACCESS_VIEW_KEY_VERSION, key->version);
    access_view_put_key_mark(builder, key, true);
    if (state != NULL) rows_text_data(builder, ACCESS_VIEW_KEY_STATE, core_str_from_cstr(state));
    access_view_data_moment(builder, ACCESS_VIEW_KEY_SINCE, key->changed_us);
    rows_unsigned_data(builder, ACCESS_VIEW_KEY_BY, key->person);
    for (uint32_t place = 0; place < KEYRING_PLACES_MOST; place++) {
        if (key->uses[place].times == 0u) continue;
        rows_begin(builder, ACCESS_VIEW_SHAPE_KEY_PLACE);
        rows_unsigned_data(builder, ACCESS_VIEW_KEY_PLACE, place);
        access_view_data_moment(builder, ACCESS_VIEW_KEY_USED, key->uses[place].last_us);
    }
}

void access_view_data_keys(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint64_t last = view_subject->number;
    for (;;) {
        access_view_pick next = access_view_data_next_key(view_subject, last);
        if (!next.found) break;
        access_view_put_data_key(builder, &view_subject->world.book->rows[next.index]);
        last = next.key;
    }
}

void access_view_data_openers(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t count = access_view_cut(view_subject->world.openers->count, KEYRING_OPENERS_MOST);
    if (!access_view_sees(&view_subject->asker, SIGHT_MACHINE, 0u)) return;
    for (uint32_t index = 0; index < count; index++) {
        const keyring_opener *row = &view_subject->world.openers->rows[index];
        bool paper = row->kind == KEYRING_PAPER;
        rows_begin(builder, ACCESS_VIEW_SHAPE_OPENER);
        rows_unsigned_data(builder, ACCESS_VIEW_KEY_ID, row->opener);
        rows_text_data(builder, ACCESS_VIEW_KEY_KIND, core_str_from_cstr(paper ? "paper" : "machine"));
        if (!paper) rows_unsigned_data(builder, ACCESS_VIEW_KEY_MACHINE, row->machine);
        access_view_data_moment(builder, ACCESS_VIEW_KEY_SINCE, row->added_us);
        rows_unsigned_data(builder, ACCESS_VIEW_KEY_BY, row->person);
    }
}
