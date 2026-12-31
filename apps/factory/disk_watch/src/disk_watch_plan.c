#include "apps/factory/disk_watch/disk_watch_plan.h"

#include <limits.h>
#include <string.h>

#include "lib/base/core/narrow.h"

enum {
    DW_PLAN_GIB_SHIFT = 30
};

static uint8_t dw_plan_map_state(disk_state_t state) {
    if (state == DISK_LEAST_TIME) {
        return DISKLINE_STATE_TIME;
    }
    if (state == DISK_LEAST_UNREADABLE) {
        return DISKLINE_STATE_UNREAD;
    }
    if (state == DISK_LEAST_DEPTH) {
        return DISKLINE_STATE_DEPTH;
    }
    return DISKLINE_STATE_WHOLE;
}

static bool dw_plan_should_emit_free(const disk_watch_root_state_t *root_st, uint8_t new_state, uint64_t new_free) {
    uint64_t one_gib = 1ULL << DW_PLAN_GIB_SHIFT;
    if (!root_st->has_sent_free || new_state != root_st->last_state) {
        return true;
    }
    if (new_state != DISKLINE_STATE_WHOLE) {
        return false;
    }
    uint64_t diff = new_free >= root_st->last_free ? new_free - root_st->last_free : root_st->last_free - new_free;
    return diff >= one_gib;
}

static bool dw_plan_budget_ok(disk_watch_state_t *state, const diskline *line, size_t len) {
    if (line->kind != DISKLINE_END && (uint64_t)state->total_bytes + len > DISK_WATCH_OUT_BYTES_MAX) {
        state->byte_capped = true;
        state->all_answered = false;
        return false;
    }
    if (line->kind == DISKLINE_FOUND) {
        if (state->found_sent >= DISK_WATCH_FOUND_MAX || (uint64_t)state->found_bytes + len > DISK_WATCH_FOUND_BYTES_MAX) {
            state->found_stopped = true;
            return false;
        }
    }
    return true;
}

static void dw_plan_record_line(disk_watch_state_t *state, diskline_kind kind, uint32_t len) {
    state->total_bytes += len;
    if (kind == DISKLINE_FOUND) {
        state->found_sent++;
        state->found_bytes += len;
        state->folders_sent++;
    } else if (kind == DISKLINE_SIZE || kind == DISKLINE_GONE) {
        state->folders_sent++;
    }
}

static bool dw_plan_emit(disk_watch_state_t *state, const diskline *line) {
    core_buf_t buf;
    if (!core_buf_init(&buf, state->line_buf, sizeof state->line_buf) || !diskline_write(&buf, line)) {
        state->io_failed = true;
        return false;
    }
    size_t len = core_buf_len(&buf);
    if (!dw_plan_budget_ok(state, line, len)) {
        return false;
    }
    if (!state->ops->write_all(state->ctx, state->line_buf, len)) {
        state->io_failed = true;
        return false;
    }
    dw_plan_record_line(state, line->kind, core_at_most_u32(len, sizeof state->line_buf));
    return true;
}

static void dw_plan_init_free(const disk_watch_root_t *root, uint8_t ridx, uint8_t new_state, diskline *line) {
    memset(line, 0, sizeof *line);
    line->kind = DISKLINE_FREE;
    line->root = ridx;
    line->state = new_state;
    line->floor_bytes = root->floor_bytes;
    if (root->path_len <= DISKLINE_PATH_MAX) {
        line->path_len = root->path_len;
        memcpy(line->path, root->path, root->path_len);
    }
}

static void dw_plan_emit_free(disk_watch_state_t *state, uint8_t ridx, uint8_t new_state, const disk_watch_root_info_t *info) {
    disk_watch_root_state_t *root_st = &state->roots[ridx];
    diskline line;
    dw_plan_init_free(&state->args->roots[ridx], ridx, new_state, &line);
    line.free_bytes = new_state == DISKLINE_STATE_WHOLE ? info->free_bytes : 0u;
    line.size_bytes = new_state == DISKLINE_STATE_WHOLE ? info->size_bytes : 0u;
    if (dw_plan_emit(state, &line)) {
        root_st->has_sent_free = true;
        root_st->last_state = new_state;
        root_st->last_free = line.free_bytes;
        root_st->last_size = line.size_bytes;
    }
}

static void dw_plan_update_first(disk_watch_root_state_t *root_st, const disk_watch_root_info_t *info, bool *valid) {
    if (*valid && root_st->has_first && info->dev != root_st->first_dev) {
        *valid = false;
    }
    if (*valid && !root_st->has_first) {
        root_st->has_first = true;
        root_st->first_dev = info->dev;
        root_st->first_ino = info->ino;
    }
}

static void dw_plan_check_root(disk_watch_state_t *state, uint8_t ridx, bool allow_delta) {
    disk_watch_root_info_t info;
    disk_watch_root_state_t *root_st = &state->roots[ridx];
    memset(&info, 0, sizeof info);
    bool ok_stat = state->ops->root_stat(state->ctx, &state->args->roots[ridx], &info);
    bool valid = ok_stat && info.readable && info.size_bytes > 0u && info.free_bytes <= info.size_bytes;
    dw_plan_update_first(root_st, &info, &valid);
    uint8_t new_state = valid ? DISKLINE_STATE_WHOLE : DISKLINE_STATE_UNREAD;
    root_st->readable = valid;
    bool state_changed = !root_st->has_sent_free || new_state != root_st->last_state;
    if ((allow_delta && dw_plan_should_emit_free(root_st, new_state, info.free_bytes)) || (!valid && state_changed)) {
        dw_plan_emit_free(state, ridx, new_state, &info);
    }
}

static void dw_plan_look(disk_watch_state_t *state, uint64_t now_ms) {
    state->last_look_ms = now_ms;
    if (!state->ops->check_out(state->ctx)) {
        state->io_failed = true;
        return;
    }
    for (uint8_t idx = 0u; (uint32_t)idx < state->args->root_count; idx++) {
        dw_plan_check_root(state, idx, true);
        if (state->io_failed || state->byte_capped) {
            return;
        }
    }
}

static bool dw_plan_is_other_root(const disk_watch_state_t *state, uint8_t ridx, uint64_t dev, uint64_t ino) {
    for (uint32_t idx = 0u; idx < state->args->root_count; idx++) {
        if (idx == (uint32_t)ridx) {
            continue;
        }
        const disk_watch_root_state_t *other = &state->roots[idx];
        if (other->has_first && other->first_dev == dev && other->first_ino == ino) {
            return true;
        }
    }
    return false;
}

static bool dw_plan_is_not_ours(const disk_watch_state_t *state, uint8_t ridx, const disk_watch_entry_t *entry) {
    return disk_watch_is_left_out(state->args, ridx, entry->name, entry->name_len) ||
           dw_plan_is_other_root(state, ridx, entry->dev, entry->ino);
}

static void dw_plan_fill_name(disk_watch_state_t *state, uint8_t ridx, const disk_watch_entry_t *entry, diskline *line) {
    if (disk_watch_is_hidden(state->args, ridx, entry->name, entry->name_len)) {
        line->hidden = 1u;
        line->cut = 0u;
        line->name_len = 0u;
        return;
    }
    size_t copy_len = entry->name_len > DISKLINE_NAME_MAX ? DISKLINE_NAME_MAX : entry->name_len;
    line->hidden = 0u;
    line->cut = entry->name_len > DISKLINE_NAME_MAX ? 1u : 0u;
    line->name_len = copy_len & UINT8_MAX;
    memcpy(line->name, entry->name, copy_len);
}

static bool dw_plan_found_cb(void *cb_ctx, const disk_watch_entry_t *entry) {
    disk_watch_state_t *state = cb_ctx;
    uint8_t ridx = state->active_root;
    const disk_watch_root_t *root = &state->args->roots[ridx];
    diskline line;
    if (state->io_failed || state->byte_capped || state->found_stopped) {
        return false;
    }
    if (dw_plan_is_not_ours(state, ridx, entry)) {
        return true;
    }
    memset(&line, 0, sizeof line);
    line.kind = DISKLINE_FOUND;
    line.root = ridx;
    line.number = disk_watch_fnv1a(root->path, root->path_len, entry->name, entry->name_len);
    dw_plan_fill_name(state, ridx, entry, &line);
    return dw_plan_emit(state, &line);
}

static const disk_watch_entry_ops_t dw_plan_found_ops = {.handle = dw_plan_found_cb};

static void dw_plan_run_found(disk_watch_state_t *state) {
    for (uint8_t ridx = 0u; (uint32_t)ridx < state->args->root_count; ridx++) {
        if (state->io_failed || state->byte_capped || state->found_stopped) {
            return;
        }
        if (state->args->roots[ridx].depth != 1u || !state->roots[ridx].readable) {
            continue;
        }
        state->active_root = ridx;
        disk_watch_list_req_t req = {&state->args->roots[ridx], state->roots[ridx].first_dev, &dw_plan_found_ops, state};
        if (!state->ops->list_folders(state->ctx, &req)) {
            dw_plan_check_root(state, ridx, false);
        }
    }
}

static bool dw_plan_find_cb(void *cb_ctx, const disk_watch_entry_t *entry) {
    disk_watch_state_t *state = cb_ctx;
    uint8_t ridx = state->active_root;
    const disk_watch_root_t *root = &state->args->roots[ridx];
    if (dw_plan_is_not_ours(state, ridx, entry)) {
        return true;
    }
    uint64_t hash = disk_watch_fnv1a(root->path, root->path_len, entry->name, entry->name_len);
    if (hash != state->match_number || entry->name_len > DISK_WATCH_DIR_NAME_MAX) {
        return true;
    }
    memcpy(state->match_name, entry->name, entry->name_len);
    state->match_name[entry->name_len] = '\0';
    state->match_len = entry->name_len;
    state->match_found = true;
    return false;
}

static bool dw_plan_tick(disk_watch_state_t *state) {
    uint64_t now = state->ops->now_ms(state->ctx);
    if (now >= state->last_look_ms + DISK_WATCH_LOOK_MS) {
        dw_plan_look(state, now);
    }
    if (now >= state->max_end_ms) {
        state->life_ended = true;
        return false;
    }
    if (state->io_failed || state->byte_capped) {
        return false;
    }
    if (state->has_active_root && !state->roots[state->active_root].readable) {
        state->active_root_bad = true;
        return false;
    }
    return true;
}

static void dw_plan_emit_gone(disk_watch_state_t *state, uint8_t ridx, uint64_t number) {
    diskline line;
    memset(&line, 0, sizeof line);
    line.kind = DISKLINE_GONE;
    line.root = ridx;
    line.number = number;
    if (!dw_plan_emit(state, &line)) state->all_answered = false;
}

static void dw_plan_emit_size(disk_watch_state_t *state, uint8_t ridx, const disk_result_t *res, uint64_t took_ms) {
    diskline line;
    disk_watch_entry_t entry = {state->match_name, state->match_len, 0u, 0u};
    memset(&line, 0, sizeof line);
    line.kind = DISKLINE_SIZE;
    line.root = ridx;
    line.state = dw_plan_map_state(res->state);
    line.number = state->match_number;
    line.bytes = res->bytes;
    line.rebuild = res->rebuild;
    line.entries = res->entries;
    line.newest_us = res->newest_us;
    line.took_ms = took_ms > UINT32_MAX ? UINT32_MAX : (took_ms & UINT32_MAX);
    dw_plan_fill_name(state, ridx, &entry, &line);
    if (!dw_plan_emit(state, &line)) state->all_answered = false;
}

static bool dw_plan_measure_valid(const disk_watch_state_t *state, uint8_t ridx, bool ran, bool cut_by_life) {
    if (!ran || state->active_root_bad || !state->roots[ridx].readable) {
        return false;
    }
    return !cut_by_life && !state->life_ended;
}

static const disk_watch_entry_ops_t dw_plan_find_ops = {.handle = dw_plan_find_cb};
static const disk_watch_tick_ops_t dw_plan_tick_ops = {.on_tick = dw_plan_tick};

static uint64_t dw_plan_run_measure(disk_watch_state_t *state, const disk_watch_item_t *item, uint64_t budget_ms, disk_result_t *res) {
    disk_watch_measure_req_t req = {
        &state->args->roots[item->root], state->roots[item->root].first_dev,
        state->match_name, state->match_len, budget_ms, &dw_plan_tick_ops, state,
    };
    state->has_active_root = true;
    state->active_root_bad = false;
    state->life_ended = false;
    state->active_pressure_high = disk_watch_hold_pressure_for(item);
    uint64_t begin_ms = state->ops->now_ms(state->ctx);
    bool ran = budget_ms > 0u && state->ops->measure_folder(state->ctx, &req, res);
    uint64_t end_ms = state->ops->now_ms(state->ctx);
    state->has_active_root = false;
    state->active_pressure_high = 0u;
    if (!ran) {
        return UINT64_MAX;
    }
    return end_ms >= begin_ms ? end_ms - begin_ms : 0u;
}

static void dw_plan_measure_match(disk_watch_state_t *state, const disk_watch_item_t *item, uint64_t now) {
    uint64_t life_left = state->max_end_ms > now ? state->max_end_ms - now : 0u;
    uint64_t item_ms = (uint64_t)item->limit_sec * DISK_WATCH_MS_PER_SEC;
    bool clamped = item_ms > life_left;
    disk_result_t res = {.state = DISK_LEAST_UNREADABLE};
    uint64_t took_ms = dw_plan_run_measure(state, item, clamped ? life_left : item_ms, &res);
    if (state->io_failed || state->byte_capped) {
        return;
    }
    dw_plan_check_root(state, item->root, false);
    if (!dw_plan_measure_valid(state, item->root, took_ms != UINT64_MAX, clamped && res.state == DISK_LEAST_TIME)) {
        state->all_answered = false;
        return;
    }
    dw_plan_emit_size(state, item->root, &res, took_ms);
}

static bool dw_plan_lookup_item(disk_watch_state_t *state, const disk_watch_item_t *item) {
    state->active_root = item->root;
    state->match_number = item->number;
    state->match_found = false;
    const disk_watch_root_t *root = &state->args->roots[item->root];
    disk_watch_list_req_t req = {root, state->roots[item->root].first_dev, &dw_plan_find_ops, state};
    bool listed = state->ops->list_folders(state->ctx, &req);
    if (!listed && !state->match_found) {
        dw_plan_check_root(state, item->root, false);
        state->all_answered = false;
        return false;
    }
    if (!state->match_found) {
        dw_plan_emit_gone(state, item->root, item->number);
        return false;
    }
    return true;
}

static bool dw_plan_prepare_item(disk_watch_state_t *state, const disk_watch_item_t *item, uint64_t *now_out) {
    uint64_t now = state->ops->now_ms(state->ctx);
    *now_out = now;
    if (now >= state->max_end_ms) {
        state->life_ended = true;
        state->all_answered = false;
        return false;
    }
    if (now >= state->last_look_ms + DISK_WATCH_LOOK_MS) {
        dw_plan_look(state, now);
    }
    if (state->io_failed || state->byte_capped) {
        return false;
    }
    if (!state->roots[item->root].readable) {
        state->all_answered = false;
        return false;
    }
    return true;
}

static void dw_plan_handle_item(disk_watch_state_t *state, const disk_watch_item_t *item) {
    uint64_t now = 0u;
    if (dw_plan_prepare_item(state, item, &now) && dw_plan_lookup_item(state, item)) {
        dw_plan_measure_match(state, item, now);
    }
}

static void dw_plan_wait(disk_watch_state_t *state) {
    uint64_t target = state->min_end_ms < state->max_end_ms ? state->min_end_ms : state->max_end_ms;
    while (!state->io_failed && !state->byte_capped) {
        uint64_t now = state->ops->now_ms(state->ctx);
        if (now >= target) {
            return;
        }
        uint64_t next_look = state->last_look_ms + DISK_WATCH_LOOK_MS;
        if (now >= next_look) {
            dw_plan_look(state, now);
            continue;
        }
        uint64_t wake = next_look < target ? next_look : target;
        state->ops->rest_ms(state->ctx, wake - now);
    }
}

static int32_t dw_plan_finish(disk_watch_state_t *state) {
    diskline line;
    if (state->io_failed) {
        return DISK_WATCH_EXIT_IO;
    }
    memset(&line, 0, sizeof line);
    line.kind = DISKLINE_END;
    line.root = core_at_most_u8(state->args->root_count - 1u, DISK_WATCH_ROOT_MAX - 1u);
    line.folders = state->folders_sent;
    line.done = state->all_answered && !state->byte_capped && !state->found_stopped ? 1u : 0u;
    return dw_plan_emit(state, &line) ? DISK_WATCH_EXIT_OK : DISK_WATCH_EXIT_IO;
}

static void dw_plan_init_state(disk_watch_state_t *state, const disk_watch_args_t *args, const disk_watch_ops_t *ops, void *ctx) {
    memset(state, 0, sizeof *state);
    state->args = args;
    state->ops = ops;
    state->ctx = ctx;
    state->all_answered = true;
    state->start_ms = ops->now_ms(ctx);
    state->last_look_ms = state->start_ms;
    state->min_end_ms = state->start_ms + (uint64_t)args->seconds * DISK_WATCH_MS_PER_SEC;
    state->max_end_ms = state->start_ms + DISK_WATCH_LIFE_MS;
}

int32_t disk_watch_run_held(const disk_watch_cfg_t *cfg, disk_watch_state_t *state) {
    if (cfg == NULL || cfg->args == NULL || cfg->ops == NULL || state == NULL) {
        return DISK_WATCH_EXIT_USAGE;
    }
    dw_plan_init_state(state, cfg->args, cfg->ops, cfg->ctx);
    state->pressure_fn = cfg->pressure;
    dw_plan_look(state, state->start_ms);
    if (!state->io_failed && !state->byte_capped) {
        dw_plan_run_found(state);
    }
    disk_watch_hold_run_items(state, dw_plan_look, dw_plan_handle_item);
    dw_plan_wait(state);
    return dw_plan_finish(state);
}

int32_t disk_watch_run(const disk_watch_args_t *args, const disk_watch_ops_t *ops, void *ctx, disk_watch_state_t *state) {
    disk_watch_cfg_t cfg = {args, ops, ctx, NULL};
    return disk_watch_run_held(&cfg, state);
}
