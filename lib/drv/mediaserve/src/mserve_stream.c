#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"

static const media_type TYPES[] = {
    [UPLOAD_TYPE_UNKNOWN] = MEDIA_TYPE_UNKNOWN, [UPLOAD_TYPE_JPEG] = MEDIA_TYPE_JPEG, [UPLOAD_TYPE_PNG] = MEDIA_TYPE_PNG,
    [UPLOAD_TYPE_WEBP] = MEDIA_TYPE_WEBP,       [UPLOAD_TYPE_MP4] = MEDIA_TYPE_MP4,   [UPLOAD_TYPE_WEBM] = MEDIA_TYPE_WEBM,
    [UPLOAD_TYPE_QUICKTIME] = MEDIA_TYPE_QUICKTIME};

static media_type type_of(const upload_serve *serve) {
    if (serve->store == UPLOAD_STORE_EXPORTS) return MEDIA_TYPE_MARKDOWN;
    return serve->type < sizeof TYPES / sizeof TYPES[0] ? TYPES[serve->type] : MEDIA_TYPE_UNKNOWN;
}

void mserve_stream_end(mserve *driver, uint32_t index, mbook_end end) {
    mserve_stream *stream = &driver->slots[index].stream;
    if (!stream->held) return;
    stream->held = false;
    mbook_permit_finish(&driver->permits, stream->permit, end);
}

static uint64_t part_size(const upload_serve *serve, uint64_t part) {
    uint64_t before = part * UPLOAD_PART_BYTES;
    uint64_t rest = serve->bytes - before;
    return rest < UPLOAD_PART_BYTES ? rest : UPLOAD_PART_BYTES;
}

static bool load(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    const mbook_permit *permit = &driver->permits.rows[slot->stream.permit];
    const media_store *store = permit->serve.store == UPLOAD_STORE_EXPORTS ? driver->config.exports : driver->config.media;
    uint64_t part = slot->stream.next / UPLOAD_PART_BYTES;
    uint64_t skip = slot->stream.next % UPLOAD_PART_BYTES;
    uint64_t take;
    size_t got = 0;
    if (!media_part_read(store, permit->parts[part].hash, &slot->window, &got)) return false;
    if (got != part_size(&permit->serve, part)) return false;
    take = got - skip < slot->stream.left ? got - skip : slot->stream.left;
    slot->body = slot->window.bytes + skip;
    slot->body_len = take;
    slot->stream.next += take;
    slot->stream.left -= take;
    return true;
}

bool mserve_stream_next(mserve *driver, uint32_t index) {
    const mserve_stream *stream = &driver->slots[index].stream;
    if (!mbook_permit_live(&driver->permits, stream->permit, stream->grant)) return false;
    if (load(driver, index)) return true;
    mserve_stream_end(driver, index, MBOOK_END_MISSING);
    return false;
}

static void past_end(mserve *driver, uint32_t index, uint64_t total) {
    media_answer answer = {.kind = MEDIA_ANSWER_ERROR, .status = MEDIA_STATUS_PAST_END, .closing = true, .total = total};
    mserve_stream_end(driver, index, MBOOK_END_PART);
    mserve_answer(driver, index, &answer);
}

static void begin(mserve *driver, uint32_t index, const media_span *span) {
    mserve_slot *slot = &driver->slots[index];
    const mbook_permit *permit = &driver->permits.rows[slot->stream.permit];
    const upload_serve *serve = &permit->serve;
    media_answer answer = {.kind = MEDIA_ANSWER_MEDIA, .status = MEDIA_STATUS_OK, .closing = true, .original = permit->original,
                           .number = slot->request.path.number, .body_bytes = span->bytes, .type = type_of(serve)};
    if (span->reach == MEDIA_REACH_PART) {
        answer.status = MEDIA_STATUS_PART;
        answer.first = span->first;
        answer.total = serve->bytes;
    }
    if (load(driver, index)) {
        mserve_answer(driver, index, &answer);
        return;
    }
    slot->stream.left = 0;
    mserve_stream_end(driver, index, MBOOK_END_MISSING);
    mserve_refuse(driver, index, MEDIA_STATUS_NOT_FOUND);
}

void mserve_stream_file(mserve *driver, uint32_t index, uint32_t permit) {
    mserve_slot *slot = &driver->slots[index];
    const upload_serve *serve = &driver->permits.rows[permit].serve;
    media_range none = {.form = MEDIA_RANGE_NONE};
    media_range range = serve->store == UPLOAD_STORE_EXPORTS ? none : slot->request.range;
    media_span span = media_range_apply(range, serve->bytes);
    mbook_permit_begin(&driver->permits, permit);
    slot->stream = (mserve_stream){.permit = permit, .held = true, .whole = span.reach == MEDIA_REACH_WHOLE,
                                   .grant = serve->conn, .next = span.first, .left = span.bytes};
    if (span.reach == MEDIA_REACH_PAST) {
        slot->stream.left = 0;
        past_end(driver, index, serve->bytes);
        return;
    }
    begin(driver, index, &span);
}
