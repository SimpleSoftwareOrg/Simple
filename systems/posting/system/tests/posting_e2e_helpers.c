#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "rt/require.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/posting/system/tests/posting_bench_approval.h"

static _Alignas(8) unsigned char e2e_buf[4096];

static bool e2e_u8(size_t val, uint8_t *out) {
    if (val > UINT8_MAX) return false;
    memcpy(out, &val, sizeof *out);
    return true;
}

static bool e2e_u16(size_t val, uint16_t *out) {
    if (val > UINT16_MAX) return false;
    memcpy(out, &val, sizeof *out);
    return true;
}

static bool e2e_u32(size_t val, uint32_t *out) {
    if (val > UINT32_MAX) return false;
    memcpy(out, &val, sizeof *out);
    return true;
}

bool e2e_open(posting_bench *bench) {
    evwire_report report;
    return posting_bench_open(bench, EVWIRE_STRICT, &report);
}

evstep_rc e2e_plain_rule(posting_bench *bench, uint8_t channel, uint8_t enabled) {
    editorial_route_set rule = {.route_id = channel, .channel = channel, .kind_mask = 15u, .enabled = enabled, .lang = {'e', 'n'}};
    rule.route_id += E2E_PLAIN_RULES;
    return posting_bench_step(bench, EDITORIAL_ROUTE_SET, &rule, sizeof rule);
}

evstep_rc e2e_set_channel(posting_bench *bench, const e2e_chan_spec *spec) {
    static const char plain[] = "chan";
    const char *name = spec->name != NULL ? spec->name : plain;
    uint32_t total = 0;
    editorial_channel_desc desc = {
        .text_max_chars = 2200u, .caption_max_chars = 1024u, .image_max_bytes = 5242880u,
        .sched_min_s = 0u, .sched_max_s = 86400u, .flags = spec->flags,
        .media_formats = EDITORIAL_MEDIA_JPEG, .image_max = spec->image_max != 0u ? spec->image_max : 1u, .image_min = spec->image_min,
        .channel = spec->channel, .mode = spec->mode, .outcome_class = spec->outcome_class, .service = spec->service,
        .enabled = spec->is_off != 0u ? 0u : 1u, .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS, .lang_count = 1u, .langs = {'e', 'n'}};
    if (!e2e_u8(strlen(name), &desc.name_bytes) || !e2e_u32(sizeof desc + desc.name_bytes, &total)) return EVSTEP_ARG;
    memcpy(e2e_buf, &desc, sizeof desc);
    memcpy(e2e_buf + sizeof desc, name, desc.name_bytes);
    if (posting_bench_step(bench, EDITORIAL_CHANNEL_DESC, e2e_buf, total) != EVSTEP_DONE) return EVSTEP_ARG;
    return e2e_plain_rule(bench, spec->channel, 1u);
}

evstep_rc e2e_set_route_id(posting_bench *bench, uint8_t channel, uint8_t kind, const char *value) {
    uint8_t val_len = 0;
    uint32_t total = 0;
    editorial_route_ids_set req;
    if (!e2e_u8(strlen(value), &val_len) || !e2e_u32(sizeof req + val_len, &total)) return EVSTEP_ARG;
    memset(&req, 0, sizeof req);
    req.channel = channel;
    req.id_count = 1u;
    req.kinds[0] = kind;
    req.len_0 = val_len;
    memcpy(e2e_buf, &req, sizeof req);
    memcpy(e2e_buf + sizeof req, value, val_len);
    return posting_bench_step(bench, EDITORIAL_ROUTE_IDS_SET, e2e_buf, total);
}

evstep_rc e2e_set_image_base(posting_bench *bench, const char *base_url) {
    uint16_t base_len = 0;
    uint32_t total = 0;
    editorial_image_base_set req;
    if (!e2e_u16(strlen(base_url), &base_len) || !e2e_u32(sizeof req + base_len, &total)) return EVSTEP_ARG;
    memset(&req, 0, sizeof req);
    req.base_bytes = base_len;
    memcpy(e2e_buf, &req, sizeof req);
    memcpy(e2e_buf + sizeof req, base_url, base_len);
    return posting_bench_step(bench, EDITORIAL_IMAGE_BASE_SET, e2e_buf, total);
}

evstep_rc e2e_set_route(posting_bench *bench, uint16_t route_id, uint8_t channel, const char *lang) {
    editorial_route_set req = {.route_id = route_id, .channel = channel, .brand = 1u,
                               .kind_mask = 1u, .enabled = 1u};
    memcpy(req.lang, lang, EDITORIAL_LANG_BYTES);
    return posting_bench_step(bench, EDITORIAL_ROUTE_SET, &req, sizeof req);
}

evstep_rc e2e_set_image_prefix(posting_bench *bench, uint8_t channel, const char *prefix) {
    editorial_image_form_set form = {.channel = channel};
    uint32_t total = 0;
    size_t len = strlen(prefix);
    if (len > EDITORIAL_IMAGE_PREFIX_MAX || !e2e_u32(sizeof form + len, &total)) return EVSTEP_ARG;
    memcpy(&form.prefix_bytes, &len, sizeof form.prefix_bytes);
    memcpy(e2e_buf, &form, sizeof form);
    memcpy(e2e_buf + sizeof form, prefix, len);
    return posting_bench_step(bench, EDITORIAL_IMAGE_FORM_SET, e2e_buf, total);
}

evstep_rc e2e_set_route_story(posting_bench *bench, uint16_t route_id, uint8_t channel, uint8_t story) {
    editorial_route_story_set req = {.route_id = route_id, .channel = channel, .story = story};
    return posting_bench_step(bench, EDITORIAL_ROUTE_STORY_SET, &req, sizeof req);
}

evstep_rc e2e_set_switch(posting_bench *bench, uint8_t channel, uint8_t enabled) {
    channels_switch_set req = {.person = 9u, .channel = channel, .enabled = enabled};
    return posting_bench_step(bench, CHANNELS_SWITCH_SET, &req, sizeof req);
}

static bool fill_image_row(const char *variant, const char *url, uint16_t order, calendar_image_row *row) {
    uint8_t var_len = 0;
    uint16_t url_len = 0;
    if (!e2e_u8(strlen(variant), &var_len) || !e2e_u16(strlen(url), &url_len)) return false;
    memset(row, 0, sizeof *row);
    row->order = order;
    row->var_len = var_len;
    row->url_len = url_len;
    memcpy(row->variant, variant, var_len);
    memcpy(row->url, url, url_len);
    return true;
}

evstep_rc e2e_seed_event_images(posting_bench *bench, uint32_t num, const e2e_image_spec *rows, uint8_t count) {
    calendar_event_images_set head;
    uint32_t total = 0;
    if (rows == NULL || count == 0u || count > CALENDAR_IMAGES_MAX) return EVSTEP_ARG;
    if (!e2e_u32(sizeof head + (size_t)count * sizeof(calendar_image_row), &total)) return EVSTEP_ARG;
    memset(&head, 0, sizeof head);
    posting_bench_id(head.event_id, 0x20u, num);
    head.count = count;
    memcpy(e2e_buf, &head, sizeof head);
    for (uint8_t idx = 0; idx < count; idx++) {
        calendar_image_row row;
        if (!fill_image_row(rows[idx].variant, rows[idx].url, idx, &row)) return EVSTEP_ARG;
        memcpy(e2e_buf + sizeof head + (size_t)idx * sizeof row, &row, sizeof row);
    }
    return posting_bench_routed(bench, POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, e2e_buf, total);
}

evstep_rc e2e_seed_event_image(posting_bench *bench, uint32_t num, const char *variant, const char *url) {
    e2e_image_spec row = {.variant = variant, .url = url};
    return e2e_seed_event_images(bench, num, &row, 1u);
}

static uint8_t image_total_of(const e2e_post_spec *spec) {
    if (spec->image_count > 0u && spec->variants != NULL) return spec->image_count;
    return spec->has_image != 0u && spec->variant != NULL ? 1u : 0u;
}

static const char *variant_at(const e2e_post_spec *spec, uint8_t index) {
    if (spec->image_count > 0u && spec->variants != NULL) return spec->variants[index];
    return spec->variant;
}

static void fill_draft_images(const e2e_post_spec *spec, editorial_draft_wanted *req) {
    uint8_t total = image_total_of(spec);
    for (uint8_t index = 0; index < total; index++) {
        const char *variant = variant_at(spec, index);
        size_t vlen = strlen(variant);
        if (vlen > EDITORIAL_IMAGE_NAME_BYTES) vlen = EDITORIAL_IMAGE_NAME_BYTES;
        memcpy(req->images + (size_t)index * EDITORIAL_IMAGE_NAME_BYTES, variant, vlen);
    }
    req->image_count = total;
}

static void fill_draft_req(const e2e_post_spec *spec, uint16_t text_len, editorial_draft_wanted *req) {
    memset(req, 0, sizeof *req);
    posting_bench_id(req->post_id, 0x10u, spec->num);
    posting_bench_id(req->event_id, 0x20u, spec->event_num != 0 ? spec->event_num : spec->num);
    req->event_start_utc = POSTING_BENCH_START_UTC + (int64_t)(spec->event_after_s != 0 ? spec->event_after_s : 7200u);
    req->revision = 1u;
    req->text_bytes = text_len;
    req->channel = spec->channel;
    req->brand = 1u;
    req->lang[0] = 'e';
    req->lang[1] = 'n';
    req->origin = 1u;
    req->actor = 1u;
    fill_draft_images(spec, req);
}

evstep_rc e2e_send_draft(posting_bench *bench, const e2e_post_spec *spec) {
    editorial_draft_wanted req;
    uint16_t text_len = 0;
    uint32_t total = 0;
    if (!e2e_u16(strlen(spec->text), &text_len) || !e2e_u32(sizeof req + text_len, &total)) return EVSTEP_ARG;
    fill_draft_req(spec, text_len, &req);
    memcpy(e2e_buf, &req, sizeof req);
    memcpy(e2e_buf + sizeof req, spec->text, text_len);
    return posting_bench_step(bench, EDITORIAL_DRAFT_WANTED, e2e_buf, total);
}

static evstep_rc approve_post_spec(posting_bench *bench, const e2e_post_spec *spec) {
    editorial_approve_wanted app;
    memset(&app, 0, sizeof app);
    posting_bench_id(app.post_id, 0x10u, spec->num);
    app.revision = 1u;
    app.person = 9u;
    app.actor = 2u;
    if (!posting_bench_approval_hash(bench, app.post_id, app.content_hash)) return EVSTEP_ARG;
    return posting_bench_approve_ex(bench, &app);
}

static evstep_rc schedule_post_spec(posting_bench *bench, const e2e_post_spec *spec) {
    editorial_schedule_wanted sched;
    memset(&sched, 0, sizeof sched);
    posting_bench_id(sched.post_id, 0x10u, spec->num);
    sched.due_utc = spec->due_utc;
    sched.revision = 1u;
    sched.channel = spec->channel;
    sched.actor = 1u;
    return posting_bench_step(bench, EDITORIAL_SCHEDULE_WANTED, &sched, sizeof sched);
}

evstep_rc e2e_schedule_to_due(posting_bench *bench, const e2e_post_spec *spec) {
    evstep_rc res = e2e_send_draft(bench, spec);
    if (res != EVSTEP_DONE) return res;
    res = approve_post_spec(bench, spec);
    if (res != EVSTEP_DONE) return res;
    res = schedule_post_spec(bench, spec);
    if (res != EVSTEP_DONE) return res;
    return e2e_tick_kind(bench, EDITORIAL_CLOCK_TICK, 100u);
}

evstep_rc e2e_tick_kind(posting_bench *bench, uint16_t kind, uint32_t advance_s) {
    clock_tick tick;
    simclock_advance(&bench->clock, (uint64_t)advance_s * 1000u);
    bench->tick_at_s += advance_s;
    memset(&tick, 0, sizeof tick);
    tick.at_s = bench->tick_at_s;
    tick.missed = advance_s > 0u ? advance_s - 1u : 0u;
    return posting_bench_step(bench, kind, &tick, sizeof tick);
}

static evstep_rc tick_channels_twice(posting_bench *bench, uint32_t advance_s) {
    evstep_rc res = e2e_tick_kind(bench, CHANNELS_CLOCK_TICK, advance_s);
    if (res != EVSTEP_DONE) return res;
    return e2e_tick_kind(bench, CHANNELS_CLOCK_TICK, 1u);
}

static bool token_is_asked(const posting_bench *bench) {
    return chan_sync_refresh_flying(posting_bench_sync(bench));
}

evstep_rc e2e_give_token(posting_bench *bench) {
    outcall_answered answer = {.go_seq = e2e_latest_go_seq(bench, CHANNELS_SERVICE_BUSINESS), .status = 200u,
                               .exchanged = 1u, .captured = 1u, .plain_count = 1u, .plain_state = {1u},
                               .plain_number = {3599u}};
    if (!token_is_asked(bench) || answer.go_seq == 0) return EVSTEP_ARG;
    return posting_bench_step(bench, CHANNELS_OUTCALL_ANSWERED, &answer, sizeof answer);
}

evstep_rc e2e_tick_channels(posting_bench *bench, uint32_t advance_s) {
    evstep_rc res = tick_channels_twice(bench, advance_s);
    if (res != EVSTEP_DONE || !token_is_asked(bench)) return res;
    res = e2e_give_token(bench);
    return res == EVSTEP_DONE ? tick_channels_twice(bench, 1u) : res;
}

evstep_rc e2e_tick_channels_only(posting_bench *bench, uint32_t advance_s) {
    return tick_channels_twice(bench, advance_s);
}

void e2e_drain_editorial(posting_bench *bench, uint32_t ticks) {
    for (uint32_t idx = 0; idx < ticks; idx++) rigor_require(e2e_tick_kind(bench, EDITORIAL_CLOCK_TICK, 1u) == EVSTEP_DONE);
}

uint64_t e2e_latest_go_seq(const posting_bench *bench, uint16_t service) {
    uint32_t offset = 0;
    uint64_t found = 0;
    rawfile_record rec;
    outcall_go item;
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (rec.head.kind == CHANNELS_OUTCALL_GO && rec.head.len == sizeof item) {
            memcpy(&item, rec.payload, sizeof item);
            if (service == 0 || item.service == service) found = rec.head.seq;
        }
        offset += rec.size;
    }
    return found;
}

evstep_rc e2e_answer_latest_go(posting_bench *bench, const e2e_answer_spec *spec) {
    outcall_answered ans;
    uint32_t body_len = 0;
    uint32_t total = 0;
    uint64_t go_seq = e2e_latest_go_seq(bench, 0);
    if (go_seq == 0 || !e2e_u32(spec->body != NULL ? strlen(spec->body) : 0u, &body_len)) return EVSTEP_ARG;
    if (!e2e_u32(sizeof ans + body_len, &total)) return EVSTEP_ARG;
    memset(&ans, 0, sizeof ans);
    ans.go_seq = go_seq;
    ans.status = spec->status;
    ans.outcome = spec->outcome;
    ans.exchanged = spec->exchanged;
    ans.body_bytes = body_len;
    memcpy(e2e_buf, &ans, sizeof ans);
    if (body_len > 0) memcpy(e2e_buf + sizeof ans, spec->body, body_len);
    return posting_bench_step(bench, CHANNELS_OUTCALL_ANSWERED, e2e_buf, total);
}

uint32_t e2e_count_token_calls(const posting_bench *bench) {
    uint32_t offset = 0;
    uint32_t found = 0;
    outcall_go item;
    rawfile_record rec;
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        offset += rec.size;
        if (rec.head.kind != CHANNELS_OUTCALL_GO || rec.head.len != sizeof item) continue;
        memcpy(&item, rec.payload, sizeof item);
        if (item.operation == CHANNELS_OP_TOKEN_REFRESH) found += 1u;
    }
    return found;
}

uint32_t e2e_area_count_either(const posting_bench *bench, uint16_t kind, uint16_t other) {
    uint32_t offset = 0;
    uint32_t found = 0;
    rawfile_record rec;
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (rec.head.kind == kind || rec.head.kind == other) found += 1u;
        offset += rec.size;
    }
    return found;
}

uint32_t e2e_area_count_kind(const posting_bench *bench, uint16_t kind) {
    return e2e_area_count_either(bench, kind, kind);
}

static bool bytes_contain(const unsigned char *hay, uint32_t hay_len, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0 || nlen > hay_len) return false;
    for (uint32_t idx = 0; idx + nlen <= hay_len; idx++) {
        if (memcmp(hay + idx, needle, nlen) == 0) return true;
    }
    return false;
}

static bool is_request(uint16_t kind) {
    return kind == CHANNELS_OUTCALL_REQUEST || kind == CHANNELS_OUTCALL_REQUEST_HEADERS;
}

uint32_t e2e_area_count_request_text(const posting_bench *bench, const char *needle) {
    uint32_t offset = 0;
    uint32_t found = 0;
    rawfile_record rec;
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (is_request(rec.head.kind) && bytes_contain(rec.payload, rec.head.len, needle)) found += 1u;
        offset += rec.size;
    }
    return found;
}

bool e2e_area_has_request_text(const posting_bench *bench, const char *needle) {
    uint32_t offset = 0;
    rawfile_record rec;
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (is_request(rec.head.kind) && bytes_contain(rec.payload, rec.head.len, needle)) return true;
        offset += rec.size;
    }
    return false;
}

bool e2e_area_has_alert(const posting_bench *bench, uint8_t channel, uint8_t reason) {
    uint32_t offset = 0;
    rawfile_record rec;
    channels_alert alert;
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (rec.head.kind == CHANNELS_ALERT && rec.head.len == sizeof alert) {
            memcpy(&alert, rec.payload, sizeof alert);
            if (alert.channel == channel && alert.reason == reason) return true;
        }
        offset += rec.size;
    }
    return false;
}

void e2e_pub_id_of(uint32_t num, uint32_t rev, uint8_t channel, uint8_t out_id[EDITORIAL_ID_BYTES]) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_bench_id(post_id, 0x10u, num);
    rigor_require(publications_key(post_id, rev, channel, out_id));
}
