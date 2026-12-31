#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobcopy/src/blobcopy_internal.h"

static bool kfs_valid(ports_kfs_t store) {
    const ports_kfs_ops_t *ops = store.ops;
    if (ops == NULL || ops->read_all == NULL || ops->read_at == NULL || ops->truncate == NULL) return false;
    if (ops->replace == NULL || ops->append_sync == NULL || ops->list == NULL) return false;
    return ops->remove != NULL && ops->free_bytes != NULL;
}

static bool lists_valid(const blobcopy_config *config) {
    if (config->lists == NULL || config->list_count == 0u || config->list_count > BLOBCOPY_LISTS) return false;
    for (uint32_t index = 0; index < config->list_count; index++) {
        if (config->lists[index] == 0u) return false;
        for (uint32_t earlier = 0; earlier < index; earlier++) {
            if (config->lists[earlier] == config->lists[index]) return false;
        }
    }
    return true;
}

static bool list_in_config(const blobcopy_config *config, uint32_t list) {
    for (uint32_t index = 0; index < config->list_count; index++) {
        if (config->lists[index] == list) return true;
    }
    return false;
}

static bool row_valid(const blobcopy_config *config, const blobcopy_row *row) {
    if (row->folder >= config->folder_count || !list_in_config(config, row->list)) return false;
    if (row->digest_at > LISTFRAME_EVENT_BYTES - LISTFRAME_DIGEST_BYTES) return false;
    return row->bytes_at == BLOBCOPY_NO_SIZE || row->bytes_at <= LISTFRAME_EVENT_BYTES - BLOBCOPY_SIZE_BYTES;
}

static bool rows_valid(const blobcopy_config *config) {
    if (config->rows == NULL || config->row_count == 0u || config->row_count > BLOBCOPY_ROWS) return false;
    for (uint32_t index = 0; index < config->row_count; index++) {
        if (!row_valid(config, &config->rows[index])) return false;
    }
    return true;
}

static bool folders_valid(const blobcopy_config *config) {
    if (config->folders == NULL || config->folder_count == 0u || config->folder_count > BLOBCOPY_FOLDERS) return false;
    for (uint32_t index = 0; index < config->folder_count; index++) {
        if (!kfs_valid(config->folders[index])) return false;
    }
    return kfs_valid(config->parts);
}

static bool config_valid(const blobcopy_config *config) {
    if (config == NULL || config->ops == NULL || config->ops->send == NULL || config->ops->tell == NULL || config->room == NULL) return false;
    if (config->room_bytes < BLOBCOPY_WINDOW_BYTES || config->room_bytes > BLOBCOPY_ROOM_MOST) return false;
    return lists_valid(config) && folders_valid(config) && rows_valid(config);
}

blobcopy_list *blobcopy_list_mut(blobcopy *copy, uint32_t list) {
    if (copy == NULL || list == 0u) return NULL;
    for (uint32_t index = 0; index < copy->config.list_count; index++) {
        if (copy->lists[index].list == list) return &copy->lists[index];
    }
    return NULL;
}

const blobcopy_list *blobcopy_list_of(const blobcopy *copy, uint32_t list) {
    if (copy == NULL || list == 0u) return NULL;
    for (uint32_t index = 0; index < copy->config.list_count; index++) {
        if (copy->lists[index].list == list) return &copy->lists[index];
    }
    return NULL;
}

void blobcopy_tell_once(blobcopy *copy, blobcopy_file *file, blobcopy_says what) {
    const uint32_t bit = (uint32_t)what;
    if ((file->told & bit) != 0u) return;
    file->told |= bit;
    copy->config.ops->tell(copy->config.context, what, file);
}

void blobcopy_end_transfers_of(blobcopy *copy, uint32_t list) {
    for (uint32_t index = 0; index < BLOBCOPY_AT_ONCE; index++) {
        if (copy->transfers[index].runs && copy->transfers[index].list == list) {
            copy->transfers[index].runs = false;
        }
    }
}

bool blobcopy_init(blobcopy *copy, const blobcopy_config *config) {
    if (copy == NULL) return false;
    memset(copy, 0, sizeof *copy);
    if (!config_valid(config)) return false;
    copy->config = *config;
    copy->config.rows = NULL;
    copy->config.folders = NULL;
    copy->config.lists = NULL;
    memcpy(copy->rows, config->rows, config->row_count * sizeof(blobcopy_row));
    memcpy(copy->folders, config->folders, config->folder_count * sizeof(ports_kfs_t));
    for (uint32_t index = 0; index < config->list_count; index++) {
        copy->lists[index].list = config->lists[index];
        copy->lists[index].source = BLOBCOPY_NOBODY;
    }
    return true;
}

static void reset_list_file(blobcopy *copy, blobcopy_file *file, uint32_t machine) {
    bool there = false;
    file->told = 0u;
    file->next_ms = 0u;
    if (machine != BLOBCOPY_HERE) {
        file->state = BLOBCOPY_WAITS;
        return;
    }
    if (blobcopy_there(copy, file->folder, file->digest, &there) && there) {
        file->state = BLOBCOPY_FREE;
        return;
    }
    file->state = BLOBCOPY_MISSING;
    blobcopy_tell_once(copy, file, BLOBCOPY_SAYS_MISSING);
}

bool blobcopy_source(blobcopy *copy, uint32_t list, uint32_t machine) {
    blobcopy_list *row = blobcopy_list_mut(copy, list);
    if (row == NULL) return false;
    if (machine > LISTFRAME_MACHINES && machine != BLOBCOPY_NOBODY) return false;
    if (row->source == machine) return true;
    row->source = machine;
    blobcopy_end_transfers_of(copy, list);
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        blobcopy_file *file = &copy->files[index];
        if (file->state != BLOBCOPY_FREE && file->list == list) reset_list_file(copy, file, machine);
    }
    return true;
}

void blobcopy_frame(blobcopy *copy, uint32_t machine, const listframe *frame) {
    if (copy == NULL || frame == NULL) return;
    if (frame->kind == LISTFRAME_ASK) blobcopy_queue_ask(copy, machine, &frame->body.ask);
    if (frame->kind == LISTFRAME_PART) blobcopy_take(copy, machine, frame);
}

static void set_clocks(blobcopy *copy, uint64_t now_ms) {
    for (uint32_t index = 0; index < BLOBCOPY_OPEN; index++) {
        blobcopy_file *file = &copy->files[index];
        uint64_t wait_ms;
        if (file->state == BLOBCOPY_FREE || file->next_ms != UINT64_MAX) continue;
        wait_ms = file->state == BLOBCOPY_GONE ? BLOBCOPY_GONE_MS : BLOBCOPY_PAUSE_MS;
        file->next_ms = now_ms <= UINT64_MAX - wait_ms ? now_ms + wait_ms : UINT64_MAX - 1u;
    }
}

uint32_t blobcopy_turn(blobcopy *copy, uint64_t now_ms, uint32_t frames) {
    uint32_t left = frames;
    if (copy == NULL) return 0u;
    set_clocks(copy, now_ms);
    blobcopy_answer_asks(copy, &left);
    blobcopy_again(copy, now_ms);
    blobcopy_begin(copy, now_ms);
    blobcopy_send_asks(copy, now_ms, &left);
    return frames - left;
}
