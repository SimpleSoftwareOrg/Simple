#include <string.h>

#include "lib/ds/shrun/src/shrun_internal.h"
#include "lib/fmt/sha256/sha256.h"

treerows_mode shrun_mode_of(uint8_t raw) {
    if (raw == TREEROWS_PLAIN) return TREEROWS_PLAIN;
    if (raw == TREEROWS_EXECUTABLE) return TREEROWS_EXECUTABLE;
    if (raw == TREEROWS_LINK) return TREEROWS_LINK;
    if (raw == TREEROWS_REPOSITORY) return TREEROWS_REPOSITORY;
    return TREEROWS_GONE;
}

static bool same_digest(const uint8_t left[TREEROWS_DIGEST_BYTES], const uint8_t right[TREEROWS_DIGEST_BYTES]) {
    return memcmp(left, right, TREEROWS_DIGEST_BYTES) == 0;
}

static bool hash_bytes(shrun *run, core_str_t bytes, uint8_t digest[TREEROWS_DIGEST_BYTES]) {
    shrun_spend(run, bytes.len);
    return sha256_of(bytes.len == 0 ? "" : bytes.ptr, bytes.len, digest) || shrun_other(run);
}

static size_t find_made(const shrun *run, const uint8_t digest[TREEROWS_DIGEST_BYTES]) {
    for (size_t index = 0; index < run->made_count; index++) {
        if (same_digest(run->made[index].digest, digest)) return index;
    }
    return run->made_count;
}

static bool digest_used_by_other(const shrun *run, core_str_t path, const uint8_t digest[TREEROWS_DIGEST_BYTES]) {
    for (uint32_t index = 0; index < run->overlay.count; index++) {
        const treerows_row *row = &run->overlay.rows[index];
        core_str_t name = {run->overlay.paths + row->path_at, row->path_length};
        if (row->mode == TREEROWS_GONE || core_str_eq(name, path)) continue;
        if (same_digest(row->content, digest)) return true;
    }
    return false;
}

static bool can_reuse_last(const shrun *run, core_str_t path, const uint8_t digest[TREEROWS_DIGEST_BYTES]) {
    const shrun_made *last = NULL;
    if (run->made_count == 0) return false;
    last = &run->made[run->made_count - 1u];
    if (!same_digest(last->digest, digest)) return false;
    if (last->content.ptr + last->content.len != run->contents + run->made_bytes) return false;
    return !digest_used_by_other(run, path, digest);
}

static bool overlaps(core_str_t left, core_str_t right) {
    if (left.len == 0 || right.len == 0) return false;
    return !(left.ptr + left.len <= right.ptr || right.ptr + right.len <= left.ptr);
}

static bool set_row(shrun *run, core_str_t path, const treerows_row *row) {
    treerows_answer answer = treerows_set(&run->overlay, path, row);
    if (answer == TREEROWS_FULL) return shrun_stop(run, "more than 512 files");
    if (answer != TREEROWS_SET) return shrun_other(run);
    return true;
}

static void drop_old_made(shrun *run, core_str_t path, core_str_t content, const uint8_t digest[TREEROWS_DIGEST_BYTES]) {
    if (run->defer_drop) return;
    const treerows_row *old = shrun_overlay_row(&run->overlay, path);
    if (old == NULL || old->mode == TREEROWS_GONE || same_digest(old->content, digest)) return;
    if (!can_reuse_last(run, path, old->content)) return;
    if (overlaps(content, run->made[run->made_count - 1u].content)) return;
    run->made_bytes -= run->made[run->made_count - 1u].content.len;
    run->made_count--;
}

static bool store_made(shrun *run, core_str_t path, core_str_t content, const uint8_t digest[TREEROWS_DIGEST_BYTES]) {
    drop_old_made(run, path, content, digest);
    if (content.len == 0 || find_made(run, digest) < run->made_count) return true;
    if (run->made_count >= SHRUN_CHANGES * 2u || content.len > SHRUN_MADE - run->made_bytes) return shrun_other(run);
    memmove(run->contents + run->made_bytes, content.ptr, content.len);
    shrun_spend(run, content.len);
    run->made[run->made_count].content = (core_str_t){run->contents + run->made_bytes, content.len};
    memcpy(run->made[run->made_count].digest, digest, TREEROWS_DIGEST_BYTES);
    run->made_bytes += content.len;
    run->made_count++;
    return true;
}

bool shrun_change_file(shrun *run, core_str_t path, treerows_mode mode, core_str_t content) {
    uint8_t digest[TREEROWS_DIGEST_BYTES];
    treerows_row row = {.size = content.len};
    if (run->note_count != 0) return shrun_stop_behind(run);
    if (!hash_bytes(run, content, digest)) return false;
    if (!store_made(run, path, content, digest)) return false;
    row.mode = mode & UINT8_MAX;
    memcpy(row.content, digest, TREEROWS_DIGEST_BYTES);
    return set_row(run, path, &row);
}

static bool append_in_place(shrun *run, core_str_t path, treerows_mode mode, core_str_t added) {
    shrun_made *last = &run->made[run->made_count - 1u];
    treerows_row row = {0};
    memcpy(run->contents + run->made_bytes, added.ptr, added.len);
    last->content.len += added.len;
    run->made_bytes += added.len;
    shrun_spend(run, added.len);
    if (!hash_bytes(run, last->content, last->digest)) return false;
    row.size = last->content.len;
    row.mode = mode & UINT8_MAX;
    memcpy(row.content, last->digest, TREEROWS_DIGEST_BYTES);
    return set_row(run, path, &row);
}

static bool finish_row(shrun *run, core_str_t path, treerows_mode mode, const uint8_t digest[TREEROWS_DIGEST_BYTES]) {
    treerows_row row = {.size = run->made[run->made_count - 1u].content.len};
    row.mode = mode & UINT8_MAX;
    memcpy(row.content, digest, TREEROWS_DIGEST_BYTES);
    return set_row(run, path, &row);
}

static bool copy_combined(shrun *run, core_str_t old_bytes, core_str_t added, uint8_t digest[TREEROWS_DIGEST_BYTES]) {
    size_t start = run->made_bytes;
    core_str_t whole = {run->contents + start, old_bytes.len + added.len};
    if (old_bytes.len > SHRUN_MADE - start || added.len > SHRUN_MADE - start - old_bytes.len) return shrun_other(run);
    if (run->made_count >= SHRUN_CHANGES * 2u) return shrun_other(run);
    if (old_bytes.len != 0) memmove(run->contents + start, old_bytes.ptr, old_bytes.len);
    memcpy(run->contents + start + old_bytes.len, added.ptr, added.len);
    shrun_spend(run, whole.len);
    if (!hash_bytes(run, whole, digest)) return false;
    run->made[run->made_count].content = whole;
    memcpy(run->made[run->made_count].digest, digest, TREEROWS_DIGEST_BYTES);
    run->made_bytes = start + whole.len;
    run->made_count++;
    return true;
}

static bool append_copy(shrun *run, core_str_t path, treerows_mode mode, core_str_t added) {
    treerows_entry entry = {0};
    core_str_t old_bytes = {0};
    uint8_t digest[TREEROWS_DIGEST_BYTES];
    if (!shrun_tree_look(run, path, &entry) || entry.row == NULL) return shrun_other(run);
    if (!shrun_tree_bytes(run, entry.row, &old_bytes)) return shrun_other(run);
    if (!copy_combined(run, old_bytes, added, digest)) return false;
    return finish_row(run, path, mode, digest);
}

bool shrun_change_append(shrun *run, core_str_t path, treerows_mode mode, core_str_t added) {
    treerows_entry entry = {0};
    if (run->note_count != 0) return shrun_stop_behind(run);
    if (added.len == 0) return true;
    if (!shrun_tree_look(run, path, &entry) || entry.row == NULL) return shrun_other(run);
    if (entry.row->size == 0) return shrun_change_file(run, path, mode, added);
    if (can_reuse_last(run, path, entry.row->content) && added.len <= SHRUN_MADE - run->made_bytes) {
        return append_in_place(run, path, mode, added);
    }
    return append_copy(run, path, mode, added);
}

bool shrun_change_close_capture(shrun *run, const shrun_capture *capture) {
    core_str_t path = core_str_from_cstr(capture->path);
    core_str_t text = {capture->length == 0 ? NULL : run->pool + capture->from, capture->length};
    treerows_entry entry = {0};
    if (!shrun_tree_look(run, path, &entry) || entry.row == NULL) return shrun_other(run);
    if (capture->append) return shrun_change_append(run, path, shrun_mode_of(entry.row->mode), text);
    return shrun_change_file(run, path, shrun_mode_of(entry.row->mode), text);
}

bool shrun_change_gone(shrun *run, core_str_t path, treerows_mode mode) {
    treerows_row row = {.mode = TREEROWS_GONE};
    (void)mode;
    if (run->note_count != 0) return shrun_stop_behind(run);
    return set_row(run, path, &row);
}

static bool save_note_bytes(shrun *run, core_str_t text, core_str_t *out) {
    if (text.len > SHRUN_MADE - run->made_bytes) return shrun_other(run);
    if (text.len != 0) memcpy(run->contents + run->made_bytes, text.ptr, text.len);
    *out = (core_str_t){text.len == 0 ? NULL : run->contents + run->made_bytes, text.len};
    run->made_bytes += text.len;
    return true;
}

static bool take_note(shrun *run, core_str_t content, core_str_t word) {
    if (content.len > SHRUN_NOTE_LIMIT || run->note_count >= SHRUN_NOTES) return shrun_other(run);
    if (run->last_word.len == 0 && !save_note_bytes(run, word, &run->last_word)) return false;
    if (!save_note_bytes(run, content, &run->notes[run->note_count])) return false;
    run->note_count++;
    return true;
}

void shrun_change_drop_unused(shrun *run) {
    while (run->made_count != 0) {
        const shrun_made *last = &run->made[run->made_count - 1u];
        if (last->content.ptr + last->content.len != run->contents + run->made_bytes) return;
        if (digest_used_by_other(run, (core_str_t){0}, last->digest)) return;
        run->made_bytes -= last->content.len;
        run->made_count--;
    }
}

bool shrun_change_take(shrun *run, const shrun_change *change, core_str_t word) {
    if (change->kind == SHRUN_FOLDER) return shrun_tree_add_folder(run, change->path);
    if (change->kind == SHRUN_NOTE) return take_note(run, change->content, word);
    if (shrun_tree_open_has(run, change->path)) return shrun_other(run);
    if (change->kind == SHRUN_GONE) return shrun_change_gone(run, change->path, change->mode);
    if (shrun_tree_emptied(run, change->path)) return shrun_other(run);
    if (change->kind == SHRUN_FILE) return shrun_change_file(run, change->path, change->mode, change->content);
    return shrun_other(run);
}

static bool differs(const shrun *run, const treerows_row *row) {
    core_str_t path = {run->overlay.paths + row->path_at, row->path_length};
    treerows_entry entry = {0};
    bool found = run->call.tree->find(run->call.tree->context, path, &entry);
    if (row->mode == TREEROWS_GONE) return found && entry.row != NULL;
    if (!found || entry.row == NULL) return true;
    if (entry.row->mode != row->mode || entry.row->size != row->size) return true;
    return !same_digest(entry.row->content, row->content);
}

size_t shrun_change_count(const shrun *run) {
    size_t count = run->note_count;
    if (run->answer != SHRUN_DONE) return 0;
    for (uint32_t index = 0; index < run->overlay.count; index++) {
        count += differs(run, &run->overlay.rows[index]) ? 1u : 0u;
    }
    return count;
}

static bool fill_row_change(const shrun *run, const treerows_row *row, shrun_change *change) {
    core_str_t path = {run->overlay.paths + row->path_at, row->path_length};
    core_str_t content = {0};
    size_t found = 0;
    if (row->mode == TREEROWS_GONE) {
        *change = (shrun_change){.kind = SHRUN_GONE, .mode = TREEROWS_GONE, .path = path};
        return true;
    }
    if (row->size != 0) {
        found = find_made(run, row->content);
        if (found < run->made_count) content = run->made[found].content;
        else if (!run->call.tree->bytes(run->call.tree->context, row, &content)) return false;
    }
    *change = (shrun_change){.kind = SHRUN_FILE, .mode = shrun_mode_of(row->mode), .path = path, .content = content};
    return true;
}

bool shrun_change_at(const shrun *run, size_t index, shrun_change *change) {
    size_t seen = 0;
    if (run->answer != SHRUN_DONE) return false;
    for (uint32_t spot = 0; spot < run->overlay.count; spot++) {
        const treerows_row *row = &run->overlay.rows[spot];
        if (!differs(run, row)) continue;
        if (seen == index) return fill_row_change(run, row, change);
        seen++;
    }
    if (index - seen < run->note_count) {
        *change = (shrun_change){.kind = SHRUN_NOTE, .content = run->notes[index - seen]};
        return true;
    }
    return false;
}

bool shrun_tree_caller_step(const shrun *run, core_str_t folder, size_t skip_len, treerows_entry *entry) {
    treerows_cursor cursor = {0};
    size_t skip_off = folder.len + (folder.len != 0 ? 1u : 0u);
    if (skip_len != 0) {
        memcpy(cursor.last, folder.ptr + skip_off, skip_len);
        cursor.length = skip_len;
    }
    return run->call.tree->list(run->call.tree->context, folder, &cursor, entry);
}

bool shrun_tree_next_overlay(const shrun *run, core_str_t folder, const treerows_cursor *from, treerows_entry *entry) {
    treerows_cursor cursor = *from;
    return treerows_list(&run->view, folder, &cursor, entry);
}

bool shrun_tree_next_caller(shrun *run, core_str_t folder, const treerows_cursor *from, treerows_entry *entry) {
    treerows_cursor cursor = *from;
    while (run->call.tree->list(run->call.tree->context, folder, &cursor, entry)) {
        bool visible = false;
        if (!shrun_tree_caller_visible(run, folder, *entry, &visible)) return false;
        if (visible) return true;
        shrun_spend(run, SHRUN_STEP);
    }
    return false;
}
