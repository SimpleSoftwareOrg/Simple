#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/posting_system.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "tools/postshadow/tests/postshadow_test_kit.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { KIT_FILES = 4, KIT_POST_ROUTES = 40, KIT_AREA_BYTES = POSTSHADOW_GROUP_BYTES + RAWFILE_COMMIT_BYTES,
       KIT_WINDOWS = 9 };

static const ev_system *const kit_only_systems[1] = {&posting_system};
static const ev_application kit_only_app = {.name = "posting", .systems = kit_only_systems, .system_count = 1};
static const char kit_log_name[] = "events";

static simfs_t kit_fs;
static _Alignas(16) unsigned char kit_fs_storage[POSTSHADOW_KIT_FS_BYTES];
static _Alignas(16) unsigned char kit_area_bytes[KIT_AREA_BYTES];
static _Alignas(16) unsigned char kit_window_bytes[KIT_WINDOWS * POSTSHADOW_WINDOW_BYTES];
static _Alignas(16) unsigned char kit_scratch[POSTSHADOW_SCRATCH_BYTES];
static _Alignas(16) unsigned char kit_payload[EDITORIAL_DRAFT_WANTED_BYTES + EDITORIAL_TEXT_MAX];
static _Alignas(16) unsigned char kit_read_buf[POSTSHADOW_KIT_LOG_BUF_BYTES];
static _Alignas(8) evplan_kind kit_kinds[POSTSHADOW_KINDS_CAP];
static _Alignas(8) evplan_ref kit_refs[POSTSHADOW_REFS_CAP];
static _Alignas(8) evplan_instance kit_instances[POSTSHADOW_INSTANCES_CAP];
static evplan kit_plan;
static evlink kit_links;
static rawfile kit_file;
static rawfile_guard kit_guard;
static simclock_t kit_clock;
static postshadow_work kit_work;
static uint64_t kit_next_seq;
static uint64_t kit_venue_seq;
static bool kit_file_open;
static uint16_t kit_posting_at;
static uint16_t kit_venue_at;
static const evreplay_config *kit_house;

void postshadow_kit_event_id(uint8_t tag, uint8_t out_id[EDITORIAL_ID_BYTES]) {
    memset(out_id, 0, EDITORIAL_ID_BYTES);
    out_id[0] = 0x20u;
    out_id[15] = tag;
}

void postshadow_kit_event_hex(uint8_t tag, char out_hex[EDITORIAL_ID_BYTES * 2 + 1]) {
    static const char digits[] = "0123456789abcdef";
    uint8_t raw[EDITORIAL_ID_BYTES];
    postshadow_kit_event_id(tag, raw);
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        out_hex[index * 2] = digits[(raw[index] >> 4) & 0x0fu];
        out_hex[index * 2 + 1] = digits[raw[index] & 0x0fu];
    }
    out_hex[EDITORIAL_ID_BYTES * 2] = '\0';
}

static void kit_post_id(const postshadow_kit_draft *spec, uint8_t out_id[EDITORIAL_ID_BYTES]) {
    memset(out_id, 0, EDITORIAL_ID_BYTES);
    out_id[0] = 0x10u;
    out_id[12] = spec->channel;
    out_id[13] = (uint8_t)spec->lang[0];
    out_id[14] = (uint8_t)spec->lang[1];
    out_id[15] = spec->post_id_tag != 0u ? spec->post_id_tag : spec->event_tag;
}

static int64_t kit_now_us(void) {
    ports_wall_time_t wall;
    if (simclock_wall_now(&kit_clock, &wall) != PORTS_WALL_OK) return 0;
    return wall.sec * 1000000 + (int64_t)wall.ms * 1000;
}

static bool kit_write_open_group(void) {
    uint32_t body_len = evlink_body(&kit_links, kit_window_bytes, POSTSHADOW_WINDOW_BYTES);
    ev_bytes data = {.bytes = kit_window_bytes, .len = body_len, .reserved = 0};
    uint32_t size;
    if (body_len == 0) return false;
    size = rawfile_put_body(kit_area_bytes, POSTSHADOW_GROUP_BYTES, RAWFILE_OPEN, data);
    if (size == 0) return false;
    if (rawfile_commit(&kit_file, kit_area_bytes, size, KIT_AREA_BYTES) != RAWFILE_OK) return false;
    memset(kit_area_bytes, 0, KIT_AREA_BYTES);
    return true;
}

static const evstep_engine *kit_engine(void) {
    static evstep_engine engine;
    engine = (evstep_engine){.plan = &kit_plan, .scratch = kit_scratch, .scratch_bytes = sizeof kit_scratch, .check_states = false};
    if (kit_house == NULL) return &engine;
    engine.scratch = kit_house->scratch;
    engine.scratch_bytes = kit_house->scratch_bytes;
    return &engine;
}

static bool kit_step(uint16_t kind, const void *payload, uint32_t len) {
    evstep_area area = {.bytes = kit_area_bytes, .used = 0, .cap = POSTSHADOW_GROUP_BYTES};
    evstep_input input = {.system = kit_posting_at, .stored = false, .origin = NULL,
                          .head = {.len = len, .kind = kind, .seq = kit_next_seq, .time_us = kit_now_us()},
                          .payload = payload};
    evstep_result result;
    evstep_rc status;
    memset(kit_area_bytes, 0, KIT_AREA_BYTES);
    status = evstep_run(kit_engine(), &input, &area, &result);
    if (status != EVSTEP_DONE && status != EVSTEP_REFUSED) return false;
    kit_next_seq = result.next_seq;
    return rawfile_commit(&kit_file, kit_area_bytes, result.bytes, KIT_AREA_BYTES) == RAWFILE_OK;
}

static ports_random_err_t postshadow_kit_rand_fill(void *ctx, void *buf, size_t len) {
    unsigned char *dst = buf;
    (void)ctx;
    if (len == 0) return PORTS_RANDOM_OK;
    if (dst == NULL) return PORTS_RANDOM_E_ARG;
    for (size_t index = 0; index < len; index++) {
        dst[index] = (unsigned char)((index + 0x5au) & 0xffu);
    }
    return PORTS_RANDOM_OK;
}

static const ports_random_ops_t kit_rand_ops = {postshadow_kit_rand_fill};

static bool postshadow_kit_visit(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

static bool kit_open_rawfile(void) {
    rawfile_open_args open_args;
    rawfile_opened opened;
    memset(&open_args, 0, sizeof open_args);
    open_args.files = simfs_port(&kit_fs);
    open_args.random = (ports_random_t){&kit_rand_ops, NULL};
    open_args.name = core_str_from_cstr(kit_log_name);
    open_args.guard = &kit_guard;
    open_args.group_max = POSTSHADOW_GROUP_BYTES;
    open_args.buffer = kit_area_bytes;
    open_args.buffer_bytes = KIT_AREA_BYTES;
    open_args.visit = postshadow_kit_visit;
    return rawfile_open(&kit_file, &open_args, &opened) == RAWFILE_OK;
}

static bool kit_prepare_open(void) {
    postshadow_kit_close();
    if (!simfs_init(&kit_fs, (simfs_storage){kit_fs_storage, sizeof kit_fs_storage}, KIT_FILES, POSTSHADOW_KIT_DATA_BYTES)) {
        return false;
    }
    simclock_init(&kit_clock, 1000u);
    simclock_wall_set(&kit_clock, POSTSHADOW_KIT_BASE_UTC, 0u);
    kit_next_seq = 1u;
    kit_venue_seq = 1u;
    kit_guard.poisoned = false;
    return true;
}

static uint16_t kit_system_named(const ev_application *app, const char *name, uint16_t otherwise) {
    for (uint16_t index = 0; index < app->system_count; index++) {
        if (strcmp(app->systems[index]->name, name) == 0) return index;
    }
    return otherwise;
}

static evplan_tables kit_tables(void) {
    if (kit_house != NULL) return kit_house->tables;
    return (evplan_tables){kit_kinds, POSTSHADOW_KINDS_CAP, kit_refs, POSTSHADOW_REFS_CAP, kit_instances, POSTSHADOW_INSTANCES_CAP};
}

static bool kit_open_with_app(const ev_application *app, evwire_mode mode) {
    evwire_report wire;
    evplan_args plan_args = {.application = app, .mode = mode, .tables = kit_tables()};
    evlink_args link_args;
    if (app->system_count > KIT_WINDOWS || !kit_prepare_open()) return false;
    kit_posting_at = kit_system_named(app, posting_system.name, 0u);
    kit_venue_at = kit_system_named(app, "venue", 1u);
    if (evplan_build(&kit_plan, &plan_args, &wire) != EVPLAN_OK) return false;
    if (!kit_open_rawfile()) return false;
    kit_file_open = true;
    link_args = (evlink_args){&kit_plan, &kit_file, kit_window_bytes, POSTSHADOW_WINDOW_BYTES, false, NULL, 0};
    if (!evlink_init(&kit_links, &link_args) || evlink_begin(&kit_links) != EVLINK_OK) return false;
    return kit_write_open_group();
}

bool postshadow_kit_open_house(const evreplay_config *house) {
    kit_house = house;
    return kit_open_with_app(house->application, EVWIRE_STRICT);
}

bool postshadow_kit_open(void) {
    kit_house = NULL;
    return kit_open_with_app(postshadow_application(), EVWIRE_STRICT);
}

bool postshadow_kit_open_posting_only(void) {
    kit_house = NULL;
    return kit_open_with_app(&kit_only_app, EVWIRE_BENCH);
}

bool postshadow_kit_open_empty_fs(void) {
    postshadow_kit_close();
    return simfs_init(&kit_fs, (simfs_storage){kit_fs_storage, sizeof kit_fs_storage}, KIT_FILES, POSTSHADOW_KIT_DATA_BYTES);
}

void postshadow_kit_close(void) {
    if (kit_file_open) {
        rawfile_close(&kit_file);
        kit_file_open = false;
    }
}

bool postshadow_kit_finish_log(void) {
    postshadow_kit_close();
    return true;
}

static void fill_images(const postshadow_kit_draft *spec, editorial_draft_wanted *req) {
    memset(req->images, 0, sizeof req->images);
    req->image_count = spec->image_count;
    for (uint8_t index = 0; index < spec->image_count && index < EDITORIAL_IMAGES_MAX; index++) {
        size_t length = strlen(spec->images[index]);
        if (length > EDITORIAL_IMAGE_NAME_BYTES) length = EDITORIAL_IMAGE_NAME_BYTES;
        memcpy(req->images + (size_t)index * EDITORIAL_IMAGE_NAME_BYTES, spec->images[index], length);
    }
}

static bool send_draft_event(const postshadow_kit_draft *spec, uint16_t kind, uint32_t rev, const char *text) {
    editorial_draft_wanted req;
    size_t text_len = strlen(text);
    uint32_t total;
    memset(&req, 0, sizeof req);
    kit_post_id(spec, req.post_id);
    postshadow_kit_event_id(spec->event_tag, req.event_id);
    req.event_start_utc = spec->event_start_utc;
    req.revision = rev;
    req.editor = 0u;
    req.text_bytes = (uint16_t)text_len;
    req.channel = spec->channel;
    req.brand = 1u;
    req.lang[0] = spec->lang[0];
    req.lang[1] = spec->lang[1];
    req.origin = EDITORIAL_ORIGIN_SYSTEM;
    req.actor = EDITORIAL_ORIGIN_SYSTEM;
    fill_images(spec, &req);
    total = (uint32_t)(sizeof req + text_len);
    memcpy(kit_payload, &req, sizeof req);
    if (text_len > 0) memcpy(kit_payload + sizeof req, text, text_len);
    return kit_step(kind, kit_payload, total);
}

static bool send_schedule(const postshadow_kit_draft *spec, uint32_t rev) {
    editorial_schedule_wanted req;
    memset(&req, 0, sizeof req);
    kit_post_id(spec, req.post_id);
    req.due_utc = spec->due_utc;
    req.revision = rev;
    req.channel = spec->channel;
    req.actor = EDITORIAL_ORIGIN_PERSON;
    return kit_step(EDITORIAL_SCHEDULE_WANTED, &req, sizeof req);
}

static bool send_closing(const postshadow_kit_draft *spec, uint32_t rev) {
    if (spec->mark_stale) {
        editorial_stale_wanted req;
        memset(&req, 0, sizeof req);
        kit_post_id(spec, req.post_id);
        req.cause_event_seq = kit_next_seq;
        req.revision = rev;
        req.reason = EDITORIAL_STALE_EVENT_CHANGED;
        req.actor = EDITORIAL_ORIGIN_SYSTEM;
        return kit_step(EDITORIAL_STALE_WANTED, &req, sizeof req);
    }
    if (spec->reject || spec->withdraw) {
        editorial_note_wanted req;
        uint16_t kind = spec->reject ? EDITORIAL_REJECT_WANTED : EDITORIAL_WITHDRAW_WANTED;
        memset(&req, 0, sizeof req);
        kit_post_id(spec, req.post_id);
        req.revision = rev;
        req.person = 7u;
        req.reason = 1u;
        req.actor = EDITORIAL_ORIGIN_PERSON;
        req.sender = EDITORIAL_ORIGIN_PERSON;
        return kit_step(kind, &req, sizeof req);
    }
    return true;
}

static bool kit_commit_venue_event(uint16_t venue_kind, const void *payload, uint32_t len,
                                   rawfile_origin *origin) {
    evstep_area area = {.bytes = kit_area_bytes, .used = 0, .cap = POSTSHADOW_GROUP_BYTES};
    evstep_input venue_in = {.system = kit_venue_at, .stored = false, .origin = NULL,
                             .head = {.len = len, .kind = venue_kind, .seq = kit_venue_seq, .time_us = kit_now_us()},
                             .payload = payload};
    evstep_result res;
    rawfile_record rec;
    *origin = (rawfile_origin){.system = (uint16_t)(kit_venue_at + 1u), .seq = kit_venue_seq, .offset = rawfile_synced_end(&kit_file), .crc = 0};
    memset(kit_area_bytes, 0, KIT_AREA_BYTES);
    if (evstep_run(kit_engine(), &venue_in, &area, &res) != EVSTEP_DONE) return false;
    if (!rawfile_parse(kit_area_bytes + res.start, res.bytes, origin->offset, &rec)) return false;
    origin->crc = rec.crc;
    if (rawfile_commit(&kit_file, kit_area_bytes, res.bytes, KIT_AREA_BYTES) != RAWFILE_OK) return false;
    kit_venue_seq = res.next_seq;
    return true;
}

static bool kit_route_step(uint16_t venue_kind, uint16_t foreign_kind, const void *payload, uint32_t len) {
    evstep_area area = {.bytes = kit_area_bytes, .used = 0, .cap = POSTSHADOW_GROUP_BYTES};
    rawfile_origin origin;
    evstep_input post_in;
    evstep_result res;
    if (!kit_commit_venue_event(venue_kind, payload, len, &origin)) return false;
    post_in = (evstep_input){.system = kit_posting_at, .stored = false, .origin = &origin,
                             .head = {.len = len, .kind = foreign_kind, .seq = kit_next_seq, .time_us = kit_now_us()},
                             .payload = payload};
    memset(kit_area_bytes, 0, KIT_AREA_BYTES);
    if (evstep_run(kit_engine(), &post_in, &area, &res) != EVSTEP_DONE) return false;
    kit_next_seq = res.next_seq;
    return rawfile_commit(&kit_file, kit_area_bytes, res.bytes, KIT_AREA_BYTES) == RAWFILE_OK;
}

static const posting_content_state *kit_content(void) {
    uint32_t bytes = 0;
    return evplan_state(&kit_plan, kit_posting_at, evplan_selector_named(&kit_plan, kit_posting_at, "posting.content"), &bytes);
}

static bool kit_send_route_set(uint16_t route_id, uint8_t channel, const char lang[EDITORIAL_LANG_BYTES]) {
    editorial_route_set route;
    memset(&route, 0, sizeof route);
    route.route_id = route_id;
    route.channel = channel;
    route.brand = 1u;
    route.kind_mask = 1u;
    route.enabled = 1u;
    memcpy(route.lang, lang, EDITORIAL_LANG_BYTES);
    return kit_step(EDITORIAL_ROUTE_SET, &route, sizeof route);
}

static bool send_approve(const postshadow_kit_draft *spec, uint32_t rev) {
    editorial_approve_wanted req;
    calendar_event_set event;
    uint8_t event_id[EDITORIAL_ID_BYTES];
    memset(&req, 0, sizeof req);
    kit_post_id(spec, req.post_id);
    req.revision = rev;
    req.person = 7u;
    req.actor = EDITORIAL_ORIGIN_PERSON;
    postshadow_kit_event_id(spec->event_tag, event_id);
    event = posting_content_kit_event_fact(event_id, spec->event_start_utc);
    if (posting_content_kit_misses_event(kit_content(), req.post_id) &&
        !kit_route_step(CALENDAR_EVENT_SET, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event)) return false;
    if (!kit_send_route_set((uint16_t)(KIT_POST_ROUTES + spec->channel), spec->channel, spec->lang)) return false;
    if (!posting_content_kit_hash(kit_content(), req.post_id, req.content_hash)) return false;
    return kit_step(EDITORIAL_APPROVE_WANTED, &req, sizeof req);
}

bool postshadow_kit_add_draft(const postshadow_kit_draft *spec) {
    uint32_t rev = 1u;
    if (!send_draft_event(spec, EDITORIAL_DRAFT_WANTED, rev, spec->text)) return false;
    if (spec->edit_count > 0) {
        rev += 1u;
        if (!send_draft_event(spec, EDITORIAL_EDIT_WANTED, rev, spec->edit_text)) return false;
    }
    if ((spec->approve || spec->schedule) && !send_approve(spec, rev)) return false;
    if (spec->schedule && !send_schedule(spec, rev)) return false;
    return send_closing(spec, rev);
}

bool postshadow_kit_step_event(uint16_t kind, const void *payload, uint32_t length) {
    return kit_step(kind, payload, length);
}

bool postshadow_kit_route_and_hash(uint8_t channel, const char lang[EDITORIAL_LANG_BYTES],
                                   const uint8_t post_id[EDITORIAL_ID_BYTES],
                                   uint8_t out_hash[EDITORIAL_HASH_BYTES]) {
    if (!kit_send_route_set((uint16_t)(KIT_POST_ROUTES + channel), channel, lang)) return false;
    return posting_content_kit_hash(kit_content(), post_id, out_hash);
}

static bool kit_enable_channel_and_route(uint8_t channel, const char lang[EDITORIAL_LANG_BYTES]) {
    editorial_channel_set chan;
    const char *chan_name = postshadow_channel_name(channel);
    size_t name_len = strlen(chan_name);
    memset(&chan, 0, sizeof chan);
    chan.channel = channel;
    chan.mode = EDITORIAL_MODE_API;
    chan.enabled = 1u;
    chan.lang_count = 1u;
    chan.name_bytes = (uint8_t)name_len;
    memcpy(kit_payload, &chan, sizeof chan);
    memcpy(kit_payload + sizeof chan, chan_name, name_len);
    if (!kit_step(EDITORIAL_CHANNEL_SET, kit_payload, (uint32_t)(sizeof chan + name_len))) return false;
    return kit_send_route_set(1u, channel, lang);
}

static bool kit_route_calendar_content(uint8_t event_tag, const char *desc_en) {
    calendar_event_content_set body;
    size_t desc_len = strlen(desc_en);
    if (desc_len > CALENDAR_DESCRIPTION_EN_MAX) return false;
    memset(&body, 0, sizeof body);
    postshadow_kit_event_id(event_tag, body.event_id);
    body.description_en_bytes = (uint16_t)desc_len;
    memcpy(kit_payload, &body, sizeof body);
    if (desc_len > 0) memcpy(kit_payload + sizeof body, desc_en, desc_len);
    return kit_route_step(CALENDAR_EVENT_CONTENT_SET, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, kit_payload,
                          (uint32_t)(sizeof body + desc_len));
}

bool postshadow_kit_add_routed_calendar_draft(uint8_t event_tag, uint8_t channel,
                                              const char lang[EDITORIAL_LANG_BYTES], const char *desc_en) {
    calendar_event_set event;
    if (lang == NULL || desc_en == NULL) return false;
    if (!kit_enable_channel_and_route(channel, lang)) return false;
    if (!kit_route_calendar_content(event_tag, desc_en)) return false;
    memset(&event, 0, sizeof event);
    postshadow_kit_event_id(event_tag, event.event_id);
    event.start_utc = POSTSHADOW_KIT_BASE_UTC + 5 * 86400;
    event.end_utc = event.start_utc + 10800;
    event.brand = 1u;
    event.status = 1u;
    event.kind = 0u;
    return kit_route_step(CALENDAR_EVENT_SET, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

postshadow_log_source postshadow_kit_log_source(void) {
    return (postshadow_log_source){.files = simfs_port(&kit_fs), .file_name = core_str_from_cstr(kit_log_name), .house = kit_house};
}

postshadow_work *postshadow_kit_work(void) {
    return &kit_work;
}

uint64_t postshadow_kit_fs_fsyncs(void) {
    return simfs_fsyncs(&kit_fs);
}

uint32_t postshadow_kit_fs_crc(size_t *out_bytes) {
    ports_kfs_t files = simfs_port(&kit_fs);
    *out_bytes = 0;
    if (files.ops->read_all(files.ctx, core_str_from_cstr(kit_log_name),
                            kit_read_buf, sizeof kit_read_buf, out_bytes) != PORTS_KFS_OK) {
        return 0;
    }
    return rawfile_crc32c(kit_read_buf, *out_bytes);
}

static bool kit_sink_line(void *context, core_str_t line) {
    postshadow_kit_lines *lines = context;
    if (lines->count >= POSTSHADOW_KIT_MAX_LINES) return false;
    if (line.len + 1u > sizeof lines->data - lines->used) return false;
    if (line.len > 0) memcpy(lines->data + lines->used, line.ptr, line.len);
    lines->data[lines->used + line.len] = '\0';
    lines->offsets[lines->count] = lines->used;
    lines->lengths[lines->count] = line.len;
    lines->count += 1;
    lines->used += line.len + 1u;
    return true;
}

void postshadow_kit_lines_clear(postshadow_kit_lines *lines) {
    memset(lines, 0, sizeof *lines);
}

postshadow_sink postshadow_kit_lines_sink(postshadow_kit_lines *lines) {
    return (postshadow_sink){lines, kit_sink_line};
}

const char *postshadow_kit_line_at(const postshadow_kit_lines *lines, size_t index) {
    if (index >= lines->count) return "";
    return lines->data + lines->offsets[index];
}

bool postshadow_kit_lines_contain(const postshadow_kit_lines *lines, const char *needle) {
    core_str_t target = core_str_from_cstr(needle);
    for (size_t index = 0; index < lines->count; index++) {
        core_str_t hay = {lines->data + lines->offsets[index], lines->lengths[index]};
        if (core_str_find(hay, target) != CORE_NPOS) return true;
    }
    return false;
}
