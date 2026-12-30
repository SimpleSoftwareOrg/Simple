#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/shared/club_calls_parse/src/club_calls_parse_internal.h"

enum {
    CLUB_IKEY_NONE = 0, CLUB_IKEY_STATUS = 1, CLUB_IKEY_JOB_ID = 2, CLUB_IKEY_PUB_ID = 3, CLUB_IKEY_PLAYBOOK_HASH = 4,
    CLUB_IKEY_CONTENT_HASH = 5, CLUB_IKEY_LEASE_SEQ = 6, CLUB_IKEY_LEASE_END_UTC = 7, CLUB_IKEY_SITE_ID = 8,
    CLUB_IKEY_FLAGS = 9, CLUB_IKEY_TEXT_HASH = 10, CLUB_IKEY_TEXT_BYTES = 11, CLUB_IKEY_TEXT_BLOB_HASH = 12,
    CLUB_IKEY_TEXT = 13, CLUB_IKEY_IMAGES = 14, CLUB_IKEY_IMG_HASH = 15, CLUB_IKEY_IMG_BYTES = 16
};
enum {
    CLUB_BIT_STATUS = 1u << 0, CLUB_BIT_JOB_ID = 1u << 1, CLUB_BIT_PUB_ID = 1u << 2, CLUB_BIT_PB_HASH = 1u << 3,
    CLUB_BIT_CT_HASH = 1u << 4, CLUB_BIT_LEASE_SEQ = 1u << 5, CLUB_BIT_LEASE_END = 1u << 6, CLUB_BIT_SITE_ID = 1u << 7,
    CLUB_BIT_FLAGS = 1u << 8, CLUB_BIT_TEXT_HASH = 1u << 9, CLUB_BIT_TEXT_BYTES = 1u << 10, CLUB_BIT_TEXT_INLINE = 1u << 11,
    CLUB_BIT_TEXT_BLOB = 1u << 12, CLUB_BIT_IMAGES = 1u << 13,
    CLUB_REQUIRED_JOB = CLUB_BIT_STATUS | CLUB_BIT_JOB_ID | CLUB_BIT_PUB_ID | CLUB_BIT_PB_HASH | CLUB_BIT_CT_HASH |
                        CLUB_BIT_LEASE_SEQ | CLUB_BIT_LEASE_END | CLUB_BIT_SITE_ID | CLUB_BIT_FLAGS | CLUB_BIT_IMAGES
};

enum { INNER_DEPTH_MAX = 8, DEPTH_OF_JOB = 1, DEPTH_OF_IMAGE = 2 };
enum { IMAGE_HAS_HASH = 1u << 0, IMAGE_HAS_BYTES = 1u << 1, IMAGE_WHOLE = IMAGE_HAS_HASH | IMAGE_HAS_BYTES };

typedef struct club_inner_scan {
    club_calls_job *job;
    club_calls_done_arg *done;
    uint64_t raw_lease_seq;
    uint32_t seen_mask;
    uint32_t bad_detail;
    uint16_t depth;
    uint8_t pending, status_kind, img_seen, img_count, img_bad;
    uint8_t bad_job_id, bad_lease_seq, got_job_id, got_lease_seq, in_images;
    uint8_t text_blob_hash[CLUB_CALLS_HASH_BYTES];
    uint8_t raw_job_id[CLUB_CALLS_ID_BYTES];
} club_inner_scan;

static void club_calls_note_bad(club_inner_scan *scan, uint32_t code) {
    if (scan->bad_detail == CLUB_BAD_NONE) scan->bad_detail = code;
}

static uint8_t club_calls_inner_key(const club_inner_scan *scan, core_str_t key) {
    static const club_calls_key_row img_rows[] = {{"hash", CLUB_IKEY_IMG_HASH}, {"bytes", CLUB_IKEY_IMG_BYTES}};
    static const club_calls_key_row root_rows[] = {
        {"status", CLUB_IKEY_STATUS}, {"job_id", CLUB_IKEY_JOB_ID}, {"pub_id", CLUB_IKEY_PUB_ID},
        {"playbook_hash", CLUB_IKEY_PLAYBOOK_HASH}, {"content_hash", CLUB_IKEY_CONTENT_HASH},
        {"lease_seq", CLUB_IKEY_LEASE_SEQ}, {"lease_end_utc", CLUB_IKEY_LEASE_END_UTC}, {"site_id", CLUB_IKEY_SITE_ID},
        {"flags", CLUB_IKEY_FLAGS}, {"text_hash", CLUB_IKEY_TEXT_HASH}, {"text_bytes", CLUB_IKEY_TEXT_BYTES},
        {"text_blob_hash", CLUB_IKEY_TEXT_BLOB_HASH}, {"text", CLUB_IKEY_TEXT}, {"images", CLUB_IKEY_IMAGES}};
    if (scan->depth == DEPTH_OF_IMAGE && scan->in_images != 0u) return club_calls_lookup_key(img_rows, sizeof img_rows / sizeof img_rows[0], key);
    return scan->depth == DEPTH_OF_JOB ? club_calls_lookup_key(root_rows, sizeof root_rows / sizeof root_rows[0], key) : 0u;
}

static void club_calls_mark_seen(club_inner_scan *scan, uint32_t bit) {
    if ((scan->seen_mask & bit) != 0u) {
        club_calls_note_bad(scan, CLUB_BAD_DUPLICATE);
        if (bit == CLUB_BIT_JOB_ID) scan->bad_job_id = 1u;
        if (bit == CLUB_BIT_LEASE_SEQ) scan->bad_lease_seq = 1u;
        scan->seen_mask |= bit;
        return;
    }
    scan->seen_mask |= bit;
}

static void club_calls_job_status(club_inner_scan *scan, const jpull_tok_t *tok) {
    static const club_calls_key_row statuses[] = {
        {"none", CLUB_VERDICT_NO_JOB}, {"job", CLUB_VERDICT_JOB}, {"ok", CLUB_VERDICT_ACKED},
        {"lease_lost", CLUB_VERDICT_LEASE_LOST}, {"job_unknown", CLUB_VERDICT_JOB_UNKNOWN},
        {"not_allowed", CLUB_VERDICT_NOT_ALLOWED}};
    uint8_t found;
    club_calls_mark_seen(scan, CLUB_BIT_STATUS);
    if (tok->kind != JP_STRING) {
        club_calls_note_bad(scan, CLUB_BAD_TYPE);
        return;
    }
    found = club_calls_lookup_key(statuses, sizeof statuses / sizeof statuses[0], tok->text);
    if (found == 0u) club_calls_note_bad(scan, CLUB_BAD_RANGE);
    else scan->status_kind = found;
}

static uint8_t *club_calls_hex_target(club_inner_scan *scan, uint8_t key, uint32_t *bit, size_t *width) {
    static const struct { uint8_t key, width; uint32_t bit; } rows[] = {
        {CLUB_IKEY_JOB_ID, CLUB_CALLS_ID_BYTES, CLUB_BIT_JOB_ID}, {CLUB_IKEY_PUB_ID, CLUB_CALLS_ID_BYTES, CLUB_BIT_PUB_ID},
        {CLUB_IKEY_PLAYBOOK_HASH, CLUB_CALLS_HASH_BYTES, CLUB_BIT_PB_HASH}, {CLUB_IKEY_CONTENT_HASH, CLUB_CALLS_HASH_BYTES, CLUB_BIT_CT_HASH},
        {CLUB_IKEY_TEXT_HASH, CLUB_CALLS_HASH_BYTES, CLUB_BIT_TEXT_HASH}, {CLUB_IKEY_TEXT_BLOB_HASH, CLUB_CALLS_HASH_BYTES, CLUB_BIT_TEXT_BLOB}};
    for (size_t idx = 0u; idx < sizeof rows / sizeof rows[0]; idx++) {
        if (rows[idx].key == key) {
            *bit = rows[idx].bit;
            *width = rows[idx].width;
        }
    }
    if (key == CLUB_IKEY_JOB_ID) return scan->job->job_id;
    if (key == CLUB_IKEY_PUB_ID) return scan->job->pub_id;
    if (key == CLUB_IKEY_PLAYBOOK_HASH) return scan->job->playbook_hash;
    if (key == CLUB_IKEY_CONTENT_HASH) return scan->job->content_hash;
    return key == CLUB_IKEY_TEXT_HASH ? scan->job->text_hash : scan->text_blob_hash;
}

static void club_calls_job_hex(club_inner_scan *scan, uint8_t key, const jpull_tok_t *tok) {
    uint32_t bit = 0u;
    size_t width = 0u;
    uint8_t *dst = club_calls_hex_target(scan, key, &bit, &width);
    club_calls_mark_seen(scan, bit);
    if (tok->kind != JP_STRING || !club_calls_hex_decode(tok->text, dst, width)) {
        if (key == CLUB_IKEY_JOB_ID) scan->bad_job_id = 1u;
        club_calls_note_bad(scan, CLUB_BAD_HEX);
        return;
    }
    if ((width == CLUB_CALLS_ID_BYTES || key == CLUB_IKEY_TEXT_BLOB_HASH) && club_calls_all_zero(dst, width)) {
        if (key == CLUB_IKEY_JOB_ID) scan->bad_job_id = 1u;
        club_calls_note_bad(scan, CLUB_BAD_RANGE);
    } else if (key == CLUB_IKEY_JOB_ID) {
        memcpy(scan->raw_job_id, dst, CLUB_CALLS_ID_BYTES);
        scan->got_job_id = 1u;
    }
}

static void club_calls_job_u64_field(club_inner_scan *scan, uint8_t key, uint64_t val) {
    if (key == CLUB_IKEY_SITE_ID) {
        club_calls_mark_seen(scan, CLUB_BIT_SITE_ID);
        if (val == 0u || val > UINT16_MAX) club_calls_note_bad(scan, CLUB_BAD_RANGE);
        else scan->job->site_id = club_calls_u16_of(club_calls_u32_of(val));
    } else if (key == CLUB_IKEY_FLAGS) {
        club_calls_mark_seen(scan, CLUB_BIT_FLAGS);
        if (val > CLUB_CALLS_FLAG_MASK) club_calls_note_bad(scan, CLUB_BAD_RANGE);
        else scan->job->flags = club_calls_u8_of(club_calls_u32_of(val));
    } else {
        club_calls_mark_seen(scan, CLUB_BIT_TEXT_BYTES);
        if (val > CLUB_CALLS_TEXT_MAX) club_calls_note_bad(scan, CLUB_BAD_RANGE);
        else scan->job->text_bytes = club_calls_u32_of(val);
    }
}

static void club_calls_job_num(club_inner_scan *scan, uint8_t key, const jpull_tok_t *tok) {
    uint64_t val = 0u;
    if (key == CLUB_IKEY_LEASE_SEQ) {
        club_calls_mark_seen(scan, CLUB_BIT_LEASE_SEQ);
        if (tok->kind != JP_NUMBER || !club_calls_parse_u64(tok->text, &val) || val == 0u || val > (uint64_t)INT64_MAX) {
            scan->bad_lease_seq = 1u;
            club_calls_note_bad(scan, CLUB_BAD_RANGE);
            return;
        }
        scan->job->lease_seq = val;
        scan->raw_lease_seq = val;
        scan->got_lease_seq = 1u;
        return;
    }
    if (tok->kind != JP_NUMBER || !club_calls_parse_u64(tok->text, &val)) {
        club_calls_note_bad(scan, CLUB_BAD_RANGE);
        return;
    }
    club_calls_job_u64_field(scan, key, val);
}

static void club_calls_img_bytes(club_inner_scan *scan, club_calls_image_ref *ref, const jpull_tok_t *tok) {
    uint64_t val = 0u;
    if ((scan->img_seen & IMAGE_HAS_BYTES) != 0u || tok->kind != JP_NUMBER || !club_calls_parse_u64(tok->text, &val) ||
        val == 0u || val > CLUB_CALLS_IMAGE_LEN_MAX) {
        scan->img_bad = 1u;
        club_calls_note_bad(scan, CLUB_BAD_RANGE);
    } else {
        ref->byte_len = club_calls_u32_of(val);
    }
    scan->img_seen |= IMAGE_HAS_BYTES;
}

static void club_calls_job_img_scalar(club_inner_scan *scan, uint8_t key, const jpull_tok_t *tok) {
    club_calls_image_ref *ref;
    if (scan->img_count == 0u || scan->img_count > CLUB_CALLS_IMAGES_MAX) {
        scan->img_bad = 1u;
        club_calls_note_bad(scan, CLUB_BAD_RANGE);
        return;
    }
    ref = &scan->job->images[scan->img_count - 1u];
    if (key != CLUB_IKEY_IMG_HASH) {
        club_calls_img_bytes(scan, ref, tok);
        return;
    }
    if ((scan->img_seen & IMAGE_HAS_HASH) != 0u || tok->kind != JP_STRING || !club_calls_hex_decode(tok->text, ref->blob_hash, sizeof ref->blob_hash)) {
        scan->img_bad = 1u;
        club_calls_note_bad(scan, CLUB_BAD_HEX);
    }
    scan->img_seen |= IMAGE_HAS_HASH;
}

static void club_calls_job_inline_text(club_inner_scan *scan, const jpull_tok_t *tok) {
    const char *ptr = tok->text.ptr == NULL ? "" : tok->text.ptr;
    club_calls_mark_seen(scan, CLUB_BIT_TEXT_INLINE);
    if (tok->kind != JP_STRING || tok->overlong || tok->text.len > CLUB_CALLS_TEXT_MAX ||
        !sha256_of(ptr, tok->text.len, scan->job->text_hash)) {
        club_calls_note_bad(scan, CLUB_BAD_RANGE);
    } else {
        scan->job->text_bytes = club_calls_u32_of(tok->text.len);
    }
}

static bool club_calls_is_hex_key(uint8_t key) {
    if (key >= CLUB_IKEY_JOB_ID && key <= CLUB_IKEY_CONTENT_HASH) return true;
    return key == CLUB_IKEY_TEXT_HASH || key == CLUB_IKEY_TEXT_BLOB_HASH;
}

static void club_calls_job_lease_end(club_inner_scan *scan, const jpull_tok_t *tok) {
    int64_t end_utc = 0;
    club_calls_mark_seen(scan, CLUB_BIT_LEASE_END);
    if (tok->kind != JP_NUMBER || !club_calls_parse_i64(tok->text, &end_utc) || end_utc <= 0) {
        club_calls_note_bad(scan, CLUB_BAD_RANGE);
    } else {
        scan->job->lease_end_utc = end_utc;
    }
}

static void club_calls_job_scalar(club_inner_scan *scan, uint8_t key, const jpull_tok_t *tok) {
    if (key == CLUB_IKEY_STATUS) {
        club_calls_job_status(scan, tok);
        return;
    }
    if (club_calls_is_hex_key(key)) {
        club_calls_job_hex(scan, key, tok);
        return;
    }
    if (key == CLUB_IKEY_TEXT) {
        club_calls_job_inline_text(scan, tok);
        return;
    }
    if (key == CLUB_IKEY_LEASE_END_UTC) {
        club_calls_job_lease_end(scan, tok);
        return;
    }
    if (key == CLUB_IKEY_IMG_HASH || key == CLUB_IKEY_IMG_BYTES) club_calls_job_img_scalar(scan, key, tok);
    else club_calls_job_num(scan, key, tok);
}

static void club_calls_inner_open(club_inner_scan *scan, jpull_kind_t kind, uint8_t key) {
    if (kind == JP_BEGIN_ARR) {
        if (scan->depth == DEPTH_OF_JOB && key == CLUB_IKEY_IMAGES) {
            club_calls_mark_seen(scan, CLUB_BIT_IMAGES);
            scan->in_images = 1u;
        } else {
            club_calls_note_bad(scan, CLUB_BAD_TYPE);
        }
        return;
    }
    if (scan->depth == DEPTH_OF_JOB && scan->in_images != 0u) {
        scan->img_count = core_at_most_u8((uint64_t)scan->img_count + 1u, UINT8_MAX);
        scan->img_seen = 0u;
        if (scan->img_count > CLUB_CALLS_IMAGES_MAX) club_calls_note_bad(scan, CLUB_BAD_RANGE);
    } else if (scan->depth != 0u) {
        club_calls_note_bad(scan, CLUB_BAD_TYPE);
    }
    scan->depth += 1u;
}

static void club_calls_inner_container_end(club_inner_scan *scan) {
    if (scan->depth == DEPTH_OF_IMAGE && scan->in_images != 0u && scan->img_seen != IMAGE_WHOLE) {
        scan->img_bad = 1u;
        club_calls_note_bad(scan, CLUB_BAD_MISSING);
    }
    if (scan->depth > 0u) scan->depth -= 1u;
}

static void club_calls_inner_container(club_inner_scan *scan, jpull_kind_t kind) {
    uint8_t key = scan->pending;
    scan->pending = CLUB_IKEY_NONE;
    if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) {
        club_calls_inner_open(scan, kind, key);
        return;
    }
    if (kind == JP_END_OBJ) {
        club_calls_inner_container_end(scan);
        return;
    }
    if (scan->in_images == 0u) club_calls_note_bad(scan, CLUB_BAD_TYPE);
    scan->in_images = 0u;
}

static bool club_calls_claim_text_ok(uint32_t seen_mask) {
    bool has_ref = (seen_mask & (CLUB_BIT_TEXT_HASH | CLUB_BIT_TEXT_BYTES)) == (CLUB_BIT_TEXT_HASH | CLUB_BIT_TEXT_BYTES);
    bool has_inline = (seen_mask & CLUB_BIT_TEXT_INLINE) != 0u;
    return (has_ref && !has_inline) ||
           (has_inline && (seen_mask & (CLUB_BIT_TEXT_HASH | CLUB_BIT_TEXT_BYTES | CLUB_BIT_TEXT_BLOB)) == 0u);
}

static bool club_calls_claim_fields_ok(const club_inner_scan *scan) {
    return scan->bad_detail == CLUB_BAD_NONE && scan->img_bad == 0u &&
           (scan->seen_mask & CLUB_REQUIRED_JOB) == CLUB_REQUIRED_JOB &&
           club_calls_claim_text_ok(scan->seen_mask) && scan->img_count <= CLUB_CALLS_IMAGES_MAX;
}

static bool club_calls_bad_claim(const club_inner_scan *scan, club_calls_done_arg *done) {
    done->verdict = CLUB_VERDICT_BAD_JOB;
    done->bad_detail = club_calls_u8_of(scan->bad_detail == CLUB_BAD_NONE ? CLUB_BAD_MISSING : scan->bad_detail);
    if (scan->got_job_id != 0u && scan->bad_job_id == 0u && scan->got_lease_seq != 0u && scan->bad_lease_seq == 0u) {
        memcpy(done->job_id, scan->raw_job_id, CLUB_CALLS_ID_BYTES);
        done->lease_seq = scan->raw_lease_seq;
        done->has_bad_ids = 1u;
    }
    return true;
}

static bool club_calls_claim_text_blob(const club_inner_scan *scan, club_calls_job *job) {
    bool has_blob = (scan->seen_mask & CLUB_BIT_TEXT_BLOB) != 0u;
    bool has_ref = (scan->seen_mask & (CLUB_BIT_TEXT_HASH | CLUB_BIT_TEXT_BYTES)) ==
                   (CLUB_BIT_TEXT_HASH | CLUB_BIT_TEXT_BYTES);
    if (!has_blob && !(has_ref && job->text_bytes > 0u)) return true;
    if (job->text_bytes == 0u) return false;
    job->has_text_blob = 1u;
    memcpy(job->text_blob_hash, has_blob ? scan->text_blob_hash : job->text_hash, CLUB_CALLS_HASH_BYTES);
    return true;
}

static bool club_calls_finish_claim(const club_inner_scan *scan, club_calls_done_arg *done, club_calls_job *job) {
    if (scan->status_kind == CLUB_VERDICT_NO_JOB) {
        if (scan->seen_mask != CLUB_BIT_STATUS || scan->bad_detail != CLUB_BAD_NONE) return false;
        done->verdict = CLUB_VERDICT_NO_JOB;
        return true;
    }
    if (scan->status_kind != CLUB_VERDICT_JOB) return false;
    if (!club_calls_claim_fields_ok(scan)) return club_calls_bad_claim(scan, done);
    if (!club_calls_claim_text_blob(scan, job)) return club_calls_bad_claim(scan, done);
    job->image_count = scan->img_count;
    done->verdict = CLUB_VERDICT_JOB;
    done->lease_seq = job->lease_seq;
    done->lease_end_utc = job->lease_end_utc;
    memcpy(done->job_id, job->job_id, CLUB_CALLS_ID_BYTES);
    return true;
}

static bool club_calls_finish_other(const club_inner_scan *scan, uint16_t operation, club_calls_done_arg *done) {
    if (scan->bad_detail != CLUB_BAD_NONE) return false;
    if (scan->status_kind >= CLUB_VERDICT_LEASE_LOST && scan->status_kind <= CLUB_VERDICT_NOT_ALLOWED) {
        if (scan->seen_mask != CLUB_BIT_STATUS) return false;
        done->verdict = scan->status_kind;
        return true;
    }
    if (scan->status_kind != CLUB_VERDICT_ACKED) return false;
    if (operation == CLUB_OP_REPORT && scan->seen_mask == CLUB_BIT_STATUS) {
        done->verdict = CLUB_VERDICT_ACKED;
        return true;
    }
    if (operation == CLUB_OP_RENEW && scan->seen_mask == (CLUB_BIT_STATUS | CLUB_BIT_LEASE_END)) {
        done->verdict = CLUB_VERDICT_RENEWED;
        done->lease_end_utc = scan->job->lease_end_utc;
        return true;
    }
    return false;
}

static bool club_calls_inner_key_token(club_inner_scan *scan, const jpull_tok_t *tok) {
    scan->pending = tok->overlong ? 0u : club_calls_inner_key(scan, tok->text);
    if (scan->pending == 0u) club_calls_note_bad(scan, CLUB_BAD_UNKNOWN_FIELD);
    return true;
}

static bool club_calls_inner_scalar_token(club_inner_scan *scan, const jpull_tok_t *tok) {
    uint8_t key = scan->pending;
    scan->pending = 0u;
    if (key == 0u) club_calls_note_bad(scan, CLUB_BAD_UNKNOWN_FIELD);
    else club_calls_job_scalar(scan, key, tok);
    return true;
}

static bool club_calls_inner_loop(jpull_t *parser, club_inner_scan *scan) {
    jpull_tok_t tok;
    for (;;) {
        jpull_kind_t kind = jpull_next(parser, &tok);
        if (kind == JP_END) return true;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return false;
        if (kind <= JP_END_ARR) club_calls_inner_container(scan, kind);
        else if (kind == JP_KEY) (void)club_calls_inner_key_token(scan, &tok);
        else (void)club_calls_inner_scalar_token(scan, &tok);
    }
}

bool club_calls_json_parse_inner(const club_calls_inner_in *input, club_calls_done_arg *done,
                                 club_calls_job *job) {
    jpull_t parser;
    jpull_limits_t limits = {INNER_DEPTH_MAX, CLUB_CALLS_TEXT_MAX, false};
    club_inner_scan scan = {.job = job, .done = done};
    memset(done, 0, sizeof *done);
    memset(job, 0, sizeof *job);
    if (input->text.ptr == NULL || input->text.len == 0u || input->scratch == NULL) return false;
    if (!jpull_init(&parser, input->scratch, input->scratch_cap, &limits) ||
        !jpull_feed(&parser, input->text, true) || !club_calls_inner_loop(&parser, &scan)) return false;
    if (scan.depth != 0u || scan.in_images != 0u) return false;
    return input->operation == CLUB_OP_CLAIM ? club_calls_finish_claim(&scan, done, job)
                                             : club_calls_finish_other(&scan, input->operation, done);
}
