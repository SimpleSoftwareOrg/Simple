#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/rawfile/src/rawfile_internal.h"

static rawfile_walk_state walk_to(rawfile_reader *reader, uint64_t end) {
    rawfile_walk_state walk = {reader->file, &reader->args, &reader->opened, end, reader->start, reader->place.group,
                               reader->window_at, reader->window_bytes, 0};
    return walk;
}

static void keep_walk(rawfile_reader *reader, const rawfile_walk_state *walk) {
    reader->start = walk->start;
    reader->window_at = walk->window_at;
    reader->window_bytes = walk->window_bytes;
}

static void keep_place(rawfile_reader *reader, const rawfile_walk_state *walk) {
    const unsigned char *commit = rawfile_walk_bytes(walk) - RAWFILE_COMMIT_BYTES;
    reader->place = (rawfile_place){walk->start - RAWFILE_COMMIT_BYTES, walk->number, core_load_le32(commit)};
}

rawfile_rc rawfile_reader_open(rawfile_reader *reader, rawfile *file, const rawfile_open_args *args) {
    rawfile_walk_state walk;
    rawfile_rc result;
    if (reader == NULL || file == NULL) return RAWFILE_ARG;
    memset(reader, 0, sizeof *reader);
    memset(file, 0, sizeof *file);
    if (args == NULL || args->guard == NULL || !args->read_only) return RAWFILE_ARG;
    reader->file = file;
    reader->args = *args;
    walk = walk_to(reader, 0);
    result = rawfile_open_checks(args);
    if (result != RAWFILE_OK) return result;
    result = rawfile_start(&walk);
    keep_walk(reader, &walk);
    reader->place = args->begin;
    file->synced_end = walk.start;
    file->open = result == RAWFILE_OK;
    return result;
}

static rawfile_rc next_checks(const rawfile_reader *reader, uint64_t end) {
    if (reader->file == NULL || !reader->file->open) return RAWFILE_CLOSED;
    return end < reader->window_at + reader->window_bytes ? RAWFILE_PLACE : RAWFILE_OK;
}

rawfile_rc rawfile_reader_next(rawfile_reader *reader, uint64_t end, bool *found) {
    rawfile_walk_state walk;
    rawfile_rc result;
    if (reader == NULL || found == NULL) return RAWFILE_ARG;
    *found = false;
    result = next_checks(reader, end);
    if (result != RAWFILE_OK) return result;
    walk = walk_to(reader, end);
    result = rawfile_walk_step(&walk, found);
    if (result != RAWFILE_OK) *found = false;
    if (*found) keep_place(reader, &walk);
    keep_walk(reader, &walk);
    if (result == RAWFILE_CORRUPT || result == RAWFILE_REFUSED) rawfile_close(reader->file);
    return result;
}
