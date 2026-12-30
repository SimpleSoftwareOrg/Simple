#include "systems/posting/system/walks/tests/posting_advice_kit.h"

#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"

enum {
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

static const char *const ADVICE_LEADS[] = {
    "do=",
    "do: ",
    "next: ",
    "what to do:",
    "to do:",
    "nothing",
    "not ",
    "to ",
    "look ",
    "open the channel",
    "take the old post",
    "settle ",
    "wait",
    "then ",
    "after ",
    "if ",
    "approve",
    "publish ",
    "set ",
    "change ",
    "give ",
    "an owner",
    "tell the operator",
    "choose:",
    "read the post:",
    "delete ",
    "remove ",
    "correct ",
    "post it ",
    "call ",
    "for another post",
    "this ",
    "the ",
    "do nothing",
    "it ",
    "has no rhythm",
    "no free time",
    "write a new post",
    "or,",
    "or ",
    "do not call",
    "withdraw ",
    "first ",
    "see look first",
    "leave it alone",
    "and ",
    "otherwise ",
    "in a few seconds",
    "schedule ",
    "reject ",
    "simple ",
    "with this channel's",
    "show has ",
    "refused:",
    "updated.",
    "closed:",
    "hidden:",
    "online:",
    "a new version",
    "its text",
    "plan lost",
    "as things stand:",
    "cannot go out:",
    "today became a quiet day",
    "proposed: no free time is left before the start",
    "ch="
};

static const advice_unplay_row ADVICE_UNPLAYABLE[] = {
    {"posting_rule_set", "owner rule"},
    {"posting_channel_desc_set", "owner channel"},
    {"rule_set with kind=notices", "owner notices"},
    {"approve_period", "batch approval"},
    {"tell the operator", "human escalation"},
    {"give the event a ", "calendar picture"},
    {"in the calendar", "calendar action"},
    {"do not call withdraw", "negative warning"},
    {"withdraw would take", "negative warning"},
    {"nothing", "no-op or info"},
    {"leave it alone", "no-op"},
    {"no free time", "info prefix"},
    {"look at why approve", "refers to refusal"},
    {"see look first", "refers to look first"},
    {"do what it", "defers to alert"},
    {"test bot", "owner setup"},
    {"this channel cannot ", "capability note"},
    {"stays online", "info clause"},
    {"can not go out", "info clause"},
    {"this notice stays", "lasting notice"},
    {"no rule sends", "info prefix"},
    {"ask the person", "human choice"},
    {"delete the characters", "manual cleanup"},
    {"choose a text", "human choice"},
    {"not a draft", "info before show"},
    {"begun or is over", "info"},
    {"is still online", "conditional guard"},
    {"if it is", "conditional guard"},
    {"if its text", "conditional guard"},
    {"simple does not change", "info clause"},
    {"goes out as a new post", "info suffix"},
    {"replaces the old text", "info suffix"},
    {"open this address", "browser check"},
    {"refuses this post now", "refusal note"},
    {"if a post is still live", "conditional live withdraw"},
    {"if the event is", "conditional event check"},
    {"it is known that this post is online", "already online info"},
    {"this post is approved already", "already approved info"},
    {"this channel has another destination", "destination note"},
    {"this channel has no destination any more", "destination note"},
    {"the message is still on the channel", "channel message note"}
};

static const advice_verb_row ADVICE_VERBS[] = {
    {.token = "route_ids_set", .kind = ADVICE_STEP_ROUTE_IDS},
    {.token = "manual_posted", .kind = ADVICE_STEP_MANUAL_POSTED},
    {.token = "manual_skip", .kind = ADVICE_STEP_MANUAL_SKIP},
    {.token = "waiting_all", .kind = ADVICE_STEP_WAITING_ALL},
    {.token = "withdraw", .kind = ADVICE_STEP_WITHDRAW},
    {.token = "schedule", .kind = ADVICE_STEP_SCHEDULE},
    {.token = "resolve", .kind = ADVICE_STEP_RESOLVE},
    {.token = "approve", .kind = ADVICE_STEP_APPROVE},
    {.token = "compose", .kind = ADVICE_STEP_COMPOSE},
    {.token = "waiting", .kind = ADVICE_STEP_WAITING},
    {.token = "reject", .kind = ADVICE_STEP_REJECT},
    {.token = "alerts", .kind = ADVICE_STEP_ALERTS},
    {.token = "where", .kind = ADVICE_STEP_WHERE},
    {.token = "edit", .kind = ADVICE_STEP_EDIT},
    {.token = "show", .kind = ADVICE_STEP_SHOW}
};

static const char *const ADVICE_STEP_NAMES[] = {
    "none",
    "show",
    "edit",
    "approve",
    "reject",
    "withdraw",
    "schedule",
    "resolve",
    "route_ids_set",
    "compose",
    "wait",
    "hand_delete",
    "hand_correct",
    "hand_post",
    "waiting",
    "alerts",
    "where",
    "waiting_all",
    "manual_posted",
    "manual_skip",
    "publish"
};

static unsigned char advice_lower(unsigned char byte) {
    if (byte >= 'A' && byte <= 'Z') {
        byte += 32u;
        return byte;
    }
    return byte;
}

static bool advice_match_at_ci(const char *cursor, const char *needle, size_t nlen) {
    for (size_t pos = 0u; pos < nlen; pos++) {
        unsigned char left = (unsigned char)cursor[pos];
        if (left == '\0') {
            return false;
        }
        if (advice_lower(left) != advice_lower((unsigned char)needle[pos])) {
            return false;
        }
    }
    return true;
}

static const char *advice_find_ci(const char *haystack, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0u) {
        return haystack;
    }
    for (const char *cur = haystack; *cur != '\0'; cur++) {
        if (advice_match_at_ci(cur, needle, nlen)) {
            return cur;
        }
    }
    return NULL;
}

static bool advice_starts_ci(const char *text, const char *prefix) {
    return advice_match_at_ci(text, prefix, strlen(prefix));
}

const char *advice_step_name(uint8_t kind) {
    advice_case_mark();
    size_t total = sizeof ADVICE_STEP_NAMES / sizeof ADVICE_STEP_NAMES[0];
    return kind < total ? ADVICE_STEP_NAMES[kind] : "unknown";
}

bool advice_leads_match(const char *sentence) {
    advice_case_mark();
    const char *trim = sentence;
    size_t total = sizeof ADVICE_LEADS / sizeof ADVICE_LEADS[0];
    while (*trim == ' ' || *trim == '\t') {
        trim += 1;
    }
    for (size_t index = 0u; index < total; index++) {
        if (advice_starts_ci(trim, ADVICE_LEADS[index])) {
            return true;
        }
    }
    return false;
}

const char *advice_unplay_reason(const char *way_text) {
    advice_case_mark();
    size_t total = sizeof ADVICE_UNPLAYABLE / sizeof ADVICE_UNPLAYABLE[0];
    for (size_t index = 0u; index < total; index++) {
        if (advice_find_ci(way_text, ADVICE_UNPLAYABLE[index].needle) != NULL) {
            return ADVICE_UNPLAYABLE[index].reason;
        }
    }
    return NULL;
}

bool advice_needs_lead_check(const char *sentence) {
    advice_case_mark();
    if (advice_starts_ci(sentence, "do=") || advice_find_ci(sentence, " do=") != NULL) {
        return true;
    }
    if (advice_starts_ci(sentence, "do: ") || advice_starts_ci(sentence, "next: ")) {
        return true;
    }
    return advice_find_ci(sentence, " call ") != NULL;
}

static bool advice_is_word_byte(unsigned char byte) {
    if (byte >= 'a' && byte <= 'z') {
        return true;
    }
    return (byte >= '0' && byte <= '9') || byte == '_';
}

static bool advice_is_hex_byte(unsigned char byte) {
    return (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
}

static bool advice_copy_hex32(const char *found, char out[WALK_HEX]) {
    for (size_t index = 0u; index < ADVICE_HEX_LEN; index++) {
        if (!advice_is_hex_byte((unsigned char)found[index])) {
            out[0] = '\0';
            return false;
        }
        out[index] = found[index];
    }
    out[ADVICE_HEX_LEN] = '\0';
    return true;
}

static void advice_read_hex32(const char *text, char out[WALK_HEX]) {
    const char *found = strstr(text, "pub_id=");
    size_t offset = 7u;
    out[0] = '\0';
    if (found == NULL) {
        found = strstr(text, "pub ");
        offset = 4u;
    }
    if (found != NULL) {
        (void)advice_copy_hex32(found + offset, out);
    }
}

static bool advice_match_verb(const char *cursor, uint8_t *out_kind) {
    size_t total = sizeof ADVICE_VERBS / sizeof ADVICE_VERBS[0];
    for (size_t index = 0u; index < total; index++) {
        const char *tok = ADVICE_VERBS[index].token;
        size_t len = strlen(tok);
        if (strncmp(cursor, tok, len) != 0) {
            continue;
        }
        if (advice_is_word_byte((unsigned char)cursor[len])) {
            continue;
        }
        *out_kind = ADVICE_VERBS[index].kind;
        return true;
    }
    return false;
}

static void advice_fill_resolve_step(advice_way *way, advice_step *slot, const char *row_text) {
    if (strstr(way->text, "not_online") != NULL) {
        slot->outcome = ADVICE_OUTCOME_NOT_ONLINE;
    } else if (strstr(way->text, "\"online\"") != NULL || strstr(way->text, "outcome online") != NULL) {
        slot->outcome = ADVICE_OUTCOME_ONLINE;
    }
    advice_read_hex32(row_text, slot->pub_id);
    if (slot->pub_id[0] == '\0') {
        advice_read_hex32(way->text, slot->pub_id);
    }
}

static void advice_push_step(advice_way *way, uint8_t kind, const char *row_text) {
    advice_step *slot;
    if (way->count >= ADVICE_MAX_STEPS) {
        return;
    }
    slot = &way->steps[way->count];
    memset(slot, 0, sizeof *slot);
    slot->kind = kind;
    if (kind == ADVICE_STEP_RESOLVE) {
        advice_fill_resolve_step(way, slot, row_text);
    } else if (kind == ADVICE_STEP_MANUAL_POSTED || kind == ADVICE_STEP_MANUAL_SKIP) {
        advice_read_hex32(row_text, slot->pub_id);
    }
    way->count += 1u;
}

static bool advice_is_info_mention(const char *way_text, const char *pos) {
    if (strncmp(pos, "approve", 7u) == 0) {
        return advice_find_ci(way_text, "refuses this post now") != NULL ||
               advice_find_ci(way_text, "this post is approved already") != NULL;
    }
    if (strncmp(pos, "resolve", 7u) == 0) {
        return advice_find_ci(way_text, "it then names resolve") != NULL ||
               advice_find_ci(way_text, "it is known that this post is online") != NULL;
    }
    if (strncmp(pos, "withdraw", 8u) == 0) {
        return advice_find_ci(way_text, "withdraw would take") != NULL;
    }
    return false;
}

static bool advice_is_negated(const char *way_text, const char *pos) {
    const char *neg = advice_find_ci(way_text, "do not call ");
    if (neg != NULL && neg < pos && (size_t)(pos - neg) <= 16u) {
        return true;
    }
    if (advice_find_ci(way_text, "where it stands") != NULL && strncmp(pos, "where", 5u) == 0) {
        return true;
    }
    return advice_is_info_mention(way_text, pos);
}

static void advice_scan_phrases(const char *way_text, const char *row_text, advice_way *way) {
    if (advice_find_ci(way_text, "publish it there first") != NULL ||
        advice_find_ci(way_text, "publish the event in the calendar") != NULL) {
        advice_push_step(way, ADVICE_STEP_PUBLISH, row_text);
    }
    if (advice_find_ci(way_text, "wait a minute") != NULL) {
        advice_push_step(way, ADVICE_STEP_WAIT, row_text);
    }
}

static void advice_scan_hand_wait(const char *way_text, const char *row_text, advice_way *way) {
    advice_scan_phrases(way_text, row_text, way);
    if (advice_find_ci(way_text, "by hand") == NULL) {
        return;
    }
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

static bool advice_after_call_word(const char *way_text, const char *cursor) {
    if ((size_t)(cursor - way_text) < 5u) {
        return false;
    }
    return advice_lower((unsigned char)cursor[-5]) == 'c' &&
           advice_lower((unsigned char)cursor[-4]) == 'a' &&
           advice_lower((unsigned char)cursor[-3]) == 'l' &&
           advice_lower((unsigned char)cursor[-2]) == 'l' &&
           cursor[-1] == ' ';
}

static bool advice_named_tool_place(const char *way_text, const char *cursor) {
    if (cursor > way_text && cursor[-1] == '`') {
        return true;
    }
    if ((size_t)(cursor - way_text) >= 7u && strncmp(cursor - 7, "action=", 7u) == 0) {
        return true;
    }
    return advice_after_call_word(way_text, cursor);
}

static void advice_scan_verbs(const char *way_text, const char *row_text, advice_way *way) {
    const char *cursor = way_text;
    while (*cursor != '\0') {
        uint8_t kind = ADVICE_STEP_NONE;
        bool at_start = cursor == way_text || !advice_is_word_byte((unsigned char)cursor[-1]);
        if (at_start && advice_match_verb(cursor, &kind) &&
            (kind != ADVICE_STEP_WHERE || advice_named_tool_place(way_text, cursor)) &&
            !advice_is_negated(way_text, cursor)) {
            advice_push_step(way, kind, row_text);
        }
        cursor += 1;
    }
}

bool advice_parse_way(const char *way_text, const char *row_text, advice_way *out_way) {
    advice_case_mark();
    memset(out_way, 0, sizeof *out_way);
    (void)snprintf(out_way->text, sizeof out_way->text, "%s", way_text);
    if (advice_find_ci(out_way->text, "schedule") != NULL && strstr(out_way->text, "not needed") != NULL) {
        out_way->schedule_not_needed = 1u;
    }
    advice_scan_hand_wait(out_way->text, row_text, out_way);
    advice_scan_verbs(out_way->text, row_text, out_way);
    if (out_way->count == 0u && advice_unplay_reason(out_way->text) != NULL) {
        out_way->unplayable = 1u;
        return true;
    }
    return out_way->count > 0u;
}
