#include "systems/access/work/access_view/tests/access_view_fuzz_model.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char g_model_text[ROWS_TEXT_MAX];
static size_t g_model_len;
static char g_part[256];
static const access_view_fuzz_taken *g_taken;

static void model_put(const char *ptr, size_t len) {
    if (g_model_len + len > sizeof g_model_text) abort();
    memcpy(g_model_text + g_model_len, ptr, len);
    g_model_len += len;
}

static void model_str(const char *text) {
    model_put(text, strlen(text));
}

static const char *model_moment_str(int64_t time_us, char out[32]) {
    if (time_us < 0 || time_us / 1000000 / 86400 > 84005) return "an unknown time";
    int64_t seconds = time_us / 1000000;
    int64_t shifted = seconds / 86400 + 719468;
    int64_t era = (shifted >= 0 ? shifted : shifted - 146096) / 146097;
    int64_t day_of_era = shifted - era * 146097;
    int64_t year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    int64_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    int64_t month_part = (5 * day_of_year + 2) / 153;
    int64_t month = month_part + (month_part < 10 ? 3 : -9);
    int64_t year = year_of_era + era * 400 + (month <= 2 ? 1 : 0);
    int64_t remain = seconds % 86400;
    snprintf(out, 32, "%04lld-%02lld-%02lld %02lld:%02lld UTC", (long long)year, (long long)month,
             (long long)(day_of_year - (153 * month_part + 2) / 5 + 1), (long long)(remain / 3600), (long long)((remain % 3600) / 60));
    return out;
}

static void model_head(uint32_t value, const char *one, const char *many) {
    snprintf(g_part, sizeof g_part, "%" PRIu32 " %s.\n", value, value == 1u ? one : many);
    model_str(g_part);
}

static void model_more(uint32_t hidden, uint64_t last) {
    snprintf(g_part, sizeof g_part, "%" PRIu32 " more; ask again with after %" PRIu64 ".\n", hidden, last);
    model_str(g_part);
}

static uint32_t model_who(uint32_t person, uint8_t caller) {
    const people_members *members = &access_view_bench_get_world()->members;
    if (caller != CALL_CALLER_PERSON) return 0u;
    for (uint32_t idx = 0; idx < members->count; idx++) {
        if (members->rows[idx].person == person && members->rows[idx].owner != 0u) return 2u;
    }
    return 1u;
}

static bool model_sees_person(uint32_t who, uint32_t asker, uint32_t target) {
    if (who == 0u || asker == 0u) return false;
    return who == 2u || asker == target;
}

static bool model_in_team(uint32_t person, uint32_t project) {
    const people_teams *teams = &access_view_bench_get_world()->teams;
    for (uint32_t idx = 0; person != 0u && idx < teams->count; idx++) {
        if (teams->rows[idx].person == person && teams->rows[idx].project == project) return true;
    }
    return false;
}

static bool model_sees_act(uint32_t who, uint32_t asker, const acts_open *act) {
    int64_t now_us = access_view_bench_get_world()->now_us;
    if (who == 0u || asker == 0u || act->asking_part == ACTS_PART_QUESTIONS) return false;
    if (now_us != INT64_MIN && now_us >= act->until_us) return false;
    if (who == 2u || (act->asker_class == ACTS_ASKER_PERSON && act->asker == asker)) return true;
    return act->kind != ACTS_NEW_VERSION ? act->whose == asker : model_in_team(asker, act->whose);
}

static bool model_session_good(uint32_t who, uint32_t asker, const passkeys_session *row) {
    int64_t now_us = access_view_bench_get_world()->now_us;
    return who != 0u && asker != 0u && row->person == asker && now_us != INT64_MIN && now_us < row->until_us;
}

static void model_put_source(const people_team_row *row) {
    uint64_t ref = (uint64_t)row->person + ((uint64_t)row->project << 32u);
    for (uint32_t idx = 0; idx < g_taken->count; idx++) {
        if (g_taken->act[idx] == row->act && g_taken->ref[idx] == ref) {
            snprintf(g_part, sizeof g_part, ", taken in by person %" PRIu32 "\n", g_taken->by_person[idx]);
            model_str(g_part);
            return;
        }
    }
    snprintf(g_part, sizeof g_part, ", by act %" PRIu64 "\n", row->act);
    model_str(g_part);
}

static void model_put_person_teams(uint32_t person) {
    const people_teams *teams = &access_view_bench_get_world()->teams;
    char stamp[32];
    for (uint32_t idx = 0; idx < teams->count; idx++) {
        if (teams->rows[idx].person != person) continue;
        snprintf(g_part, sizeof g_part, "  project %" PRIu32 " since %s", teams->rows[idx].project, model_moment_str(teams->rows[idx].since_us, stamp));
        model_str(g_part);
        model_put_source(&teams->rows[idx]);
    }
}

static void model_put_person(const people_person *person) {
    const people_teams *teams = &access_view_bench_get_world()->teams;
    uint32_t count = 0;
    if (person->owner != 0u) {
        snprintf(g_part, sizeof g_part, "Person %" PRIu32 ": owner, in every team.\n", person->person);
        model_str(g_part);
        return;
    }
    for (uint32_t idx = 0; idx < teams->count; idx++) {
        if (teams->rows[idx].person == person->person) count++;
    }
    if (count == 0u) snprintf(g_part, sizeof g_part, "Person %" PRIu32 ": member, in no team.\n", person->person);
    else snprintf(g_part, sizeof g_part, "Person %" PRIu32 ": member, in %" PRIu32 " %s.\n", person->person, count, count == 1u ? "team" : "teams");
    model_str(g_part);
    model_put_person_teams(person->person);
}

static bool model_next_person(uint32_t who, uint32_t asker, uint64_t after, uint32_t *out_idx) {
    const people_members *members = &access_view_bench_get_world()->members;
    bool have = false;
    uint32_t best = 0;
    for (uint32_t idx = 0; idx < members->count; idx++) {
        uint32_t target = members->rows[idx].person;
        if (!model_sees_person(who, asker, target) || target <= after) continue;
        if (!have || target < best) { best = target; *out_idx = idx; have = true; }
    }
    return have;
}

static void model_fill_people(uint32_t who, uint32_t asker, uint64_t after) {
    const people_members *members = &access_view_bench_get_world()->members;
    uint32_t total = 0, after_total = 0, shown = 0, found = 0;
    uint64_t last = after;
    for (uint32_t idx = 0; idx < members->count; idx++) {
        if (!model_sees_person(who, asker, members->rows[idx].person)) continue;
        total++;
        if (members->rows[idx].person > after) after_total++;
    }
    model_head(total, "person", "people");
    while (model_next_person(who, asker, last, &found)) {
        size_t mark = g_model_len;
        model_put_person(&members->rows[found]);
        if (g_model_len > ACCESS_VIEW_TEXT_BUDGET - ACCESS_VIEW_MORE_BYTES) { g_model_len = mark; break; }
        last = members->rows[found].person;
        shown++;
    }
    if (shown < after_total) model_more(after_total - shown, last);
}

static bool model_project_earlier(uint32_t who, uint32_t asker, uint32_t limit) {
    const people_teams *teams = &access_view_bench_get_world()->teams;
    for (uint32_t idx = 0; idx < limit; idx++) {
        if (teams->rows[idx].project == teams->rows[limit].project && model_sees_person(who, asker, teams->rows[idx].person)) return true;
    }
    return false;
}

static bool model_next_project(uint32_t who, uint32_t asker, uint64_t after, uint64_t *out_proj) {
    const people_teams *teams = &access_view_bench_get_world()->teams;
    bool have = false;
    uint64_t best = 0;
    for (uint32_t idx = 0; idx < teams->count; idx++) {
        uint64_t proj = teams->rows[idx].project;
        if (!model_sees_person(who, asker, teams->rows[idx].person) || proj <= after) continue;
        if (!have || proj < best) { best = proj; have = true; }
    }
    *out_proj = best;
    return have;
}

static void model_put_project(uint32_t who, uint32_t asker, uint64_t proj) {
    const people_teams *teams = &access_view_bench_get_world()->teams;
    char stamp[32];
    uint32_t members = 0;
    for (uint32_t idx = 0; idx < teams->count; idx++) {
        if (teams->rows[idx].project == proj && model_sees_person(who, asker, teams->rows[idx].person)) members++;
    }
    snprintf(g_part, sizeof g_part, "Project %" PRIu64 ": %" PRIu32 " %s.\n", proj, members, members == 1u ? "person" : "people");
    model_str(g_part);
    for (uint32_t idx = 0; idx < teams->count; idx++) {
        if (teams->rows[idx].project != proj || !model_sees_person(who, asker, teams->rows[idx].person)) continue;
        snprintf(g_part, sizeof g_part, "  person %" PRIu32 " since %s", teams->rows[idx].person, model_moment_str(teams->rows[idx].since_us, stamp));
        model_str(g_part);
        model_put_source(&teams->rows[idx]);
    }
}

static uint32_t model_teams_counts(uint32_t who, uint32_t asker, uint64_t after, uint32_t *after_out) {
    const people_teams *teams = &access_view_bench_get_world()->teams;
    uint32_t total = 0;
    for (uint32_t idx = 0; idx < teams->count; idx++) {
        if (!model_sees_person(who, asker, teams->rows[idx].person) || model_project_earlier(who, asker, idx)) continue;
        total++;
        if (teams->rows[idx].project > after) (*after_out)++;
    }
    return total;
}

static void model_fill_teams(uint32_t who, uint32_t asker, uint64_t after) {
    uint32_t after_total = 0, shown = 0;
    uint32_t total = model_teams_counts(who, asker, after, &after_total);
    uint64_t last = after, proj = 0;
    model_head(total, "project", "projects");
    while (model_next_project(who, asker, last, &proj)) {
        size_t mark = g_model_len;
        model_put_project(who, asker, proj);
        if (g_model_len > ACCESS_VIEW_TEXT_BUDGET - ACCESS_VIEW_MORE_BYTES) { g_model_len = mark; break; }
        last = proj;
        shown++;
    }
    if (shown > 0u && who == 2u) model_str("Every owner belongs to every team.\n");
    if (shown < after_total) model_more(after_total - shown, last);
}

static void model_fill_invites(uint32_t who) {
    const access_view_bench_world *world = access_view_bench_get_world();
    char stamp[32];
    uint32_t total = 0;
    for (uint32_t idx = 0; who == 2u && idx < world->invites.count; idx++) {
        if (world->now_us == INT64_MIN || world->now_us < world->invites.rows[idx].until_us) total++;
    }
    model_head(total, "open invitation", "open invitations");
    for (uint32_t idx = 0; who == 2u && idx < world->invites.count; idx++) {
        const people_invite *row = &world->invites.rows[idx];
        if (world->now_us != INT64_MIN && world->now_us >= row->until_us) continue;
        snprintf(g_part, sizeof g_part, "Invitation %" PRIu32 ": made by person %" PRIu32 ", good until %s.\n",
                 row->invite, row->by_person, model_moment_str(row->until_us, stamp));
        model_str(g_part);
    }
}

static void model_fill_passkeys(uint32_t who, uint32_t asker) {
    const passkeys_keys *keys = &access_view_bench_get_world()->keys;
    char stamp[32];
    uint32_t total = 0;
    for (uint32_t idx = 0; who != 0u && asker != 0u && idx < keys->count; idx++) {
        if (keys->rows[idx].person == asker) total++;
    }
    model_head(total, "passkey of yours", "passkeys of yours");
    for (uint32_t idx = 0; who != 0u && asker != 0u && idx < keys->count; idx++) {
        const passkeys_key *row = &keys->rows[idx];
        if (row->person != asker) continue;
        if (row->used_us <= 0) snprintf(g_part, sizeof g_part, "Passkey %" PRIu32 ": not used yet.\n", row->key);
        else snprintf(g_part, sizeof g_part, "Passkey %" PRIu32 ": last used %s.\n", row->key, model_moment_str(row->used_us, stamp));
        model_str(g_part);
    }
}

static void model_fill_sessions(uint32_t who, uint32_t asker) {
    const passkeys_sessions *sessions = &access_view_bench_get_world()->sessions;
    char stamp[32];
    uint32_t total = 0;
    for (uint32_t idx = 0; idx < sessions->count; idx++) {
        if (model_session_good(who, asker, &sessions->rows[idx])) total++;
    }
    model_head(total, "session of yours", "sessions of yours");
    for (uint32_t idx = 0; idx < sessions->count; idx++) {
        const passkeys_session *row = &sessions->rows[idx];
        const char *where = row->kind == PASSKEYS_BROWSER ? "browser" : (row->kind == PASSKEYS_WINDOW ? "window" : "program");
        if (!model_session_good(who, asker, row)) continue;
        snprintf(g_part, sizeof g_part, "Session %" PRIu32 ": %s, passkey %" PRIu32 ", until %s.\n",
                 row->session, where, row->key, model_moment_str(row->until_us, stamp));
        model_str(g_part);
    }
}

static void model_act_asker(const acts_open *act, char out[36]) {
    if (act->asker_class == ACTS_ASKER_PERSON) snprintf(out, 36, "person %" PRIu32, act->asker);
    else if (act->asker_class == ACTS_ASKER_AGENT && act->asker != 0u) snprintf(out, 36, "an agent of person %" PRIu32, act->asker);
    else if (act->asker_class == ACTS_ASKER_AGENT) snprintf(out, 36, "an agent");
    else snprintf(out, 36, "%s", act->asker_class == ACTS_ASKER_MACHINE ? "a machine" : "somebody");
}

static void model_put_act(const acts_open *act) {
    static const char *const names[13] = {
        NULL, "new version", "key", "machine in", "machine out", "new owner", "new passkey",
        "delete", "standing yes", "money limit", "paper opener", "into a team", "fault without a guard",
    };
    char kind_buf[24], asker_buf[36], stamp[32];
    if (act->kind >= 1u && act->kind <= 12u) snprintf(kind_buf, sizeof kind_buf, "%s", names[act->kind]);
    else snprintf(kind_buf, sizeof kind_buf, "kind %" PRIu16, act->kind);
    model_act_asker(act, asker_buf);
    snprintf(g_part, sizeof g_part, "Act %" PRIu64 " (%s), asked by %s, until %s, page /door/act/%" PRIu64 ":\n  ",
             act->act, kind_buf, asker_buf, model_moment_str(act->until_us, stamp), act->act);
    model_str(g_part);
    model_put(act->text, act->text_bytes > ACTS_TEXT_MOST ? ACTS_TEXT_MOST : act->text_bytes);
    model_str("\n");
    if (act->person == 0u) return;
    snprintf(g_part, sizeof g_part, "  has the yes of person %" PRIu32 "\n", act->person);
    model_str(g_part);
}

static const acts_open *model_next_act(uint32_t who, uint32_t asker, uint64_t after) {
    const acts_waiting *waiting = &access_view_bench_get_world()->waiting;
    const acts_open *best = NULL;
    for (uint32_t idx = 0; idx < waiting->count; idx++) {
        const acts_open *act = &waiting->rows[idx];
        if (model_sees_act(who, asker, act) && act->act > after && (best == NULL || act->act < best->act)) best = act;
    }
    return best;
}

static uint32_t model_acts_counts(uint32_t who, uint32_t asker, uint64_t after, uint32_t *after_out) {
    const acts_waiting *waiting = &access_view_bench_get_world()->waiting;
    uint32_t total = 0;
    for (uint32_t idx = 0; idx < waiting->count; idx++) {
        if (!model_sees_act(who, asker, &waiting->rows[idx])) continue;
        total++;
        if (waiting->rows[idx].act > after) (*after_out)++;
    }
    return total;
}

static void model_fill_acts(uint32_t who, uint32_t asker, uint64_t after) {
    uint32_t after_total = 0, shown = 0;
    uint32_t total = model_acts_counts(who, asker, after, &after_total);
    uint64_t last = after;
    model_head(total, "act waiting", "acts waiting");
    for (;;) {
        const acts_open *best = model_next_act(who, asker, last);
        size_t mark = g_model_len;
        if (best == NULL) break;
        model_put_act(best);
        if (g_model_len > ACCESS_VIEW_TEXT_BUDGET - ACCESS_VIEW_MORE_BYTES) { g_model_len = mark; break; }
        last = best->act;
        shown++;
    }
    if (shown < after_total) model_more(after_total - shown, last);
}

static const char *model_key_mark(const keyring_key *key, char out[24]) {
    for (uint32_t idx = 0; idx < KEYRING_FINGERPRINT_BYTES; idx++) {
        if (key->fingerprint[idx] != 0u) {
            snprintf(out, 24, "fingerprint %02x%02x%02x%02x", key->fingerprint[0], key->fingerprint[1], key->fingerprint[2], key->fingerprint[3]);
            return out;
        }
    }
    return "no value";
}

static void model_put_key_head(const keyring_key *key) {
    static const char *const actions[7] = {"changed", "set", "brought back", "removed", "renewed", "found at the start", "missing at the start"};
    char mark_buf[24], ver_buf[24], stamp[32];
    const char *action = key->action >= 1u && key->action <= 6u ? actions[key->action] : "changed";
    if (key->version == 0u) snprintf(ver_buf, sizeof ver_buf, "not known");
    else snprintf(ver_buf, sizeof ver_buf, "%" PRIu32, key->version);
    snprintf(g_part, sizeof g_part, "%s %" PRIu32 ", ", key->form == KEYRING_LOGIN ? "Login" : "Key", key->key);
    model_str(g_part);
    if (key->name_held == KEYRING_SEALED) model_str("name sealed");
    else model_put(key->name, key->name_bytes > KEYRING_NAME_MOST ? KEYRING_NAME_MOST : key->name_bytes);
    snprintf(g_part, sizeof g_part, ", version %s, %s, %s", ver_buf, model_key_mark(key, mark_buf), action);
    model_str(g_part);
    if (key->person != 0u) {
        snprintf(g_part, sizeof g_part, " by person %" PRIu32, key->person);
        model_str(g_part);
    }
    snprintf(g_part, sizeof g_part, " on %s.\n", model_moment_str(key->changed_us, stamp));
    model_str(g_part);
}

static void model_put_key_uses(const keyring_key *key) {
    char stamp[32];
    bool used = false;
    for (uint32_t place = 0; place < KEYRING_PLACES_MOST; place++) {
        if (key->uses[place].times == 0u) continue;
        used = true;
        snprintf(g_part, sizeof g_part, "  used at place %" PRIu32 ", last on %s\n", place, model_moment_str(key->uses[place].last_us, stamp));
        model_str(g_part);
    }
    if (!used) model_str("  not used yet\n");
    if (key->copies == 0u && key->version != 0u) model_str("  only on one machine yet\n");
    if (key->stale != 0u) model_str("  replace it at its source\n");
}

static const keyring_key *model_next_key(uint64_t after) {
    const keyring_keys *book = &access_view_bench_get_world()->book;
    const keyring_key *best = NULL;
    for (uint32_t idx = 0; idx < book->count; idx++) {
        if (book->rows[idx].key > after && (best == NULL || book->rows[idx].key < best->key)) best = &book->rows[idx];
    }
    return best;
}

static uint32_t model_keys_after(uint64_t after) {
    const keyring_keys *book = &access_view_bench_get_world()->book;
    uint32_t count = 0;
    for (uint32_t idx = 0; idx < book->count; idx++) {
        if (book->rows[idx].key > after) count++;
    }
    return count;
}

static void model_fill_keys(uint32_t who, uint64_t after) {
    const keyring_keys *book = &access_view_bench_get_world()->book;
    uint32_t after_total = who == 2u ? model_keys_after(after) : 0u, shown = 0;
    uint64_t last = after;
    model_head(who == 2u ? book->count : 0u, "key", "keys");
    if (who != 2u) return;
    for (;;) {
        const keyring_key *best = model_next_key(last);
        size_t mark = g_model_len;
        if (best == NULL) break;
        model_put_key_head(best);
        model_put_key_uses(best);
        if (g_model_len > ACCESS_VIEW_TEXT_BUDGET - ACCESS_VIEW_MORE_BYTES) { g_model_len = mark; break; }
        last = best->key;
        shown++;
    }
    if (shown < after_total) model_more(after_total - shown, last);
}

static void model_fill_openers(uint32_t who) {
    const keyring_openers *openers = &access_view_bench_get_world()->openers;
    char stamp[32];
    model_head(who == 2u ? openers->count : 0u, "opener", "openers");
    for (uint32_t idx = 0; who == 2u && idx < openers->count; idx++) {
        const keyring_opener *row = &openers->rows[idx];
        if (row->kind == KEYRING_PAPER) {
            snprintf(g_part, sizeof g_part, "Opener %" PRIu32 ": paper, added by person %" PRIu32 " on %s.\n",
                     row->opener, row->person, model_moment_str(row->added_us, stamp));
        } else {
            snprintf(g_part, sizeof g_part, "Opener %" PRIu32 ": machine %" PRIu32 ", added by person %" PRIu32 " on %s.\n",
                     row->opener, row->machine, row->person, model_moment_str(row->added_us, stamp));
        }
        model_str(g_part);
    }
}

core_str_t access_view_fuzz_model_render(const access_view_fuzz_query *query, const access_view_fuzz_taken *taken) {
    uint32_t who = model_who(query->person, query->caller);
    g_taken = taken;
    g_model_len = 0;
    if (query->tool == ACCESS_TOOL_PEOPLE_LIST) model_fill_people(who, query->person, query->after);
    else if (query->tool == ACCESS_TOOL_TEAMS_LIST) model_fill_teams(who, query->person, query->after);
    else if (query->tool == ACCESS_TOOL_INVITATIONS_LIST) model_fill_invites(who);
    else if (query->tool == ACCESS_TOOL_PASSKEYS_LIST) model_fill_passkeys(who, query->person);
    else if (query->tool == ACCESS_TOOL_SESSIONS_LIST) model_fill_sessions(who, query->person);
    else if (query->tool == ACCESS_TOOL_ACTS_LIST) model_fill_acts(who, query->person, query->after);
    else if (query->tool == ACCESS_TOOL_KEYS_LIST) model_fill_keys(who, query->after);
    else model_fill_openers(who);
    return (core_str_t){g_model_text, g_model_len};
}
