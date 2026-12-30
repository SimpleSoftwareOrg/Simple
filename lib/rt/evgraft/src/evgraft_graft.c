#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evgraft/src/evgraft_internal.h"

evgraft_rc evgraft_need(const evgraft_need_args *args, evgraft_need_bytes *need, evgraft_report *report) {
    evgraft_walk_ctx ctx;
    evgraft_rc res;
    evgraft_report_clear(report);
    if (need == NULL || args == NULL || args->foreign == NULL) {
        return evgraft_fail(report, EVGRAFT_ARG, EVGRAFT_NONE, EVGRAFT_NONE);
    }
    *need = (evgraft_need_bytes){0};
    res = evgraft_check_apps(args->apps, args->app_count, report);
    if (res == EVGRAFT_OK) res = evgraft_check_system(args->foreign, true, report);
    if (res != EVGRAFT_OK) return res;
    ctx = (evgraft_walk_ctx){.foreign = args->foreign, .apps = args->apps, .app_count = args->app_count,
                             .report = report, .need = need, .arena = NULL};
    return evgraft_count_system(&ctx, need);
}

static evgraft_rc check_buf_cap(size_t have, size_t want, evgraft_report *report) {
    if (have >= want) return EVGRAFT_OK;
    if (report != NULL) {
        report->found = have;
        report->limit = want;
    }
    return evgraft_fail(report, EVGRAFT_MEMORY, EVGRAFT_NONE, EVGRAFT_NONE);
}

static evgraft_rc buffers_hold(const evgraft_args *args, const evgraft_need_bytes *need, evgraft_report *report) {
    evgraft_rc res;
    if (need->table_bytes > 0 && (args->table_mem == NULL || !evgraft_aligned(args->table_mem))) {
        return evgraft_fail(report, EVGRAFT_ARG, EVGRAFT_NONE, EVGRAFT_NONE);
    }
    if (need->state_bytes > 0 && (args->state_mem == NULL || !evgraft_aligned(args->state_mem))) {
        return evgraft_fail(report, EVGRAFT_ARG, EVGRAFT_NONE, EVGRAFT_NONE);
    }
    res = check_buf_cap(args->table_bytes, need->table_bytes, report);
    if (res != EVGRAFT_OK) return res;
    return check_buf_cap(args->state_bytes, need->state_bytes, report);
}

static size_t scratch_size(const evgraft_need_bytes *need) {
    size_t entry_bytes = evgraft_align8((size_t)need->entry_refs * sizeof(evgraft_map_pair));
    size_t module_bytes = evgraft_align8((size_t)need->instances * sizeof(evgraft_map_pair));
    size_t catalog_bytes = evgraft_align8((size_t)need->catalogs * sizeof(evgraft_map_pair));
    return entry_bytes + module_bytes + catalog_bytes;
}

static void init_arena(evgraft_arena *arena, const evgraft_args *args, const evgraft_need_bytes *need) {
    size_t entry_bytes = evgraft_align8((size_t)need->entry_refs * sizeof(evgraft_map_pair));
    size_t module_bytes = evgraft_align8((size_t)need->instances * sizeof(evgraft_map_pair));
    size_t scratch = scratch_size(need);
    unsigned char *cursor = (unsigned char *)args->table_mem + (need->table_bytes - scratch);
    *arena = (evgraft_arena){.table = args->table_mem, .table_used = 0, .table_cap = need->table_bytes - scratch,
                             .state = args->state_mem, .state_used = 0, .state_cap = need->state_bytes,
                             .state_is_zero = args->state_is_zero};
    arena->entries = (evgraft_map){.bytes = cursor, .count = 0, .cap = need->entry_refs};
    cursor += entry_bytes;
    arena->modules = (evgraft_map){.bytes = cursor, .count = 0, .cap = need->instances};
    cursor += module_bytes;
    arena->catalogs = (evgraft_map){.bytes = cursor, .count = 0, .cap = need->catalogs};
    if (scratch > 0) memset((unsigned char *)args->table_mem + (need->table_bytes - scratch), 0, scratch);
}

static evgraft_rc run_graft_commit(evgraft_walk_ctx *ctx, ev_system *out, const evgraft_args *args,
                                   const evgraft_need_bytes *need) {
    evgraft_arena arena;
    size_t scratch = scratch_size(need);
    evgraft_rc res = buffers_hold(args, need, ctx->report);
    if (res != EVGRAFT_OK) return res;
    init_arena(&arena, args, need);
    ctx->arena = &arena;
    evgraft_commit_system(ctx, out);
    if (scratch > 0) memset((unsigned char *)args->table_mem + (need->table_bytes - scratch), 0, scratch);
    return EVGRAFT_OK;
}

evgraft_rc evgraft_graft(ev_system *out, const evgraft_args *args, evgraft_report *report) {
    evgraft_need_bytes need;
    evgraft_walk_ctx ctx;
    evgraft_rc res;
    evgraft_report_clear(report);
    if (out == NULL || args == NULL || args->foreign == NULL) {
        return evgraft_fail(report, EVGRAFT_ARG, EVGRAFT_NONE, EVGRAFT_NONE);
    }
    res = evgraft_check_apps(args->apps, args->app_count, report);
    if (res == EVGRAFT_OK) res = evgraft_check_system(args->foreign, true, report);
    if (res != EVGRAFT_OK) return res;
    ctx = (evgraft_walk_ctx){.foreign = args->foreign, .apps = args->apps, .app_count = args->app_count,
                             .report = report, .need = &need, .arena = NULL};
    res = evgraft_match_system(&ctx);
    if (res == EVGRAFT_OK) res = evgraft_count_system(&ctx, &need);
    if (res != EVGRAFT_OK) return res;
    return run_graft_commit(&ctx, out, args, &need);
}
