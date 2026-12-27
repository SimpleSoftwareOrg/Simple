#include "systems/posting/system/walks/tests/posting_advice_kit.h"

#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"

enum {
    ADVICE_KNOWN_CAP = 64,
    ADVICE_ARGS_CAP = 256,
    ADVICE_OUTCOME_AUTO = 0,
    ADVICE_OUTCOME_ONLINE = 1,
    ADVICE_OUTCOME_NOT_ONLINE = 2,
    ADVICE_HEX_LEN = 32
};

typedef struct advice_unplay_row {
    const char *needle;
    const char *reason;
} advice_unplay_row;

typedef struct advice_verb_row {
    const char *token;
    uint8_t kind;
    uint8_t reserved[7];
} advice_verb_row;

typedef struct advice_tool_map {
    uint16_t tool;
    uint8_t step;
    uint8_t reserved[5];
} advice_tool_map;

static const char *const ADVICE_LEADS[] = {
    "do=", "do: ", "next: ", "what to do:", "to do:", "nothing", "not ", "to ",
    "look ", "open the channel", "take the old post", "settle ", "wait", "then ",
    "after ", "if ", "approve", "publish ", "set ", "change ", "give ", "an owner",
    "tell the operator", "choose:", "read the post:", "delete ", "remove ", "correct ",
    "post it ", "call ", "for another post", "this ", "the ", "do nothing", "it ",
    "has no rhythm", "no free time", "write a new post", "or,", "or ", "do not call",
    "withdraw ", "first ", "see look first", "leave it alone", "and ", "otherwise ",
    "in a few seconds", "schedule ", "reject ", "simple ", "with this channel's",
    "show has ", "refused:", "updated.", "closed:", "hidden:", "online:", "a new version"
};

static const advice_unplay_row ADVICE_UNPLAYABLE[] = {
    {"posting_rule_set", "owner rule"}, {"posting_channel_desc_set", "owner channel"},
    {"rule_set with kind=notices", "owner notices"}, {"approve_period", "batch approval"},
    {"tell the operator", "human escalation"}, {"give the event a ", "calendar picture"},
    {"in the calendar", "calendar action"}, {"do not call withdraw", "negative warning"},
    {"withdraw would take", "negative warning"}, {"nothing", "no-op or info"},
    {"leave it alone", "no-op"}, {"no free time", "info prefix"},
    {"look at why approve", "refers to refusal"}, {"see look first", "refers to look first"},
    {"do what it", "defers to alert"}, {"test bot", "owner setup"},
    {"this channel cannot ", "capability note"}, {"stays online", "info clause"},
    {"can not go out", "info clause"}, {"this notice stays", "lasting notice"},
    {"no rule sends", "info prefix"}, {"ask the person", "human choice"},
    {"delete the characters", "manual cleanup"}, {"choose a text", "human choice"},
    {"not a draft", "info before show"}, {"begun or is over", "info"},
    {"is still online", "conditional guard"}, {"if it is", "conditional guard"},
    {"if its text", "conditional guard"}, {"simple does not change", "info clause"},
    {"goes out as a new post", "info suffix"}, {"replaces the old text", "info suffix"},
    {"open this address", "browser check"}
};

static const advice_verb_row ADVICE_VERBS[] = {
    {.token = "route_ids_set", .kind = ADVICE_STEP_ROUTE_IDS}, {.token = "manual_posted", .kind = ADVICE_STEP_MANUAL_POSTED},
    {.token = "manual_skip", .kind = ADVICE_STEP_MANUAL_SKIP}, {.token = "waiting_all", .kind = ADVICE_STEP_WAITING_ALL},
    {.token = "withdraw", .kind = ADVICE_STEP_WITHDRAW}, {.token = "schedule", .kind = ADVICE_STEP_SCHEDULE},
    {.token = "resolve", .kind = ADVICE_STEP_RESOLVE}, {.token = "approve", .kind = ADVICE_STEP_APPROVE},
    {.token = "compose", .kind = ADVICE_STEP_COMPOSE}, {.token = "waiting", .kind = ADVICE_STEP_WAITING},
    {.token = "reject", .kind = ADVICE_STEP_REJECT}, {.token = "alerts", .kind = ADVICE_STEP_ALERTS},
    {.token = "where", .kind = ADVICE_STEP_WHERE}, {.token = "edit", .kind = ADVICE_STEP_EDIT},
    {.token = "show", .kind = ADVICE_STEP_SHOW}
};

static const advice_tool_map ADVICE_TOOLS[] = {
    {.tool = POSTING_TOOL_SHOW, .step = ADVICE_STEP_SHOW}, {.tool = POSTING_TOOL_WAITING, .step = ADVICE_STEP_WAITING},
    {.tool = POSTING_TOOL_ALERTS, .step = ADVICE_STEP_ALERTS}, {.tool = POSTING_TOOL_WAITING_ALL, .step = ADVICE_STEP_WAITING_ALL},
    {.tool = POSTING_TOOL_WHERE, .step = ADVICE_STEP_WHERE}, {.tool = POSTING_TOOL_SCHEDULE, .step = ADVICE_STEP_SCHEDULE},
    {.tool = POSTING_TOOL_WITHDRAW, .step = ADVICE_STEP_WITHDRAW}, {.tool = POSTING_TOOL_EDIT, .step = ADVICE_STEP_EDIT},
    {.tool = POSTING_TOOL_APPROVE, .step = ADVICE_STEP_APPROVE}, {.tool = POSTING_TOOL_REJECT, .step = ADVICE_STEP_REJECT},
    {.tool = POSTING_TOOL_RESOLVE, .step = ADVICE_STEP_RESOLVE}
};

static advice_stats advice_counts;
static const advice_known_row *advice_known_rows;
static size_t advice_known_len;
static size_t advice_known_hits[ADVICE_KNOWN_CAP];
static advice_report_fn advice_reporter;
static advice_way advice_way_pool[ADVICE_MAX_WAYS];
static advice_way advice_curr_way;
static char advice_line_buf[ADVICE_MAX_SENTENCE];
static char advice_reply_snap[WALK_REPLY];
static char advice_args_buf[ADVICE_ARGS_CAP];
static char advice_note_buf[ADVICE_MAX_NOTE];
static char advice_pub_buf[WALK_HEX];
static walk_step advice_walk_step;

static unsigned char advice_lower(unsigned char byte) {
    return (byte >= 'A' && byte <= 'Z') ? (unsigned char)(byte + ('a' - 'A')) : byte;
}

static const char *advice_find_ci(const char *haystack, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0u) return haystack;
    for (const char *cur = haystack; *cur != '\0'; cur++) {
        size_t pos = 0u;
        while (pos < nlen && cur[pos] != '\0' &&
               advice_lower((unsigned char)cur[pos]) == advice_lower((unsigned char)needle[pos])) {
            pos += 1u;
        }
        if (pos == nlen) return cur;
    }
    return NULL;
}

static bool advice_starts_ci(const char *text, const char *prefix) {
    size_t plen = strlen(prefix);
    for (size_t pos = 0u; pos < plen; pos++) {
        if (advice_lower((unsigned char)text[pos]) != advice_lower((unsigned char)prefix[pos])) return false;
    }
    return true;
}

void advice_stats_reset(void) { memset(&advice_counts, 0, sizeof advice_counts); }
const advice_stats *advice_stats_get(void) { return &advice_counts; }
void advice_clear_known_hits(void) { memset(advice_known_hits, 0, sizeof advice_known_hits); }
size_t advice_known_hit_count(size_t index) { return index < advice_known_len ? advice_known_hits[index] : 0u; }
void advice_set_reporter(advice_report_fn reporter) { advice_reporter = reporter; }

void advice_set_known_table(const advice_known_row *rows, size_t count) {
    advice_known_rows = rows;
    advice_known_len = count <= ADVICE_KNOWN_CAP ? count : ADVICE_KNOWN_CAP;
    memset(advice_known_hits, 0, sizeof advice_known_hits);
}

const char *advice_step_name(uint8_t kind) {
    static const char *const NAMES[] = {
        "none", "show", "edit", "approve", "reject", "withdraw", "schedule", "resolve",
        "route_ids_set", "compose", "wait", "hand_delete", "hand_correct", "hand_post",
        "waiting", "alerts", "where", "waiting_all", "manual_posted", "manual_skip"
    };
    return kind < sizeof NAMES / sizeof NAMES[0] ? NAMES[kind] : "unknown";
}

bool advice_leads_match(const char *sentence) {
    const char *trim = sentence;
    while (*trim == ' ' || *trim == '\t') trim += 1;
    for (size_t index = 0u; index < sizeof ADVICE_LEADS / sizeof ADVICE_LEADS[0]; index++) {
        if (advice_starts_ci(trim, ADVICE_LEADS[index])) return true;
    }
    return false;
}

const char *advice_unplay_reason(const char *way_text) {
    for (size_t index = 0u; index < sizeof ADVICE_UNPLAYABLE / sizeof ADVICE_UNPLAYABLE[0]; index++) {
        if (advice_find_ci(way_text, ADVICE_UNPLAYABLE[index].needle) != NULL) return ADVICE_UNPLAYABLE[index].reason;
    }
    return NULL;
}

bool advice_needs_lead_check(const char *sentence) {
    if (advice_starts_ci(sentence, "do=") || advice_find_ci(sentence, " do=") != NULL) return true;
    if (advice_starts_ci(sentence, "do: ") || advice_starts_ci(sentence, "next: ")) return true;
    return advice_find_ci(sentence, " call ") != NULL;
}

static bool advice_is_word_byte(unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '_';
}

static void advice_read_hex32(const char *text, char out[WALK_HEX]) {
    const char *found = strstr(text, "pub_id=");
    size_t offset = 7u;
    out[0] = '\0';
    if (found == NULL) { found = strstr(text, "pub "); offset = 4u; }
    if (found == NULL) return;
    found += offset;
    for (size_t index = 0u; index < ADVICE_HEX_LEN; index++) {
        unsigned char byte = (unsigned char)found[index];
        bool hex = (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
        if (!hex) { out[0] = '\0'; return; }
        out[index] = found[index];
    }
    out[ADVICE_HEX_LEN] = '\0';
}

static bool advice_match_verb(const char *cursor, uint8_t *out_kind) {
    for (size_t index = 0u; index < sizeof ADVICE_VERBS / sizeof ADVICE_VERBS[0]; index++) {
        const char *tok = ADVICE_VERBS[index].token;
        size_t len = strlen(tok);
        if (strncmp(cursor, tok, len) != 0 || advice_is_word_byte((unsigned char)cursor[len])) continue;
        *out_kind = ADVICE_VERBS[index].kind;
        return true;
    }
    return false;
}

static void advice_push_step(advice_way *way, uint8_t kind, const char *row_text) {
    advice_step *slot;
    if (way->count >= ADVICE_MAX_STEPS) return;
    slot = &way->steps[way->count];
    memset(slot, 0, sizeof *slot);
    slot->kind = kind;
    if (kind == ADVICE_STEP_RESOLVE) {
        if (strstr(way->text, "not_online") != NULL) slot->outcome = ADVICE_OUTCOME_NOT_ONLINE;
        else if (strstr(way->text, "\"online\"") != NULL || strstr(way->text, "outcome online") != NULL) slot->outcome = ADVICE_OUTCOME_ONLINE;
        advice_read_hex32(row_text, slot->pub_id);
        if (slot->pub_id[0] == '\0') advice_read_hex32(way->text, slot->pub_id);
    } else if (kind == ADVICE_STEP_MANUAL_POSTED || kind == ADVICE_STEP_MANUAL_SKIP) {
        advice_read_hex32(row_text, slot->pub_id);
    }
    way->count += 1u;
}

static bool advice_is_negated(const char *way_text, const char *pos) {
    const char *neg = advice_find_ci(way_text, "do not call ");
    if (neg != NULL && neg < pos && (size_t)(pos - neg) <= 16u) return true;
    if (advice_find_ci(way_text, "where it stands") != NULL && strncmp(pos, "where", 5u) == 0) return true;
    if (advice_find_ci(way_text, "it then names resolve") != NULL && strncmp(pos, "resolve", 7u) == 0) return true;
    return advice_find_ci(way_text, "withdraw would take") != NULL && strncmp(pos, "withdraw", 8u) == 0;
}

static void advice_scan_hand_wait(const char *way_text, const char *row_text, advice_way *way) {
    if (advice_find_ci(way_text, "wait a minute") != NULL) advice_push_step(way, ADVICE_STEP_WAIT, row_text);
    if (advice_find_ci(way_text, "by hand") == NULL) return;
    if (advice_find_ci(way_text, "delete ") != NULL || advice_find_ci(way_text, "remove ") != NULL) {
        advice_push_step(way, ADVICE_STEP_HAND_DELETE, row_text);
    }
    if (advice_find_ci(way_text, "correct ") != NULL || advice_find_ci(way_text, "change it") != NULL) {
        advice_push_step(way, ADVICE_STEP_HAND_CORRECT, row_text);
    }
    if (advice_find_ci(way_text, "post it ") != NULL && strstr(way_text, "manual_posted") == NULL) {
        advice_push_step(way, ADVICE_STEP_HAND_POST, row_text);
    }
}

bool advice_parse_way(const char *way_text, const char *row_text, advice_way *out_way) {
    const char *cursor = way_text;
    memset(out_way, 0, sizeof *out_way);
    (void)snprintf(out_way->text, sizeof out_way->text, "%s", way_text);
    if (advice_find_ci(way_text, "schedule") != NULL && strstr(way_text, "not needed") != NULL) out_way->schedule_not_needed = 1u;
    advice_scan_hand_wait(way_text, row_text, out_way);
    while (*cursor != '\0') {
        uint8_t kind = ADVICE_STEP_NONE;
        bool at_start = cursor == way_text || !advice_is_word_byte((unsigned char)cursor[-1]);
        if (at_start && advice_match_verb(cursor, &kind) && !advice_is_negated(way_text, cursor)) {
            advice_push_step(out_way, kind, row_text);
        }
        cursor += 1;
    }
    if (out_way->count == 0u && advice_unplay_reason(way_text) != NULL) {
        out_way->unplayable = 1u;
        return true;
    }
    return out_way->count > 0u;
}

bool advice_split_ways(const char *sentence, advice_way *ways, size_t *out_count) {
    const char *cursor = sentence;
    size_t count = 0u;
    while (*cursor != '\0' && count < ADVICE_MAX_WAYS) {
        const char *split = strstr(cursor, "; or ");
        size_t len = split == NULL ? strlen(cursor) : (size_t)(split - cursor);
        if (len >= ADVICE_MAX_WAY) len = ADVICE_MAX_WAY - 1u;
        memset(&ways[count], 0, sizeof ways[count]);
        memcpy(ways[count].text, cursor, len);
        ways[count].text[len] = '\0';
        count += 1u;
        if (split == NULL) break;
        cursor = split + 5u;
    }
    *out_count = count;
    return count > 0u;
}

static bool advice_apply_setup(ctest_t *test, uint8_t setup) {
    static _Alignas(8) unsigned char room[sizeof(editorial_rule_term) + 16u];
    if (setup == ADVICE_SETUP_NAME_TERM) {
        editorial_rule_term term = {.term_bytes = 6u};
        approval_kit_name(test, "Winter banned");
        memcpy(room, &term, sizeof term);
        memcpy(room + sizeof term, "banned", 6u);
        return posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_ADDED, room,
                                  (uint32_t)(sizeof term + 6u)) == EVSTEP_DONE;
    }
    if (setup == ADVICE_SETUP_NAME_PRICE) { approval_kit_name(test, "Winter 10 EUR"); return walk_act(test, 'F'); }
    return setup != ADVICE_SETUP_TEXT_PRICE || (walk_act(test, 'J') && walk_act(test, 'F'));
}

bool advice_replay(ctest_t *test, const advice_context *context) {
    if (!walk_play(test, context->history)) return false;
    if (context->setup != ADVICE_SETUP_PLAIN && !advice_apply_setup(test, context->setup)) return false;
    if (context->delay_s > 0u) walk_pass(context->delay_s);
    return true;
}

static bool advice_do_compose(ctest_t *test, advice_context *context) {
    context->compose_seq += 1u;
    (void)snprintf(advice_args_buf, sizeof advice_args_buf,
                   "{\"key\":\"adv-%u\",\"channel\":%u,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"Composed\"}",
                   (unsigned)context->compose_seq, (unsigned)walk_now()->channel, (long long)walk_now()->start_utc);
    return approval_kit_tool(test, ADVICE_COMPOSE_TOOL, advice_args_buf);
}

static bool advice_do_resolve(ctest_t *test, const advice_step *step) {
    const walk_call *lost = walk_open_loss(NULL);
    const char *outcome = step->outcome == ADVICE_OUTCOME_ONLINE ? "online" : "not_online";
    if (step->pub_id[0] != '\0') (void)snprintf(advice_pub_buf, WALK_HEX, "%s", step->pub_id);
    else if (lost != NULL && lost->pub_id[0] != '\0') (void)snprintf(advice_pub_buf, WALK_HEX, "%s", lost->pub_id);
    else (void)snprintf(advice_pub_buf, WALK_HEX, "%s", walk_now()->started);
    if (advice_pub_buf[0] == '\0') return false;
    if (step->outcome == ADVICE_OUTCOME_AUTO) {
        const walk_call *match = walk_open_loss(advice_pub_buf);
        outcome = (match != NULL ? match->was_done != 0u : walk_online() > 0u) ? "online" : "not_online";
    }
    (void)snprintf(advice_args_buf, sizeof advice_args_buf, "{\"pub_id\":\"%s\",\"outcome\":\"%s\"}", advice_pub_buf, outcome);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, advice_args_buf);
}

static bool advice_do_read(ctest_t *test, uint8_t kind) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    char hex[WALK_HEX];
    if (kind == ADVICE_STEP_SHOW) return walk_post_tool(test, POSTING_TOOL_SHOW, "");
    if (kind == ADVICE_STEP_WAITING) return approval_kit_tool(test, POSTING_TOOL_WAITING, "{}");
    if (kind == ADVICE_STEP_ALERTS) return approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}");
    if (kind == ADVICE_STEP_WAITING_ALL) return approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}");
    if (kind != ADVICE_STEP_WHERE) return false;
    posting_bench_id(event_id, 0x20u, APPROVAL_KIT_EVENT);
    walk_hex(event_id, hex);
    (void)snprintf(advice_args_buf, sizeof advice_args_buf, "{\"event_id\":\"%s\"}", hex);
    return approval_kit_tool(test, POSTING_TOOL_WHERE, advice_args_buf);
}

static bool advice_is_mutating(uint8_t kind) {
    return (kind >= ADVICE_STEP_EDIT && kind <= ADVICE_STEP_ROUTE_IDS);
}

static bool advice_run_other(ctest_t *test, const advice_step *step) {
    if (step->kind == ADVICE_STEP_WAIT) { walk_pass(ADVICE_WAIT_SECONDS); return true; }
    if (step->kind == ADVICE_STEP_RESOLVE) return advice_do_resolve(test, step);
    if (step->kind == ADVICE_STEP_HAND_DELETE) { walk_delete_by_hand(walk_own_number()); return true; }
    if (step->kind == ADVICE_STEP_HAND_CORRECT) { walk_correct_by_hand(); return true; }
    if (step->kind == ADVICE_STEP_HAND_POST) { walk_post_by_hand(); return true; }
    if (step->kind != ADVICE_STEP_MANUAL_POSTED && step->kind != ADVICE_STEP_MANUAL_SKIP) {
        return advice_do_read(test, step->kind);
    }
    memset(&advice_walk_step, 0, sizeof advice_walk_step);
    (void)snprintf(advice_walk_step.name, sizeof advice_walk_step.name, "%s", advice_step_name(step->kind));
    (void)snprintf(advice_walk_step.pub_id, sizeof advice_walk_step.pub_id, "%s", step->pub_id);
    return walk_take(test, &advice_walk_step);
}

bool advice_run_step(ctest_t *test, advice_context *context, const advice_step *step) {
    static const char LETTERS[] = "earwp";
    advice_counts.calls += 1u;
    if (step->kind >= ADVICE_STEP_EDIT && step->kind <= ADVICE_STEP_SCHEDULE) {
        return walk_act(test, LETTERS[step->kind - ADVICE_STEP_EDIT]);
    }
    if (step->kind == ADVICE_STEP_ROUTE_IDS) return walk_act(test, 'U');
    if (step->kind == ADVICE_STEP_COMPOSE) return advice_do_compose(test, context);
    return advice_run_other(test, step);
}

static bool advice_row_matches(const advice_known_row *row, const advice_context *context,
                             uint8_t kind, const char *detail) {
    if (row->kind != kind || row->setup != context->setup) return false;
    if (row->delay_s != context->delay_s || row->tool != context->tool) return false;
    if (strcmp(row->history, context->history) != 0) return false;
    return row->needle == NULL || strstr(detail, row->needle) != NULL;
}

static bool advice_match_known(const advice_context *context, uint8_t kind, const char *detail) {
    for (size_t index = 0u; index < advice_known_len; index++) {
        if (!advice_row_matches(&advice_known_rows[index], context, kind, detail)) continue;
        advice_known_hits[index] += 1u;
        return true;
    }
    return false;
}

static void advice_emit_finding(ctest_t *test, const advice_context *context, uint8_t kind, const char *detail) {
    advice_counts.findings += 1u;
    if (advice_match_known(context, kind, detail)) { advice_counts.known_hits += 1u; return; }
    advice_counts.unexpected += 1u;
    if (advice_reporter != NULL) { advice_reporter(test, context, kind, detail); return; }
    (void)fprintf(stderr, "ADVICE[%u] hist='%s' delay=%u setup=%u tool=%u: %.220s\n", (unsigned)kind,
                  context->history, (unsigned)context->delay_s, (unsigned)context->setup,
                  (unsigned)context->tool, detail);
    posting_kit_true(test, false, __LINE__);
}

static bool advice_end_expects_one(const advice_way *way, uint8_t last) {
    const walk_world *world = walk_now();
    bool open_ok = world->status == WALK_PUBLISHED && !walk_event_is_over() && world->is_by_hand == 0u;
    if (!open_ok || world->place == WALK_PLACE_NONE) return false;
    return last == ADVICE_STEP_SCHEDULE || (last == ADVICE_STEP_APPROVE && way->schedule_not_needed != 0u);
}

static void advice_check_end(ctest_t *test, const advice_context *context, const advice_way *way) {
    uint8_t last = ADVICE_STEP_NONE;
    const walk_world *world = walk_now();
    bool can_del = (world->flags & EDITORIAL_CHAN_CAN_DELETE) != 0u && world->is_by_hand == 0u;
    for (uint32_t index = 0u; index < way->count; index++) {
        if (advice_is_mutating(way->steps[index].kind)) last = way->steps[index].kind;
    }
    if (last == ADVICE_STEP_WITHDRAW) {
        walk_settle(test);
        if (can_del && walk_online() > 0u) advice_emit_finding(test, context, ADVICE_FIND_BAD_END, "after withdraw, still online");
        return;
    }
    if (!advice_end_expects_one(way, last)) return;
    walk_settle(test);
    if (walk_online() != 1u) advice_emit_finding(test, context, ADVICE_FIND_BAD_END, "after schedule/approve, not one online");
}

static void advice_follow_one(ctest_t *test, advice_context *context, const advice_way *way) {
    if (way->unplayable != 0u) { advice_counts.unplayable += 1u; return; }
    advice_counts.ways += 1u;
    if (!advice_replay(test, context)) return;
    for (uint32_t index = 0u; index < way->count; index++) {
        const advice_step *step = &way->steps[index];
        if (!advice_run_step(test, context, step)) {
            (void)snprintf(advice_note_buf, sizeof advice_note_buf, "%s refused (%.90s) from %.90s",
                           advice_step_name(step->kind), approval_kit_reply(), way->text);
            advice_emit_finding(test, context, ADVICE_FIND_REFUSED, advice_note_buf);
            return;
        }
        if (advice_is_mutating(step->kind) && approval_kit_says(way->text)) {
            (void)snprintf(advice_note_buf, sizeof advice_note_buf, "same advice after %s: %.150s",
                           advice_step_name(step->kind), way->text);
            advice_emit_finding(test, context, ADVICE_FIND_SAME_ADVICE, advice_note_buf);
            return;
        }
    }
    advice_check_end(test, context, way);
}

void advice_check_reply(ctest_t *test, advice_context *context, const char *reply) {
    const char *cursor = reply;
    while (*cursor != '\0') {
        size_t len = strcspn(cursor, "\n");
        size_t copy = len < ADVICE_MAX_SENTENCE - 1u ? len : ADVICE_MAX_SENTENCE - 1u;
        size_t way_count = 0u;
        const char *marker;
        memcpy(advice_line_buf, cursor, copy);
        advice_line_buf[copy] = '\0';
        cursor += len + (cursor[len] == '\n' ? 1u : 0u);
        if (!advice_needs_lead_check(advice_line_buf)) continue;
        marker = advice_find_ci(advice_line_buf, " do=");
        marker = marker != NULL ? marker + 4 : advice_line_buf;
        if (!advice_leads_match(marker)) {
            advice_emit_finding(test, context, ADVICE_FIND_UNKNOWN_LEAD, marker);
            continue;
        }
        (void)advice_split_ways(marker, advice_way_pool, &way_count);
        for (size_t index = 0u; index < way_count; index++) {
            if (!advice_parse_way(advice_way_pool[index].text, advice_line_buf, &advice_curr_way)) {
                advice_emit_finding(test, context, ADVICE_FIND_UNHANDLED, advice_way_pool[index].text);
                continue;
            }
            advice_follow_one(test, context, &advice_curr_way);
        }
    }
}

static char advice_reads_buf[5][WALK_REPLY];

void advice_check_history(ctest_t *test, const char *history, uint32_t delay_s, uint8_t setup) {
    static advice_context context;
    advice_step probe = {.outcome = ADVICE_OUTCOME_NOT_ONLINE};
    memset(&context, 0, sizeof context);
    (void)snprintf(context.history, sizeof context.history, "%s", history);
    context.delay_s = delay_s;
    context.setup = setup;
    if (!advice_replay(test, &context)) return;
    advice_counts.histories += 1u;
    for (size_t index = 0u; index < 5u; index++) {
        probe.kind = ADVICE_TOOLS[index].step;
        (void)advice_run_step(test, &context, &probe);
        (void)snprintf(advice_reads_buf[index], WALK_REPLY, "%s", approval_kit_reply());
    }
    for (size_t index = 0u; index < 5u; index++) {
        context.tool = ADVICE_TOOLS[index].tool;
        advice_check_reply(test, &context, advice_reads_buf[index]);
    }
    for (size_t index = 5u; index < sizeof ADVICE_TOOLS / sizeof ADVICE_TOOLS[0]; index++) {
        bool accepted;
        context.tool = ADVICE_TOOLS[index].tool;
        probe.kind = ADVICE_TOOLS[index].step;
        if (!advice_replay(test, &context)) return;
        accepted = advice_run_step(test, &context, &probe);
        if (context.tool == POSTING_TOOL_RESOLVE && accepted) continue;
        (void)snprintf(advice_reply_snap, sizeof advice_reply_snap, "%s", approval_kit_reply());
        advice_check_reply(test, &context, advice_reply_snap);
    }
}
