#include "systems/posting/system/walks/tests/posting_advice_kit.h"

#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"

enum {
    ADVICE_KNOWN_CAP = 128,
    ADVICE_PAIR_DELAY_S = 5
};

static advice_stats advice_counts;
static const advice_known_row *advice_known_rows;
static size_t advice_known_len;
static size_t advice_known_hits[ADVICE_KNOWN_CAP];
static advice_report_fn advice_reporter;

void advice_stats_reset(void) {
    memset(&advice_counts, 0, sizeof advice_counts);
}

const advice_stats *advice_stats_get(void) {
    return &advice_counts;
}

void advice_bump_ways(void) {
    advice_counts.ways += 1u;
}

void advice_bump_calls(void) {
    advice_counts.calls += 1u;
}

void advice_bump_unplayable(void) {
    advice_counts.unplayable += 1u;
}

void advice_bump_histories(void) {
    advice_counts.histories += 1u;
}

void advice_clear_known_hits(void) {
    memset(advice_known_hits, 0, sizeof advice_known_hits);
}

size_t advice_known_hit_count(size_t index) {
    return index < advice_known_len ? advice_known_hits[index] : 0u;
}

void advice_set_reporter(advice_report_fn reporter) {
    advice_reporter = reporter;
}

void advice_set_known_table(const advice_known_row *rows, size_t count) {
    advice_known_rows = rows;
    advice_known_len = count <= ADVICE_KNOWN_CAP ? count : ADVICE_KNOWN_CAP;
    memset(advice_known_hits, 0, sizeof advice_known_hits);
}

static bool advice_row_matches(const advice_known_row *row, const advice_context *context,
                               uint8_t kind, const char *detail) {
    if (row->kind != kind || row->setup != context->setup) {
        return false;
    }
    if (row->delay_s != context->delay_s || row->tool != context->tool) {
        return false;
    }
    if (strcmp(row->history, context->history) != 0) {
        return false;
    }
    return row->needle == NULL || strstr(detail, row->needle) != NULL;
}

static bool advice_match_known(const advice_context *context, uint8_t kind, const char *detail) {
    for (size_t index = 0u; index < advice_known_len; index++) {
        if (!advice_row_matches(&advice_known_rows[index], context, kind, detail)) {
            continue;
        }
        advice_known_hits[index] += 1u;
        return true;
    }
    return false;
}

static const char *advice_next_or(const char *cursor) {
    const char *semi = strstr(cursor, "; or ");
    const char *comma = strstr(cursor, ", or ");
    const char *cond = strstr(cursor, "; if ");
    const char *best = semi;
    if (comma != NULL && (best == NULL || comma < best)) {
        best = comma;
    }
    if (cond != NULL && (best == NULL || cond < best)) {
        best = cond;
    }
    return best;
}

static size_t advice_clip_way(const char *cursor, const char *split, char *out) {
    size_t len = split == NULL ? strlen(cursor) : (size_t)(split - cursor);
    if (len >= ADVICE_MAX_WAY) {
        len = ADVICE_MAX_WAY - 1u;
    }
    memcpy(out, cursor, len);
    out[len] = '\0';
    return len;
}

bool advice_split_ways(const char *sentence, advice_way *ways, size_t *out_count) {
    const char *cursor = sentence;
    size_t count = 0u;
    while (*cursor != '\0' && count < ADVICE_MAX_WAYS) {
        const char *split = advice_next_or(cursor);
        memset(&ways[count], 0, sizeof ways[count]);
        (void)advice_clip_way(cursor, split, ways[count].text);
        count += 1u;
        if (split == NULL) {
            break;
        }
        cursor = split + 5u;
    }
    *out_count = count;
    return count > 0u;
}

void advice_emit_finding(ctest_t *test, const advice_context *context, uint8_t kind, const char *detail) {
    advice_counts.findings += 1u;
    if (advice_match_known(context, kind, detail)) {
        advice_counts.known_hits += 1u;
        return;
    }
    advice_counts.unexpected += 1u;
    if (advice_reporter != NULL) {
        advice_reporter(test, context, kind, detail);
        return;
    }
    (void)fprintf(stderr, "ADVICE[%u] hist='%s' delay=%u setup=%u tool=%u: %.220s\n",
                  (unsigned)kind, context->history, (unsigned)context->delay_s,
                  (unsigned)context->setup, (unsigned)context->tool, detail);
    posting_kit_true(test, false, __LINE__);
}

static char advice_fol_reply[WALK_REPLY];
static char advice_fol_row[ADVICE_MAX_SENTENCE];
static char advice_fol_line[ADVICE_MAX_SENTENCE];
static advice_way advice_fol_ways[ADVICE_MAX_WAYS];
static advice_way advice_fol_parsed;
static advice_context advice_fol_ctx;

static const char *const ADVICE_FOLLOWED_LEADS[] = {
    "Publish it there first. To post it after all, ",
    "To post it after all, ",
    "To send it as a new post, ",
    "To use it after all, ",
    "To use it again, "
};

static bool advice_is_followed_lead(const char *line, const char *post_hex, const char **out_start) {
    const char *hit = strstr(line, " do=");
    if (hit != NULL) {
        if (post_hex[0] != '\0' && strstr(line, post_hex) == NULL) {
            return false;
        }
        *out_start = hit + 4;
        return true;
    }
    for (size_t index = 0u; index < sizeof ADVICE_FOLLOWED_LEADS / sizeof ADVICE_FOLLOWED_LEADS[0]; index++) {
        hit = strstr(line, ADVICE_FOLLOWED_LEADS[index]);
        if (hit != NULL) {
            *out_start = index == 0u ? hit : hit + strlen(ADVICE_FOLLOWED_LEADS[index]);
            return true;
        }
    }
    return false;
}

static void advice_trim_followed_end(const char *src, char *dst, size_t cap) {
    static const char *const ENDS[] = {
        " channel=", " channel_name=", " date=", " proposed=", " post_id=",
        " title=", " severity=", " as_things_stand", " written=", " online=", " hash="
    };
    size_t len = strcspn(src, ".\n");
    for (size_t index = 0u; index < sizeof ENDS / sizeof ENDS[0]; index++) {
        const char *hit = strstr(src, ENDS[index]);
        if (hit != NULL && (size_t)(hit - src) < len) {
            len = (size_t)(hit - src);
        }
    }
    if (len >= cap) {
        len = cap - 1u;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void advice_play_followed_one(ctest_t *test, advice_context *context,
                                     const char *line, const char *way_text) {
    if (!advice_parse_way(way_text, line, &advice_fol_parsed)) {
        return;
    }
    if (advice_fol_parsed.unplayable != 0u) {
        advice_bump_unplayable();
        return;
    }
    if (!advice_replay(test, context)) {
        return;
    }
    advice_bump_ways();
    advice_run_followed_way(test, context, &advice_fol_parsed);
}

static void advice_check_followed_line(ctest_t *test, advice_context *context,
                                       const char *line, const char *post_hex) {
    const char *start = NULL;
    size_t count = 0u;
    if (!advice_is_followed_lead(line, post_hex, &start)) {
        return;
    }
    advice_trim_followed_end(start, advice_fol_line, sizeof advice_fol_line);
    (void)advice_split_ways(advice_fol_line, advice_fol_ways, &count);
    for (size_t index = 0u; index < count; index++) {
        advice_play_followed_one(test, context, line, advice_fol_ways[index].text);
    }
}

static void advice_check_followed_reply(ctest_t *test, advice_context *context,
                                        const char *reply, const char *post_hex) {
    const char *cursor = reply;
    while (*cursor != '\0') {
        size_t len = strcspn(cursor, "\n");
        size_t copy = len < ADVICE_MAX_SENTENCE - 1u ? len : ADVICE_MAX_SENTENCE - 1u;
        memcpy(advice_fol_row, cursor, copy);
        advice_fol_row[copy] = '\0';
        cursor += len + (cursor[len] == '\n' ? 1u : 0u);
        advice_check_followed_line(test, context, advice_fol_row, post_hex);
    }
}

static void advice_probe_followed(ctest_t *test, const char *post_hex) {
    static const uint16_t TOOLS[] = {POSTING_TOOL_SHOW, POSTING_TOOL_WAITING, POSTING_TOOL_ALERTS, POSTING_TOOL_SCHEDULE};
    static const uint8_t STEPS[] = {ADVICE_STEP_SHOW, ADVICE_STEP_WAITING, ADVICE_STEP_ALERTS, ADVICE_STEP_SCHEDULE};
    for (size_t index = 0u; index < 4u; index++) {
        advice_step probe = {.kind = STEPS[index]};
        advice_fol_ctx.tool = TOOLS[index];
        if (index == 3u && !advice_replay(test, &advice_fol_ctx)) {
            return;
        }
        (void)advice_run_step(test, &advice_fol_ctx, &probe);
        (void)snprintf(advice_fol_reply, sizeof advice_fol_reply, "%s", approval_kit_reply());
        advice_check_followed_reply(test, &advice_fol_ctx, advice_fol_reply, post_hex);
    }
}

void advice_check_followed_history(ctest_t *test, const char *history, uint32_t delay_s) {
    char post_hex[WALK_HEX];
    memset(&advice_fol_ctx, 0, sizeof advice_fol_ctx);
    (void)snprintf(advice_fol_ctx.history, sizeof advice_fol_ctx.history, "%s", history);
    advice_fol_ctx.delay_s = delay_s;
    if (!advice_replay(test, &advice_fol_ctx)) {
        return;
    }
    walk_name_post(post_hex);
    advice_bump_histories();
    advice_probe_followed(test, post_hex);
}

void advice_check_followed_slice(ctest_t *test, const char *start, const char *firsts, const char *seconds) {
    char history[ADVICE_MAX_HISTORY];
    for (const char *first = firsts; *first != '\0'; first++) {
        (void)snprintf(history, sizeof history, "%s%c", start, *first);
        advice_check_followed_history(test, history, 0u);
        for (const char *second = seconds; *second != '\0'; second++) {
            (void)snprintf(history, sizeof history, "%s%c%c", start, *first, *second);
            advice_check_followed_history(test, history, 0u);
            advice_check_followed_history(test, history, ADVICE_PAIR_DELAY_S);
        }
    }
}

void advice_check_followed_stories(ctest_t *test, const char *const *stories, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        advice_check_followed_history(test, stories[index], 0u);
        advice_check_followed_history(test, stories[index], ADVICE_PAIR_DELAY_S);
    }
}

void advice_check_pair_slice(ctest_t *test, const char *start, const char *firsts, const char *seconds) {
    char history[ADVICE_MAX_HISTORY];
    for (const char *first = firsts; *first != '\0'; first++) {
        (void)snprintf(history, sizeof history, "%s%c", start, *first);
        advice_check_core_history(test, history, 0u);
        for (const char *second = seconds; *second != '\0'; second++) {
            (void)snprintf(history, sizeof history, "%s%c%c", start, *first, *second);
            advice_check_core_history(test, history, 0u);
            advice_check_core_history(test, history, ADVICE_PAIR_DELAY_S);
        }
    }
}

void advice_check_stories(ctest_t *test, const char *const *stories, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        advice_check_core_history(test, stories[index], 0u);
        advice_check_core_history(test, stories[index], ADVICE_PAIR_DELAY_S);
    }
}
