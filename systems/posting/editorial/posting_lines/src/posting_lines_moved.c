#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

uint64_t posting_lines_stream_from_hash(const uint8_t hash[IO_HASH_BYTES]) {
    uint64_t stream = 0;
    memcpy(&stream, hash, sizeof stream);
    return stream == 0 ? 1u : stream;
}

void posting_lines_put_blob_ref(posting_view_buf *buf, const char *label, const uint8_t hash[IO_HASH_BYTES],
                                uint32_t bytes) {
    posting_view_buf_cstr(buf, label);
    posting_view_buf_cstr(buf, ": ");
    posting_view_buf_hex(buf, hash, IO_HASH_BYTES);
    posting_view_buf_cstr(buf, " bytes=");
    posting_view_buf_u64(buf, bytes);
}

bool posting_lines_has_looks(const posting_content_channel *channel) {
    if (channel->has_desc == 0u || channel->desc.mode != EDITORIAL_MODE_API) return false;
    if (channel->desc.outcome_class != EDITORIAL_CLASS_LISTING) return false;
    return channel->desc.service >= 1u && channel->desc.service <= EDITORIAL_SERVICES_MAX;
}

bool posting_lines_is_moved_line(ev_bytes tail, size_t start, size_t len) {
    return len > POSTING_LINES_PERIOD_APPROVED_BYTES && tail.bytes[start + POSTING_LINES_PERIOD_VERDICT_AT] == '1';
}

uint64_t posting_lines_messages_age_s(int64_t now_us, uint32_t waiting_count, int64_t oldest_received_utc) {
    int64_t now_s;
    if (waiting_count == 0 || now_us == INT64_MIN || oldest_received_utc == INT64_MIN) return 0;
    now_s = now_us / CORE_MICROS_PER_SECOND;
    if (now_s < oldest_received_utc) return 0;
    return (uint64_t)now_s - (uint64_t)oldest_received_utc;
}

void posting_lines_put_messages(posting_view_buf *buf, int64_t now_us, uint32_t waiting_count,
                                int64_t oldest_received_utc) {
    posting_view_buf_cstr(buf, "messages count=");
    posting_view_buf_u64(buf, waiting_count);
    posting_view_buf_cstr(buf, " oldest_age_s=");
    posting_view_buf_u64(buf, posting_lines_messages_age_s(now_us, waiting_count, oldest_received_utc));
    if (waiting_count == 0) {
        posting_view_buf_cstr(buf, " action=none\n");
        return;
    }
    posting_view_buf_cstr(buf, " action=inbox_waiting\n");
}

void posting_lines_put_address(posting_view_buf *buf, core_str_t url) {
    if (url.len == 0u || url.ptr == NULL) return;
    posting_view_buf_cstr(buf, " address=");
    posting_view_buf_plain(buf, url.ptr, url.len);
}

size_t posting_lines_image_name_bytes(uint32_t image_count) {
    size_t count = image_count <= EDITORIAL_IMAGES_MAX ? image_count : EDITORIAL_IMAGES_MAX;
    return count * EDITORIAL_IMAGE_NAME_BYTES;
}
