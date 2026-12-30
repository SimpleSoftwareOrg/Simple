#include "apps/factory/check/hands/hands_io.h"

#include <string.h>

#include "apps/factory/app/factory_places.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

typedef struct hands_walk_ctx {
    hands_list *list;
    const procd_program *rows;
    uint32_t row_count;
    const char *work_root;
    const char *set_name;
    hands_filled *filled;
    hands_block *scratch;
    proc_start_wanted *fixed;
    hands_wish *wish;
} hands_walk_ctx;

typedef struct hands_raw_run {
    uint64_t run_id;
    size_t digit_len;
    char digits[HANDS_UINT_DIGITS];
} hands_raw_run;

typedef struct hands_refuse_info {
    uint32_t saved_pool;
    uint32_t args_bytes;
    uint64_t run_id;
    const char *args;
    uint8_t reason;
} hands_refuse_info;

static bool nop_visit(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

static bool tail_fits(const proc_start_wanted *fixed, uint32_t len) {
    uint64_t tail = (uint64_t)fixed->program_bytes + fixed->cwd_bytes + fixed->cred_ref_bytes + fixed->args_bytes;
    return tail + PROC_START_WANTED_BYTES == len;
}

static bool lengths_ok(const proc_start_wanted *fixed) {
    if (fixed->program_bytes == 0u || fixed->program_bytes > PROC_PROGRAM_BYTES_MAX) return false;
    return fixed->cwd_bytes <= PROC_CWD_BYTES_MAX && fixed->cred_ref_bytes <= PROC_CRED_REF_BYTES_MAX;
}

static bool bounds_ok(const proc_start_wanted *fixed) {
    if (!lengths_ok(fixed)) return false;
    if (fixed->args_bytes > PROC_ARGS_BYTES_MAX || fixed->arg_count > PROC_ARG_COUNT_MAX) return false;
    return fixed->wall_limit_ms > 0u && fixed->wall_limit_ms <= PROC_WALL_LIMIT_MAX_MS;
}

static bool is_raw_run(const hands_raw_run *run, hands_text_view val) {
    if (run->run_id == 0u || val.len != run->digit_len) return false;
    return memcmp(val.data, run->digits, val.len) == 0;
}

static bool put_raw_one(hands_list *list, hands_block *block, hands_text_view val, bool is_run) {
    static const char token[] = "{run}";
    const char *src = is_run ? token : val.data;
    size_t src_len = is_run ? sizeof token - 1u : val.len;
    if (!hands_pool_put(list, src, src_len, &block->values[block->val_count])) return false;
    block->val_count++;
    return true;
}

static bool store_raw_vals(hands_walk_ctx *ctx, const hands_refuse_info *info) {
    hands_raw_run run = {.run_id = info->run_id};
    size_t left = info->args_bytes;
    const char *next = info->args;
    run.digit_len = hands_decimal(info->run_id, run.digits);
    while (left > 0u && ctx->scratch->val_count < HANDS_VALS_MAX) {
        const char *end = memchr(next, '\0', left);
        if (end == NULL) return true;
        hands_text_view val = {.data = next, .len = (size_t)(end - next)};
        if (!put_raw_one(ctx->list, ctx->scratch, val, is_raw_run(&run, val))) return false;
        left -= val.len + 1u;
        next = end + 1;
    }
    return true;
}

static bool store_env_one(hands_list *list, hands_block *block, uint32_t index, const char *pair) {
    size_t pair_len = strlen(pair);
    size_t name_len = 0u;
    char digest[HANDS_DIGEST_HEX];
    if (!hands_env_name(pair, pair_len, &name_len)) return false;
    if (!hands_pool_put(list, pair, name_len, &block->envs[index])) return false;
    if (hands_env_digest(pair, pair_len, name_len, digest)) {
        return hands_pool_put(list, digest, HANDS_DIGEST_HEX, &block->env_digests[index]);
    }
    block->env_digests[index] = (hands_span){0u, 0u};
    return true;
}

static bool store_accepted(hands_list *list, hands_block *block, const hands_filled *filled) {
    block->val_count = filled->val_count;
    block->arg_count = filled->arg_count;
    block->env_count = filled->env_count;
    block->mem_default_bytes = filled->mem_default_bytes;
    block->cpu_default_ms = filled->cpu_default_ms;
    block->nproc_limit = filled->nproc_limit;
    block->untrusted = filled->untrusted;
    for (uint32_t index = 0u; index < filled->val_count; index++) {
        if (!hands_pool_put(list, filled->vals[index], filled->val_lens[index], &block->values[index])) return false;
    }
    for (uint32_t index = 0u; index < filled->arg_count; index++) {
        if (!hands_pool_put(list, filled->argv[index], strlen(filled->argv[index]), &block->args[index])) return false;
    }
    for (uint32_t index = 0u; index < filled->env_count; index++) {
        if (!store_env_one(list, block, index, filled->envp[index])) return false;
    }
    return true;
}

static hands_collect_rc add_dedup(hands_list *list, hands_block *fresh, uint32_t saved_pool) {
    fresh->key_hash = hands_block_hash(list, fresh);
    for (uint32_t index = 0u; index < list->block_count; index++) {
        if (hands_block_same_dedup(list, &list->blocks[index], fresh)) {
            list->blocks[index].times++;
            list->pool_used = saved_pool;
            return HANDS_COLLECT_OK;
        }
    }
    if (list->block_count >= HANDS_BLOCKS_MAX) {
        list->pool_used = saved_pool;
        return HANDS_COLLECT_TOO_MANY;
    }
    list->blocks[list->block_count] = *fresh;
    list->block_count++;
    return HANDS_COLLECT_OK;
}

static hands_collect_rc take_refused(hands_walk_ctx *ctx, const hands_refuse_info *info) {
    ctx->scratch->reason = info->reason;
    if (info->args != NULL && info->reason != HANDS_WRONG_FORM && !store_raw_vals(ctx, info)) {
        ctx->list->pool_used = info->saved_pool;
        return HANDS_COLLECT_FULL;
    }
    return add_dedup(ctx->list, ctx->scratch, info->saved_pool);
}

static uint8_t reason_byte(hands_reason reason) {
    if (reason == HANDS_OK) return HANDS_OK;
    if (reason == HANDS_UNKNOWN_PROGRAM) return HANDS_UNKNOWN_PROGRAM;
    if (reason == HANDS_WRONG_COUNT) return HANDS_WRONG_COUNT;
    if (reason == HANDS_WRONG_VALUE) return HANDS_WRONG_VALUE;
    return HANDS_WRONG_FORM;
}

static hands_collect_rc fill_and_store(hands_walk_ctx *ctx, const procd_program *row, const hands_refuse_info *info,
                                       const hands_wish *wish) {
    hands_reason status = hands_fill_row(row, wish, ctx->filled);
    if (status != HANDS_OK) {
        hands_refuse_info refused = *info;
        refused.reason = reason_byte(status);
        return take_refused(ctx, &refused);
    }
    if (!store_accepted(ctx->list, ctx->scratch, ctx->filled)) {
        ctx->list->pool_used = info->saved_pool;
        return HANDS_COLLECT_FULL;
    }
    return add_dedup(ctx->list, ctx->scratch, info->saved_pool);
}

static hands_collect_rc take_parsed(hands_walk_ctx *ctx, uint32_t saved_pool, const char *program_name) {
    const proc_start_wanted *fixed = ctx->fixed;
    const char *cwd = program_name + fixed->program_bytes;
    const char *args = cwd + fixed->cwd_bytes + fixed->cred_ref_bytes;
    hands_refuse_info info = {saved_pool, fixed->args_bytes, fixed->run_id, args, HANDS_UNKNOWN_PROGRAM};
    const procd_program *row;
    *ctx->wish = (hands_wish){.program = program_name, .program_bytes = fixed->program_bytes,
                              .arg_count = fixed->arg_count, .args_bytes = fixed->args_bytes, .args = args,
                              .work_root = ctx->work_root, .run_id = fixed->run_id, .normalize_run = true};
    if (!hands_pool_put(ctx->list, program_name, fixed->program_bytes, &ctx->scratch->program)) {
        return HANDS_COLLECT_FULL;
    }
    if (fixed->cred_ref_bytes != 0u || !hands_path_ok(cwd, fixed->cwd_bytes)) {
        info.reason = HANDS_WRONG_VALUE;
        return take_refused(ctx, &info);
    }
    row = hands_find_program(ctx->rows, ctx->row_count, program_name, fixed->program_bytes);
    if (row == NULL) return take_refused(ctx, &info);
    return fill_and_store(ctx, row, &info, ctx->wish);
}

static hands_collect_rc take_event(hands_walk_ctx *ctx, const rawfile_record *record) {
    uint32_t saved_pool = ctx->list->pool_used;
    hands_refuse_info info = {.saved_pool = saved_pool, .reason = HANDS_WRONG_FORM};
    memset(ctx->scratch, 0, sizeof *ctx->scratch);
    ctx->scratch->seq = record->head.seq;
    ctx->scratch->times = 1u;
    if (!hands_pool_put(ctx->list, ctx->set_name, strlen(ctx->set_name), &ctx->scratch->set_name)) {
        return HANDS_COLLECT_FULL;
    }
    info.saved_pool = saved_pool;
    if (record->payload == NULL || record->head.len < PROC_START_WANTED_BYTES) return take_refused(ctx, &info);
    memcpy(ctx->fixed, record->payload, sizeof *ctx->fixed);
    if (!tail_fits(ctx->fixed, record->head.len) || !bounds_ok(ctx->fixed)) return take_refused(ctx, &info);
    return take_parsed(ctx, saved_pool, (const char *)record->payload + PROC_START_WANTED_BYTES);
}

static bool wanted_record(const rawfile_record *record) {
    if (record->type != RAWFILE_EVENT) return false;
    return record->system == FACTORY_TASK + 1u && record->head.kind == RUN_PROC_START_WANTED;
}

static hands_collect_rc walk_records(hands_walk_ctx *ctx, hands_runner *runner) {
    rawfile_rc status;
    if (!rawfile_cursor_init(&runner->cursor, runner->window, sizeof runner->window, RAWFILE_HEADER_BYTES)) {
        return HANDS_COLLECT_DAMAGED;
    }
    for (;;) {
        status = rawfile_next(&runner->file, &runner->cursor, &runner->record);
        if (status == RAWFILE_END) return HANDS_COLLECT_OK;
        if (status != RAWFILE_OK) return HANDS_COLLECT_DAMAGED;
        if (!wanted_record(&runner->record)) continue;
        hands_collect_rc took = take_event(ctx, &runner->record);
        if (took != HANDS_COLLECT_OK) return took;
    }
}

static rawfile_rc open_events(const hands_collect_args *args) {
    hands_runner *runner = args->runner;
    runner->guard.poisoned = false;
    runner->open_args = (rawfile_open_args){
        .files = args->files, .name = core_str_from_cstr("events.raw"), .guard = &runner->guard,
        .group_max = args->group_bytes, .read_only = true, .buffer = runner->open_buffer,
        .buffer_bytes = sizeof runner->open_buffer, .visit = nop_visit};
    return rawfile_open(&runner->file, &runner->open_args, &runner->opened);
}

static hands_collect_rc walk_opened(hands_walk_ctx *ctx, hands_runner *runner) {
    hands_collect_rc result;
    if (runner->opened.torn_bytes > 0u) {
        runner->unread_bytes = runner->opened.torn_bytes;
        rawfile_close(&runner->file);
        return HANDS_COLLECT_CUT;
    }
    result = walk_records(ctx, runner);
    rawfile_close(&runner->file);
    return result;
}

hands_collect_rc hands_collect(const hands_collect_args *args) {
    rawfile_rc open_rc;
    hands_walk_ctx ctx = {.list = args->list, .rows = args->rows, .row_count = args->row_count,
                          .work_root = args->work_root, .set_name = args->set_name == NULL ? "least" : args->set_name,
                          .filled = args->filled, .scratch = &args->runner->scratch_block,
                          .fixed = &args->runner->fixed, .wish = &args->runner->wish};
    args->runner->unread_bytes = 0u;
    if (!args->append) hands_list_reset(args->list);
    open_rc = open_events(args);
    if (open_rc == RAWFILE_MISSING || open_rc == RAWFILE_IO) return HANDS_COLLECT_IO;
    if (open_rc != RAWFILE_OK) return HANDS_COLLECT_DAMAGED;
    return walk_opened(&ctx, args->runner);
}
