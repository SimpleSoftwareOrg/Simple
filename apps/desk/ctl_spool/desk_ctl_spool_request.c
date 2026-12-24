#include <string.h>

#include "apps/desk/ctl_spool/desk_ctl_spool.h"

enum { DESK_SP_TOKENS_MOST = 7, DESK_SP_TOKENS_LEAST = 5 };

typedef struct desk_sp_cmd_row {
    const char *name;
    uint8_t len;
    uint8_t kind;
} desk_sp_cmd_row;

static const desk_sp_cmd_row desk_sp_cmd_rows[] = {
    {"clear", 5u, DESK_CTL_REQ_CLEAR},
    {"rest", 4u, DESK_CTL_REQ_REST},
    {"enable", 6u, DESK_CTL_REQ_ENABLE},
    {"disable", 7u, DESK_CTL_REQ_DISABLE},
    {"look", 4u, DESK_CTL_REQ_LOOK},
    {"nolook", 6u, DESK_CTL_REQ_NOLOOK},
    {"yes", 3u, DESK_CTL_REQ_YES},
    {"noyes", 5u, DESK_CTL_REQ_NOYES},
};

const char *desk_ctl_request_name(uint8_t kind) {
    for (uint32_t index = 0u; index < sizeof desk_sp_cmd_rows / sizeof desk_sp_cmd_rows[0]; index++) {
        if (desk_sp_cmd_rows[index].kind == kind) return desk_sp_cmd_rows[index].name;
    }
    return NULL;
}

static bool desk_sp_kind_of(desk_ctl_span tok, uint8_t *out_kind) {
    for (uint32_t index = 0u; index < sizeof desk_sp_cmd_rows / sizeof desk_sp_cmd_rows[0]; index++) {
        const desk_sp_cmd_row *row = &desk_sp_cmd_rows[index];
        if (tok.len == row->len && memcmp(tok.ptr, row->name, row->len) == 0) {
            *out_kind = row->kind;
            return true;
        }
    }
    return false;
}

static bool desk_sp_strip_line(core_str_t text, desk_ctl_span *out_line) {
    size_t len = text.len;
    if (text.ptr == NULL || len == 0u || len > DESK_CTL_REQ_FILE_MAX) return false;
    if (text.ptr[len - 1u] == '\n') len--;
    if (len == 0u) return false;
    for (size_t index = 0u; index < len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte < 0x20u || byte == 0x7fu) return false;
    }
    out_line->ptr = text.ptr;
    out_line->len = len;
    return true;
}

static bool desk_sp_collect_tokens(desk_ctl_span line, desk_ctl_span toks[DESK_SP_TOKENS_MOST],
                                   uint32_t *out_count, desk_ctl_parse_err *err) {
    uint32_t count = 0u;
    while (line.len != 0u) {
        if (count >= (uint32_t)DESK_SP_TOKENS_MOST) {
            desk_ctl_set_err(err, 1u, "bad_req_fields");
            return false;
        }
        if (!desk_ctl_take_token(&line, &toks[count])) {
            desk_ctl_set_err(err, 1u, "bad_req_syntax");
            return false;
        }
        count++;
    }
    if (count < (uint32_t)DESK_SP_TOKENS_LEAST) {
        desk_ctl_set_err(err, 1u, "bad_req_fields");
        return false;
    }
    *out_count = count;
    return true;
}

static bool desk_sp_split_request(core_str_t text, desk_ctl_span toks[DESK_SP_TOKENS_MOST], uint32_t *out_count,
                                  desk_ctl_parse_err *err) {
    desk_ctl_span line;
    if (!desk_sp_strip_line(text, &line)) {
        desk_ctl_set_err(err, 1u, "bad_req_chars");
        return false;
    }
    return desk_sp_collect_tokens(line, toks, out_count, err);
}

static uint32_t desk_sp_more_tokens(uint8_t kind) {
    if (kind == DESK_CTL_REQ_YES) return 2u;
    return kind == DESK_CTL_REQ_REST ? 1u : 0u;
}

static bool desk_sp_parse_head(const desk_ctl_span toks[DESK_SP_TOKENS_MOST], uint32_t count,
                               desk_ctl_clear_req *out) {
    uint32_t version = 0u;
    if (!desk_sp_kind_of(toks[0], &out->kind)) return false;
    if (count != DESK_SP_TOKENS_LEAST + desk_sp_more_tokens(out->kind)) return false;
    if (!desk_ctl_parse_u32_span(toks[1], &version) || version != 1u) return false;
    if (!desk_ctl_site_name_ok((core_str_t){toks[2].ptr, toks[2].len})) return false;
    out->version = version;
    out->site_len = desk_ctl_u8_from_u32(desk_ctl_u32_from_size(toks[2].len));
    memcpy(out->site_name, toks[2].ptr, toks[2].len);
    return true;
}

static bool desk_sp_parse_hashes(const desk_ctl_span toks[DESK_SP_TOKENS_MOST], desk_ctl_clear_req *out) {
    return out->kind != DESK_CTL_REQ_YES || (desk_ctl_parse_hex_bytes(toks[3], out->plan_hash, sizeof out->plan_hash) &&
                                             desk_ctl_parse_hex_bytes(toks[4], out->text_hash, sizeof out->text_hash));
}

static bool desk_sp_parse_tail(const desk_ctl_span toks[DESK_SP_TOKENS_MOST], desk_ctl_clear_req *out) {
    uint32_t minutes = 0u;
    uint32_t time_index = 3u + desk_sp_more_tokens(out->kind);
    uint32_t nonce_index = time_index + 1u;
    if (out->kind == DESK_CTL_REQ_REST) {
        if (!desk_ctl_parse_u32_span(toks[3], &minutes)) return false;
        if (minutes < DESK_CTL_REST_MIN_MINUTES || minutes > DESK_CTL_REST_MAX_MINUTES) return false;
    }
    if (!desk_sp_parse_hashes(toks, out)) return false;
    if (!desk_ctl_parse_i64_span(toks[time_index], &out->req_time_us) || out->req_time_us <= 0) return false;
    if (!desk_ctl_parse_hex_bytes(toks[nonce_index], out->nonce, DESK_CTL_NONCE_BYTES)) return false;
    out->minutes = minutes;
    return true;
}

bool desk_ctl_parse_request(core_str_t text, desk_ctl_clear_req *out, desk_ctl_parse_err *err) {
    desk_ctl_span toks[DESK_SP_TOKENS_MOST];
    uint32_t count = 0u;
    if (out == NULL) return false;
    memset(out, 0, sizeof *out);
    if (!desk_sp_split_request(text, toks, &count, err)) return false;
    if (!desk_sp_parse_head(toks, count, out) || !desk_sp_parse_tail(toks, out)) {
        desk_ctl_set_err(err, 1u, "bad_req_fields");
        return false;
    }
    return true;
}

bool desk_ctl_parse_clear_req(core_str_t text, desk_ctl_clear_req *out, desk_ctl_parse_err *err) {
    if (!desk_ctl_parse_request(text, out, err)) return false;
    if (out->kind != DESK_CTL_REQ_CLEAR) {
        desk_ctl_set_err(err, 1u, "bad_req_fields");
        return false;
    }
    return true;
}

static void desk_sp_put_hash(core_buf_t *out, const uint8_t hash[WORK_HASH_BYTES]) {
    char hex[2u * WORK_HASH_BYTES];
    desk_ctl_hex_lower(hash, WORK_HASH_BYTES, hex);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, (core_str_t){hex, sizeof hex});
}

static bool desk_sp_format_body(const desk_ctl_clear_req *req, const char *name, core_buf_t *out) {
    char nonce_hex[DESK_CTL_NONCE_BYTES * 2u];
    desk_ctl_hex_lower(req->nonce, DESK_CTL_NONCE_BYTES, nonce_hex);
    core_buf_put_str(out, core_str_from_cstr(name));
    core_buf_put_str(out, core_str_from_cstr(" 1 "));
    core_buf_put_str(out, (core_str_t){req->site_name, req->site_len});
    if (req->kind == DESK_CTL_REQ_REST) {
        core_buf_put_char(out, ' ');
        core_buf_put_u64(out, (uint64_t)req->minutes);
    }
    if (req->kind == DESK_CTL_REQ_YES) {
        desk_sp_put_hash(out, req->plan_hash);
        desk_sp_put_hash(out, req->text_hash);
    }
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, (uint64_t)req->req_time_us);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, (core_str_t){nonce_hex, sizeof nonce_hex});
    core_buf_put_char(out, '\n');
    return !core_buf_overflow(out) && core_buf_len(out) <= DESK_CTL_REQ_FILE_MAX;
}

bool desk_ctl_format_request(const desk_ctl_clear_req *req, core_buf_t *out) {
    const char *name;
    if (req == NULL || out == NULL || req->version != 1u || req->req_time_us <= 0) return false;
    name = desk_ctl_request_name(req->kind);
    if (name == NULL || !desk_ctl_site_name_ok((core_str_t){req->site_name, req->site_len})) return false;
    if (req->kind == DESK_CTL_REQ_REST &&
        (req->minutes < DESK_CTL_REST_MIN_MINUTES || req->minutes > DESK_CTL_REST_MAX_MINUTES)) {
        return false;
    }
    return desk_sp_format_body(req, name, out);
}

bool desk_ctl_format_clear_req(const desk_ctl_clear_req *req, core_buf_t *out) {
    if (req == NULL || req->kind != DESK_CTL_REQ_CLEAR) return false;
    return desk_ctl_format_request(req, out);
}

static bool desk_sp_spec_valid(const desk_ctl_request_spec *spec) {
    if (spec == NULL || desk_ctl_request_name(spec->kind) == NULL) return false;
    if (!desk_ctl_site_name_ok(spec->site_name)) return false;
    if (spec->kind != DESK_CTL_REQ_REST) return true;
    return spec->minutes >= DESK_CTL_REST_MIN_MINUTES && spec->minutes <= DESK_CTL_REST_MAX_MINUTES;
}

static bool desk_sp_fill_req(ports_wall_t wall, ports_random_t random,
                             const desk_ctl_request_spec *spec, desk_ctl_clear_req *req) {
    ports_wall_time_t now = {0};
    memset(req, 0, sizeof *req);
    if (!desk_sp_spec_valid(spec)) return false;
    if (wall.ops == NULL || wall.ops->now_utc(wall.ctx, &now) != PORTS_WALL_OK || now.sec <= 0) return false;
    if (random.ops == NULL || random.ops->fill(random.ctx, req->nonce, sizeof req->nonce) != PORTS_RANDOM_OK) {
        return false;
    }
    req->version = 1u;
    req->kind = spec->kind;
    req->minutes = spec->kind == DESK_CTL_REQ_REST ? spec->minutes : 0u;
    memcpy(req->plan_hash, spec->plan_hash, sizeof req->plan_hash);
    memcpy(req->text_hash, spec->text_hash, sizeof req->text_hash);
    req->site_len = desk_ctl_u8_from_u32(desk_ctl_u32_from_size(spec->site_name.len));
    memcpy(req->site_name, spec->site_name.ptr, spec->site_name.len);
    req->req_time_us = now.sec * INT64_C(1000000) + (int64_t)now.ms * INT64_C(1000);
    return true;
}

static bool desk_sp_make_file_name(int64_t time_us, const uint8_t nonce[DESK_CTL_NONCE_BYTES],
                                   core_buf_t *out) {
    static const char dec_digits[] = "0123456789";
    char digits[20];
    uint64_t val = (uint64_t)time_us;
    char hex[DESK_CTL_NONCE_BYTES * 2u];
    for (size_t idx = 20u; idx > 0u; idx--) {
        digits[idx - 1u] = dec_digits[val % 10u];
        val /= 10u;
    }
    desk_ctl_hex_lower(nonce, DESK_CTL_NONCE_BYTES, hex);
    core_buf_put_str(out, (core_str_t){digits, 20u});
    core_buf_put_char(out, '-');
    core_buf_put_str(out, (core_str_t){hex, sizeof hex});
    core_buf_put_str(out, core_str_from_cstr(".req"));
    return !core_buf_overflow(out) && core_buf_len(out) <= PORTS_KFS_NAME_MAX;
}

bool desk_ctl_write_request(ports_kfs_t spool_files, ports_wall_t wall, ports_random_t random,
                            const desk_ctl_request_spec *spec) {
    desk_ctl_clear_req req;
    char body[DESK_CTL_REQ_FILE_MAX];
    char fname[PORTS_KFS_NAME_MAX + 1u];
    core_buf_t body_buf;
    core_buf_t name_buf;
    if (spool_files.ops == NULL || !desk_sp_fill_req(wall, random, spec, &req)) return false;
    if (!core_buf_init(&body_buf, body, sizeof body) || !desk_ctl_format_request(&req, &body_buf)) return false;
    if (!core_buf_init(&name_buf, fname, sizeof fname) ||
        !desk_sp_make_file_name(req.req_time_us, req.nonce, &name_buf)) {
        return false;
    }
    return spool_files.ops->replace(spool_files.ctx, core_buf_str(&name_buf),
                                    body, core_buf_len(&body_buf), 0600u) == PORTS_KFS_OK;
}

bool desk_ctl_write_clear_req(ports_kfs_t spool_files, ports_wall_t wall, ports_random_t random,
                              core_str_t site_name) {
    desk_ctl_request_spec spec = {.site_name = site_name, .minutes = 0u, .kind = DESK_CTL_REQ_CLEAR};
    return desk_ctl_write_request(spool_files, wall, random, &spec);
}
