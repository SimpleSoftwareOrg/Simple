#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"

enum { DESK_KIT_COLOUR_BYTES = 3072, DESK_KIT_COLOUR_TAIL = 3050 };

static const unsigned char desk_kit_one_colour[DESK_KIT_COLOUR_BYTES] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
    0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x03, 0x20,
    0x08, 0x02, 0x00, 0x00, 0x00, 0xf3, 0xfa, 0x58, 0xac, 0x00, 0x00, 0x0b,
    0xc7, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0xed, 0xd7, 0x31, 0x11, 0x00,
    0x00, 0x08, 0x03, 0x31, 0x34, 0xa0, 0x05, 0x2d, 0xf8, 0x97, 0x02, 0x12,
    0xd8, 0x49, 0xee, 0x15, 0x74, 0x6b, 0x04, 0x00, 0x00, 0x00, 0x3c, 0x91,
    0xd5, 0x9b, 0x1d, 0x00, 0x00, 0x00, 0x70, 0x80, 0x01,
    [DESK_KIT_COLOUR_TAIL] =
    0x8e, 0x06, 0x46, 0xc8, 0x02, 0x71, 0xa0, 0xcf, 0xf2, 0xbe, 0x00, 0x00,
    0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
};

static const char desk_kit_greeting[] =
    "{\"QMP\":{\"version\":{\"qemu\":{\"major\":8,\"minor\":2,\"micro\":0}}}}";

uint32_t desk_kit_u32_of(size_t value, size_t limit) {
    uint32_t out = 0u;
    size_t clamped = value > limit ? limit : value;
    memcpy(&out, &clamped, sizeof out);
    return out;
}

uint16_t desk_kit_u16_of(size_t value) {
    uint16_t out = 0u;
    size_t clamped = value > UINT16_MAX ? UINT16_MAX : value;
    memcpy(&out, &clamped, sizeof out);
    return out;
}

uint8_t desk_kit_u8_of(uint32_t value) {
    uint8_t out = 0u;
    uint32_t clamped = value & 0xFFu;
    memcpy(&out, &clamped, sizeof out);
    return out;
}

void desk_kit_show_one_colour(desk_root_kit *kit) {
    kit->shot_bytes = desk_kit_one_colour;
    kit->shot_bytes_len = DESK_KIT_COLOUR_BYTES;
}

static bool desk_kit_extract_shot_name(const char *cmd, size_t len, char *out_name) {
    for (size_t idx = 0u; idx + 25u <= len; idx++) {
        if (memcmp(cmd + idx, "shot-", 5u) == 0 && memcmp(cmd + idx + 21u, ".png", 4u) == 0) {
            memcpy(out_name, cmd + idx, 25u);
            out_name[25u] = '\0';
            return true;
        }
    }
    return false;
}

static void desk_kit_write_fake_shot(desk_root_kit *kit, const char *cmd, size_t len) {
    char shot_name[26];
    unsigned char pixels[128];
    ports_kfs_t shots = simfs_port(&kit->shots_fs);
    if (!desk_kit_extract_shot_name(cmd, len, shot_name)) return;
    kit->qmp_shot_seq++;
    if (kit->shot_bytes != NULL && kit->shot_bytes_len > 0u) {
        (void)shots.ops->replace(shots.ctx, (core_str_t){shot_name, 25u},
                                 kit->shot_bytes, kit->shot_bytes_len, 0600u);
        return;
    }
    memset(pixels, (int)(0x30u + (kit->qmp_shot_seq & 0x3fu)), sizeof pixels);
    (void)simforeign_picture_head(pixels, sizeof pixels, kit->settings.display_width, kit->settings.display_height);
    (void)shots.ops->replace(shots.ctx, (core_str_t){shot_name, 25u}, pixels, sizeof pixels, 0600u);
}

static uint64_t desk_kit_parse_cmd_id(const char *cmd, size_t len) {
    size_t pos = 0u;
    uint64_t val = 0u;
    while (pos + 5u <= len) {
        if (memcmp(cmd + pos, "\"id\":", 5u) == 0) {
            pos += 5u;
            while (pos < len && (unsigned char)cmd[pos] >= '0' && (unsigned char)cmd[pos] <= '9') {
                val = val * 10u + (uint64_t)((unsigned char)cmd[pos] - '0');
                pos++;
            }
            return val;
        }
        pos++;
    }
    return 0u;
}

static void desk_kit_format_ok_reply(desk_root_kit *kit, uint64_t cmd_id) {
    core_buf_t out;
    (void)core_buf_init(&out, kit->qmp_line_buf, sizeof kit->qmp_line_buf);
    core_buf_put_str(&out, core_str_from_cstr("{\"return\":{},\"id\":"));
    core_buf_put_u64(&out, cmd_id);
    core_buf_put_char(&out, '}');
    kit->qmp_reply_step = (qmpsim_step){QMPSIM_STEP_LINE, core_buf_str(&out)};
    kit->qmp.config.steps = &kit->qmp_reply_step;
    kit->qmp.config.step_count = 1u;
    kit->qmp.step_pos = 0u;
}

static void desk_kit_format_error_reply(desk_root_kit *kit, uint64_t cmd_id) {
    core_buf_t out;
    (void)core_buf_init(&out, kit->qmp_line_buf, sizeof kit->qmp_line_buf);
    core_buf_put_str(&out, core_str_from_cstr("{\"error\":{\"class\":\"GenericError\",\"desc\":\"refused\"},\"id\":"));
    core_buf_put_u64(&out, cmd_id);
    core_buf_put_char(&out, '}');
    kit->qmp_reply_step = (qmpsim_step){QMPSIM_STEP_LINE, core_buf_str(&out)};
    kit->qmp.config.steps = &kit->qmp_reply_step;
    kit->qmp.config.step_count = 1u;
    kit->qmp.step_pos = 0u;
}

static void desk_kit_answer_command(desk_root_kit *kit, const char *text, size_t len, uint64_t cmd_id) {
    if (kit->qmp_refuse_ups != 0u && desk_kit_has_bytes(text, len, "\"down\":false")) {
        kit->qmp_refuse_ups--;
        desk_kit_format_error_reply(kit, cmd_id);
        return;
    }
    if (kit->qmp_refuse_tab != 0u && desk_kit_has_bytes(text, len, "\"data\":\"tab\"},\"down\":true")) {
        desk_kit_format_error_reply(kit, cmd_id);
        return;
    }
    desk_kit_format_ok_reply(kit, cmd_id);
}

static qmp_io_rc desk_kit_qmp_connect(void *context, core_str_t socket_path) {
    desk_root_kit *kit = context;
    kit->qmp_after_greeting = 0u;
    kit->qmp_reply_step = (qmpsim_step){QMPSIM_STEP_LINE, core_str_from_cstr(desk_kit_greeting)};
    kit->qmp.config.steps = &kit->qmp_reply_step;
    kit->qmp.config.step_count = 1u;
    kit->qmp.step_pos = 0u;
    return qmpsim_connect(&kit->qmp, socket_path);
}

static void desk_kit_note_qmp_site(desk_root_kit *kit, const char *text, size_t len) {
    const run_state *run;
    if (!desk_kit_has_bytes(text, len, "input-send-event") &&
        !desk_kit_has_bytes(text, len, "screendump")) {
        return;
    }
    run = desk_app_selector_state(&kit->app, kit->app.sel_run, NULL);
    if (run == NULL || !run_is_active(run)) return;
    if (kit->qmp_input_site_count >= DESK_KIT_QMP_SITES_MAX) return;
    kit->qmp_input_sites[kit->qmp_input_site_count] = run->active_site_id;
    kit->qmp_input_site_count++;
}

static bool desk_kit_hides(const desk_root_kit *kit, const char *text, size_t len) {
    return kit->keep_start_release == 0u && kit->app.mon_start_release != 0u && desk_kit_has_bytes(text, len, "input-send-event");
}

static void desk_kit_answer_or_close(desk_root_kit *kit, const char *text, size_t len) {
    if (kit->qmp_close_armed == 0u || kit->qmp_cmd_count != kit->qmp_cmds_before_close) {
        desk_kit_answer_command(kit, text, len, desk_kit_parse_cmd_id(text, len));
        return;
    }
    kit->qmp_close_armed = 0u;
    kit->qmp_reply_step = (qmpsim_step){QMPSIM_STEP_CLOSE, {NULL, 0u}};
    kit->qmp.config.steps = &kit->qmp_reply_step;
    kit->qmp.config.step_count = 1u;
    kit->qmp.step_pos = 0u;
}

static qmp_io_rc desk_kit_qmp_send(void *context, const void *buf, size_t len, size_t *sent) {
    desk_root_kit *kit = context;
    const char *text = buf;
    size_t recorded = kit->qmp.record_len;
    bool hidden = desk_kit_hides(kit, text, len);
    desk_kit_note_qmp_site(kit, text, len);
    kit->qmp_send_seen++;
    kit->qmp_cmd_count += hidden ? 0u : 1u;
    if (desk_kit_has_bytes(text, len, "\"screendump\"")) desk_kit_write_fake_shot(kit, text, len);
    desk_kit_answer_or_close(kit, text, len);
    qmp_io_rc status = qmpsim_send(&kit->qmp, buf, len, sent);
    if (hidden) {
        memset(kit->qmp_record + recorded, 0, kit->qmp.record_len - recorded);
        kit->qmp.record_len = recorded;
    }
    return status;
}

static qmp_io_rc desk_kit_qmp_recv(void *context, char *out_buf, size_t out_cap, size_t *out_len) {
    desk_root_kit *kit = context;
    kit->qmp_recv_seen++;
    return qmpsim_recv_line(&kit->qmp, out_buf, out_cap, out_len);
}

static qmp_io_rc desk_kit_qmp_close(void *context) {
    desk_root_kit *kit = context;
    return qmpsim_close(&kit->qmp);
}

const qmp_port_ops desk_kit_qmp_ops = {
    .connect = desk_kit_qmp_connect,
    .send = desk_kit_qmp_send,
    .recv_line = desk_kit_qmp_recv,
    .close = desk_kit_qmp_close,
};

static void desk_kit_store_header_part(core_str_t part, char *dst, size_t cap) {
    size_t len = part.ptr == NULL ? 0u : (part.len < cap ? part.len : cap - 1u);
    if (len > 0u) memcpy(dst, part.ptr, len);
    dst[len] = '\0';
}

static void desk_kit_store_headers(desk_kit_club_req *rec, const https_wire *wire) {
    rec->header_count = wire->header_count <= 4u ? wire->header_count : 4u;
    for (uint8_t index = 0u; index < 4u; index++) {
        if (index < rec->header_count) {
            desk_kit_store_header_part(wire->header_names[index], rec->header_names[index], DESK_KIT_HEADER_NAME_MAX + 1u);
            desk_kit_store_header_part(wire->header_values[index], rec->header_values[index], DESK_KIT_HEADER_VALUE_MAX + 1u);
        }
    }
}

static void desk_kit_record_req(desk_root_kit *kit, const https_wire *wire) {
    const run_state *run;
    if (kit->club_req_count >= DESK_KIT_CLUB_REQS_MAX) return;
    desk_kit_club_req *rec = &kit->club_reqs[kit->club_req_count];
    run = desk_app_selector_state(&kit->app, kit->app.sel_run, NULL);
    memset(rec, 0, sizeof *rec);
    rec->body_len = desk_kit_u32_of(wire->body.len, DESK_KIT_CLUB_BODY_MAX);
    rec->auth_len = desk_kit_u32_of(wire->authorization.len, DESK_KIT_CLUB_AUTH_MAX);
    rec->run_active = run != NULL && run_is_active(run) ? 1u : 0u;
    rec->active_site_id = run != NULL && run_is_active(run) ? run->active_site_id : 0u;
    if (rec->body_len > 0u) memcpy(rec->body, wire->body.ptr, rec->body_len);
    if (rec->auth_len > 0u) memcpy(rec->auth, wire->authorization.ptr, rec->auth_len);
    desk_kit_store_headers(rec, wire);
}

static desk_kit_club_reply desk_kit_pop_reply(desk_root_kit *kit, uint32_t *out_len) {
    desk_kit_club_reply scripted = {HTTPS_UNREACHABLE, 0u, 0u, 0u, NULL};
    *out_len = 0u;
    if (kit->club_reply_count == 0u) return scripted;
    scripted = kit->club_replies[kit->club_reply_head];
    *out_len = kit->club_reply_lens[kit->club_reply_head];
    kit->club_reply_head = (kit->club_reply_head + 1u) % DESK_KIT_CLUB_REQS_MAX;
    kit->club_reply_count--;
    return scripted;
}

https_outcome desk_kit_https_exchange(void *context, const https_exchange *call, https_reply *reply) {
    desk_root_kit *kit = context;
    uint32_t scripted_len = 0u;
    desk_kit_club_reply scripted;
    memset(reply, 0, sizeof *reply);
    desk_kit_record_req(kit, call->wire);
    kit->club_req_count++;
    scripted = desk_kit_pop_reply(kit, &scripted_len);
    reply->status = scripted.status;
    reply->exchanged = scripted.exchanged;
    if (scripted.body != NULL) {
        size_t blen = scripted_len > 0u ? scripted_len : strlen(scripted.body);
        if (blen <= call->capacity) {
            memcpy(call->answer, scripted.body, blen);
            reply->body_len = blen;
        }
    }
    return scripted.outcome;
}
