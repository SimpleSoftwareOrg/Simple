#include <stdint.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

bool rawfile_place_given(const rawfile_place *place) {
    return place->offset != 0 || place->group != 0 || place->crc != 0;
}

static bool place_fits(const rawfile_walk_state *walk, const rawfile_place *place) {
    rawfile_record record;
    rawfile_commit_fields fields;
    if (!rawfile_parse(walk->args->buffer, RAWFILE_COMMIT_BYTES, place->offset, &record)) return false;
    if (record.type != RAWFILE_COMMIT || record.crc != place->crc) return false;
    fields = rawfile_commit_of(&record);
    return fields.group_number == place->group && fields.file_value == walk->file->value;
}

rawfile_rc rawfile_begin(rawfile_walk_state *walk) {
    const rawfile_open_args *args = walk->args;
    const rawfile_place *place = &args->begin;
    size_t got = 0;
    ports_kfs_err_t err;
    if (!rawfile_place_given(place)) return RAWFILE_OK;
    err = args->files.ops->read_at(args->files.ctx, args->name, (ports_kfs_window_t){place->offset, args->buffer, RAWFILE_COMMIT_BYTES}, &got);
    if (err != PORTS_KFS_OK) return rawfile_rc_of(err);
    if (got != RAWFILE_COMMIT_BYTES || !place_fits(walk, place)) return RAWFILE_PLACE;
    walk->start = place->offset + RAWFILE_COMMIT_BYTES;
    walk->number = place->group;
    walk->window_at = walk->start;
    return RAWFILE_OK;
}
