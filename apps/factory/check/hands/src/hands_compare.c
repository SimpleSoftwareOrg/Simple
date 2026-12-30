#include "apps/factory/check/hands/hands.h"

#include <string.h>

typedef struct hands_diff_ctx {
    const hands_list *old_list;
    const hands_list *new_list;
    FILE *out;
    hands_compare_counts counts;
    bool pair_diff;
} hands_diff_ctx;

typedef struct hands_span_pair {
    const hands_block *old_block;
    const char *label;
    const hands_span *old_spans;
    const hands_span *new_spans;
    uint32_t old_count;
    uint32_t new_count;
} hands_span_pair;

typedef struct hands_edge_note {
    const hands_block *old_block;
    const hands_list *list;
    const char *label;
    const char *verb;
    uint32_t place;
    hands_span span;
} hands_edge_note;

static bool show_more(hands_diff_ctx *ctx) {
    ctx->pair_diff = true;
    ctx->counts.lines++;
    return ctx->counts.lines <= HANDS_DIFF_LIMIT;
}

static void put_escaped(FILE *out, const hands_list *list, hands_span span, bool escape_space) {
    (void)hands_write_escaped(out, hands_span_ptr(list, span), span.len, escape_space);
}

static void say_head(const hands_diff_ctx *ctx, const hands_list *list, hands_span program) {
    (void)fputs("program ", ctx->out);
    put_escaped(ctx->out, list, program, true);
}

static void say_simple(hands_diff_ctx *ctx, const hands_list *list, const hands_block *block, const char *note) {
    if (!show_more(ctx)) return;
    say_head(ctx, list, block->program);
    (void)fprintf(ctx->out, ": %s, first asked for by event %llu\n", note, (unsigned long long)block->seq);
}

static void say_refused_now(hands_diff_ctx *ctx, const hands_block *old_block, const hands_block *new_block) {
    if (!show_more(ctx)) return;
    say_head(ctx, ctx->old_list, old_block->program);
    (void)fprintf(ctx->out, ": refused now (%s), first asked for by event %llu\n",
                  hands_reason_text(new_block->reason), (unsigned long long)old_block->seq);
}

static void say_refusal_changed(hands_diff_ctx *ctx, const hands_block *old_block, const hands_block *new_block) {
    if (!show_more(ctx)) return;
    say_head(ctx, ctx->old_list, old_block->program);
    (void)fprintf(ctx->out, ": refusal changed from %s to %s, first asked for by event %llu\n",
                  hands_reason_text(old_block->reason),
                  hands_reason_text(new_block->reason), (unsigned long long)old_block->seq);
}

static void say_span_change(hands_diff_ctx *ctx, const hands_span_pair *pair, uint32_t index) {
    if (!show_more(ctx)) return;
    say_head(ctx, ctx->old_list, pair->old_block->program);
    (void)fprintf(ctx->out, ", %s %u: \"", pair->label, index + 1u);
    put_escaped(ctx->out, ctx->old_list, pair->old_spans[index], false);
    (void)fputs("\" became \"", ctx->out);
    put_escaped(ctx->out, ctx->new_list, pair->new_spans[index], false);
    (void)fprintf(ctx->out, "\", first asked for by event %llu\n", (unsigned long long)pair->old_block->seq);
}

static void say_span_edge(hands_diff_ctx *ctx, const hands_edge_note *note) {
    if (!show_more(ctx)) return;
    say_head(ctx, ctx->old_list, note->old_block->program);
    (void)fprintf(ctx->out, ", %s %u: %s \"", note->label, note->place, note->verb);
    put_escaped(ctx->out, note->list, note->span, false);
    (void)fprintf(ctx->out, "\", first asked for by event %llu\n", (unsigned long long)note->old_block->seq);
}

static void compare_spans(hands_diff_ctx *ctx, const hands_span_pair *pair) {
    uint32_t shared = pair->old_count < pair->new_count ? pair->old_count : pair->new_count;
    for (uint32_t index = 0u; index < shared; index++) {
        if (!hands_span_equal(ctx->old_list, pair->old_spans[index], ctx->new_list, pair->new_spans[index])) {
            say_span_change(ctx, pair, index);
            return;
        }
    }
    if (pair->new_count > pair->old_count) {
        const hands_edge_note note = {pair->old_block, ctx->new_list, pair->label, "added",
                                      pair->old_count + 1u, pair->new_spans[pair->old_count]};
        say_span_edge(ctx, &note);
    } else if (pair->old_count > pair->new_count) {
        const hands_edge_note note = {pair->old_block, ctx->old_list, pair->label, "removed",
                                      pair->new_count + 1u, pair->old_spans[pair->new_count]};
        say_span_edge(ctx, &note);
    }
}

static void say_cred_change(hands_diff_ctx *ctx, const hands_block *old_block, const hands_block *new_block) {
    if (old_block->credential == new_block->credential || !show_more(ctx)) return;
    say_head(ctx, ctx->old_list, old_block->program);
    (void)fprintf(ctx->out, ": credential %s became %s, first asked for by event %llu\n",
                  old_block->credential ? "yes" : "no", new_block->credential ? "yes" : "no",
                  (unsigned long long)old_block->seq);
}

static void say_not_compared(hands_diff_ctx *ctx, const hands_block *block) {
    ctx->counts.not_compared++;
    if (!show_more(ctx)) return;
    say_head(ctx, ctx->old_list, block->program);
    (void)fputs(" (set ", ctx->out);
    put_escaped(ctx->out, ctx->old_list, block->set_name, true);
    (void)fprintf(ctx->out, "): not compared (unknown program), first asked for by event %llu\n",
                  (unsigned long long)block->seq);
}

static void say_env_digest_diff(hands_diff_ctx *ctx, const hands_block *old_block, const hands_block *new_block,
                                uint32_t index) {
    hands_span old_d = old_block->env_digests[index];
    hands_span new_d = new_block->env_digests[index];
    if (hands_span_equal(ctx->old_list, old_d, ctx->new_list, new_d)) return;
    if (!show_more(ctx)) return;
    say_head(ctx, ctx->old_list, old_block->program);
    (void)fprintf(ctx->out, ", environment %u digest: \"", index + 1u);
    if (old_d.len == HANDS_DIGEST_HEX) put_escaped(ctx->out, ctx->old_list, old_d, false);
    else (void)fputs("not compared", ctx->out);
    (void)fputs("\" became \"", ctx->out);
    if (new_d.len == HANDS_DIGEST_HEX) put_escaped(ctx->out, ctx->new_list, new_d, false);
    else (void)fputs("not compared", ctx->out);
    (void)fprintf(ctx->out, "\", first asked for by event %llu\n", (unsigned long long)old_block->seq);
}

typedef struct hands_limit_diff {
    const char *label;
    uint64_t old_val;
    uint64_t new_val;
} hands_limit_diff;

static void say_limit_diff(hands_diff_ctx *ctx, const hands_block *old_block, const hands_limit_diff *diff) {
    if (diff->old_val == diff->new_val || !show_more(ctx)) return;
    say_head(ctx, ctx->old_list, old_block->program);
    (void)fprintf(ctx->out, ", limit %s: %llu became %llu, first asked for by event %llu\n", diff->label,
                  (unsigned long long)diff->old_val, (unsigned long long)diff->new_val,
                  (unsigned long long)old_block->seq);
}

static void compare_limits(hands_diff_ctx *ctx, const hands_block *old_block, const hands_block *new_block) {
    const hands_limit_diff diffs[] = {
        {"memory", old_block->mem_default_bytes, new_block->mem_default_bytes},
        {"cpu", old_block->cpu_default_ms, new_block->cpu_default_ms},
        {"nproc", old_block->nproc_limit, new_block->nproc_limit},
        {"untrusted", old_block->untrusted, new_block->untrusted}};
    for (uint32_t index = 0u; index < sizeof diffs / sizeof diffs[0]; index++) say_limit_diff(ctx, old_block, &diffs[index]);
}

static void compare_accepted(hands_diff_ctx *ctx, const hands_block *old_block, const hands_block *new_block) {
    const hands_span_pair arg_pair = {old_block, "argument", old_block->args, new_block->args,
                                      old_block->arg_count, new_block->arg_count};
    const hands_span_pair env_pair = {old_block, "environment", old_block->envs, new_block->envs,
                                      old_block->env_count, new_block->env_count};
    uint32_t shared_env = old_block->env_count < new_block->env_count ? old_block->env_count : new_block->env_count;
    compare_spans(ctx, &arg_pair);
    compare_spans(ctx, &env_pair);
    for (uint32_t index = 0u; index < shared_env; index++) {
        if (hands_span_equal(ctx->old_list, old_block->envs[index], ctx->new_list, new_block->envs[index])) {
            say_env_digest_diff(ctx, old_block, new_block, index);
        }
    }
    say_cred_change(ctx, old_block, new_block);
    compare_limits(ctx, old_block, new_block);
}

static void compare_pair(hands_diff_ctx *ctx, const hands_block *old_block, const hands_block *new_block) {
    bool old_ok = old_block->reason == HANDS_OK;
    bool new_ok = new_block->reason == HANDS_OK;
    ctx->pair_diff = false;
    if (old_block->reason == HANDS_UNKNOWN_PROGRAM && new_block->reason == HANDS_UNKNOWN_PROGRAM) {
        say_not_compared(ctx, old_block);
        return;
    }
    if (old_ok && new_ok) {
        compare_accepted(ctx, old_block, new_block);
    } else if (old_ok) {
        say_refused_now(ctx, old_block, new_block);
    } else if (new_ok) {
        say_simple(ctx, ctx->old_list, old_block, "taken now");
    } else if (old_block->reason != new_block->reason) {
        say_refusal_changed(ctx, old_block, new_block);
    }
    if (ctx->pair_diff) ctx->counts.different++;
    else ctx->counts.same++;
}

static uint32_t find_match(const hands_diff_ctx *ctx, const hands_block *old_block, const uint8_t *matched) {
    for (uint32_t index = 0u; index < ctx->new_list->block_count; index++) {
        if (matched[index] != 0u) continue;
        if (hands_block_same_key(ctx->old_list, old_block, ctx->new_list, &ctx->new_list->blocks[index])) {
            return index;
        }
    }
    return ctx->new_list->block_count;
}

static void compare_old_blocks(hands_diff_ctx *ctx, hands_compare_work *work) {
    for (uint32_t index = 0u; index < ctx->old_list->block_count; index++) {
        const hands_block *old_block = &ctx->old_list->blocks[index];
        uint32_t hit = find_match(ctx, old_block, work->matched);
        if (hit >= ctx->new_list->block_count) {
            ctx->counts.only_old++;
            say_simple(ctx, ctx->old_list, old_block, "only in old");
        } else {
            work->matched[hit] = 1u;
            compare_pair(ctx, old_block, &ctx->new_list->blocks[hit]);
        }
    }
}

static void report_new_only(hands_diff_ctx *ctx, const hands_compare_work *work) {
    for (uint32_t index = 0u; index < ctx->new_list->block_count; index++) {
        if (work->matched[index] == 0u) {
            ctx->counts.only_new++;
            say_simple(ctx, ctx->new_list, &ctx->new_list->blocks[index], "only in new");
        }
    }
}

uint32_t hands_compare(const hands_list *old_list, const hands_list *new_list, hands_compare_work *work, FILE *out) {
    hands_diff_ctx ctx = {.old_list = old_list, .new_list = new_list, .out = out};
    memset(work->matched, 0, new_list->block_count);
    compare_old_blocks(&ctx, work);
    report_new_only(&ctx, work);
    if (ctx.counts.lines > HANDS_DIFF_LIMIT) (void)fprintf(out, "and %u more\n", ctx.counts.lines - HANDS_DIFF_LIMIT);
    (void)fprintf(out, "same %u, different %u, only in old %u, only in new %u, not compared %u\n",
                  ctx.counts.same, ctx.counts.different, ctx.counts.only_old, ctx.counts.only_new,
                  ctx.counts.not_compared);
    return ctx.counts.different + ctx.counts.only_old + ctx.counts.only_new + ctx.counts.not_compared;
}
