#include "lib/fmt/tlshello/src/tlshello_internal.h"

uint32_t tlshello_read_u16(const unsigned char *ptr) {
    uint32_t high = (uint32_t)ptr[0] << 8u;
    uint32_t low = (uint32_t)ptr[1];
    return high | low;
}

uint32_t tlshello_read_u24(const unsigned char *ptr) {
    uint32_t top = (uint32_t)ptr[0] << 16u;
    uint32_t mid = (uint32_t)ptr[1] << 8u;
    uint32_t low = (uint32_t)ptr[2];
    return top | mid | low;
}

static tlshello_result tlshello_refuse_scan(tlshello_scan *scan, tlshello_why why) {
    scan->why = why;
    return TLSHELLO_REFUSED;
}

static tlshello_result tlshello_check_hs_total(tlshello_scan *scan, size_t hs_total, size_t rec_hs_end,
                                               size_t rec_end) {
    size_t needed;
    if (hs_total > TLSHELLO_RAW_MAX - TLSHELLO_REC_HEAD) {
        return tlshello_refuse_scan(scan, TLSHELLO_WHY_LONG);
    }
    if (hs_total < rec_hs_end) {
        return tlshello_refuse_scan(scan, TLSHELLO_WHY_BROKEN);
    }
    if (hs_total > rec_hs_end) {
        needed = hs_total - rec_hs_end;
        if (needed > TLSHELLO_RAW_MAX - rec_end || TLSHELLO_REC_HEAD > TLSHELLO_RAW_MAX - rec_end - needed) {
            return tlshello_refuse_scan(scan, TLSHELLO_WHY_LONG);
        }
        return TLSHELLO_MORE;
    }
    scan->used = rec_end;
    scan->hs_len = hs_total - TLSHELLO_HS_HEAD;
    return TLSHELLO_READY;
}

static tlshello_result tlshello_feed_head(const unsigned char *bytes, size_t avail_end, tlshello_scan *scan,
                                          size_t rec_end) {
    size_t pos = scan->raw_pos + TLSHELLO_REC_HEAD;
    size_t rec_hs_end = scan->hs_seen + (rec_end - pos);
    size_t hs_total;
    while (pos < avail_end && scan->head_len < TLSHELLO_HS_HEAD) {
        scan->head[scan->head_len] = bytes[pos];
        scan->head_len++;
        pos++;
    }
    if (scan->head_len >= 1u && scan->head[0] != TLSHELLO_HS_CLIENT_HELLO) {
        return tlshello_refuse_scan(scan, TLSHELLO_WHY_BROKEN);
    }
    if (scan->head_len < TLSHELLO_HS_HEAD) {
        return TLSHELLO_MORE;
    }
    hs_total = TLSHELLO_HS_HEAD + (size_t)tlshello_read_u24(scan->head + 1u);
    return tlshello_check_hs_total(scan, hs_total, rec_hs_end, rec_end);
}

static tlshello_result tlshello_check_rec_prefix(const unsigned char *bytes, size_t len, tlshello_scan *scan) {
    if (scan->raw_pos + TLSHELLO_REC_HEAD + 1u > TLSHELLO_RAW_MAX) {
        return tlshello_refuse_scan(scan, TLSHELLO_WHY_LONG);
    }
    if (scan->raw_pos >= len) {
        return TLSHELLO_MORE;
    }
    if (bytes[scan->raw_pos] != TLSHELLO_REC_TYPE_HS) {
        return tlshello_refuse_scan(scan, TLSHELLO_WHY_NOT_TLS);
    }
    if (scan->raw_pos + 1u >= len) {
        return TLSHELLO_MORE;
    }
    if (bytes[scan->raw_pos + 1u] != TLSHELLO_VER_MAJOR) {
        return tlshello_refuse_scan(scan, TLSHELLO_WHY_NOT_TLS);
    }
    return TLSHELLO_READY;
}

static tlshello_result tlshello_check_rec_head(const unsigned char *bytes, size_t len, tlshello_scan *scan,
                                               size_t *rec_end) {
    tlshello_result res = tlshello_check_rec_prefix(bytes, len, scan);
    size_t rec_len;
    if (res != TLSHELLO_READY) {
        return res;
    }
    if (scan->raw_pos + TLSHELLO_REC_HEAD > len) {
        return TLSHELLO_MORE;
    }
    rec_len = (size_t)tlshello_read_u16(bytes + scan->raw_pos + 3u);
    if (rec_len == 0u || rec_len > TLSHELLO_RAW_MAX) {
        return tlshello_refuse_scan(scan, TLSHELLO_WHY_BROKEN);
    }
    if (rec_len > TLSHELLO_RAW_MAX - scan->raw_pos - TLSHELLO_REC_HEAD) {
        return tlshello_refuse_scan(scan, TLSHELLO_WHY_LONG);
    }
    *rec_end = scan->raw_pos + TLSHELLO_REC_HEAD + rec_len;
    return TLSHELLO_READY;
}

static tlshello_result tlshello_scan_step(const unsigned char *bytes, size_t len, tlshello_scan *scan) {
    size_t rec_end = 0u;
    tlshello_result res = tlshello_check_rec_head(bytes, len, scan, &rec_end);
    if (res != TLSHELLO_READY) {
        return res;
    }
    res = tlshello_feed_head(bytes, (len < rec_end) ? len : rec_end, scan, rec_end);
    if (res == TLSHELLO_REFUSED) {
        return TLSHELLO_REFUSED;
    }
    if (len < rec_end || res == TLSHELLO_READY) {
        return (len < rec_end) ? TLSHELLO_MORE : TLSHELLO_READY;
    }
    scan->hs_seen += rec_end - (scan->raw_pos + TLSHELLO_REC_HEAD);
    scan->raw_pos = rec_end;
    return TLSHELLO_MORE;
}

tlshello_result tlshello_scan_records(const unsigned char *bytes, size_t len, tlshello_scan *scan) {
    for (;;) {
        size_t prev_pos = scan->raw_pos;
        tlshello_result res = tlshello_scan_step(bytes, len, scan);
        if (res != TLSHELLO_MORE || scan->raw_pos == prev_pos) {
            return res;
        }
    }
}
