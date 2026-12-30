#include <stddef.h>
#include <string.h>

#include "rt/require.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/shared/posting_content/tests/posting_content_alone.h"

enum {
    BENCH_AREA_BYTES = 4194304,
    BENCH_JOURNAL_BYTES = 8388608,
    BENCH_STEP_BYTES = 1048576,
    BENCH_LOG_BYTES = 2097152,
    BENCH_ROOM_BYTES = 32768
};

typedef struct bench_taken {
    uint16_t kind;
    uint16_t pad;
    uint32_t len;
    uint32_t offset;
    uint32_t reserved;
} bench_taken;

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_log[BENCH_LOG_BYTES];
static _Alignas(8) unsigned char bench_room[BENCH_ROOM_BYTES];
static posting_content_state bench_content_state;
static posting_content_state bench_content_initial;
static drafting_state bench_state;
static drafting_state bench_initial;
static rules_state bench_rules_state;
static rules_state bench_rules_initial;
static posts_state bench_posts_state;
static posts_state bench_posts_initial;
static drafting_scratch bench_scratch;
static evtest_kit kit;
static bench_taken taken_list[DRAFTING_BENCH_TAKEN_MAX];
static uint32_t taken_count;
static uint32_t log_used;
static int64_t bench_clock_us;
static bool bench_fold_only;

static uint32_t bench_posts_slot(posts_state *posts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t idx = 0u; idx < POSTS_CAP; idx++) {
        if (posts->entries[idx].state != 0u &&
            memcmp(posts->entries[idx].post_id, post_id, EDITORIAL_ID_BYTES) == 0) {
            return idx;
        }
    }
    if (posts->count >= POSTS_CAP) return POSTS_CAP;
    posts->count += 1u;
    return posts->count - 1u;
}

static void bench_posts_on_drafted(void *state, const ev_head *head, const unsigned char *payload) {
    posts_state *posts = state;
    editorial_post_drafted event;
    uint32_t slot;
    if (posts == NULL || payload == NULL || head->len < sizeof event) return;
    memcpy(&event, payload, sizeof event);
    if (event.text_bytes > EDITORIAL_TEXT_MAX || head->len - sizeof event < event.text_bytes) return;
    slot = bench_posts_slot(posts, event.post_id);
    if (slot == POSTS_CAP) return;
    memcpy(posts->entries[slot].post_id, event.post_id, EDITORIAL_ID_BYTES);
    posts->entries[slot].revision = event.revision;
    posts->entries[slot].channel = event.channel;
    posts->entries[slot].state = EDITORIAL_POST_DRAFT;
    posts->entries[slot].text_bytes = event.text_bytes;
    if (event.text_bytes > 0u) memcpy(posts->texts[slot], payload + sizeof event, event.text_bytes);
}

static void bench_posts_on_approved(void *state, const ev_head *head, const unsigned char *payload) {
    posts_state *posts = state;
    editorial_post_approved event;
    (void)head;
    if (posts == NULL || payload == NULL) return;
    memcpy(&event, payload, sizeof event);
    for (uint32_t idx = 0u; idx < POSTS_CAP; idx++) {
        if (posts->entries[idx].state != 0u &&
            memcmp(posts->entries[idx].post_id, event.post_id, EDITORIAL_ID_BYTES) == 0) {
            posts->entries[idx].state = EDITORIAL_POST_APPROVED_STATE;
            posts->entries[idx].revision = event.revision;
            return;
        }
    }
}

static void bench_posts_on_stale(void *state, const ev_head *head, const unsigned char *payload) {
    posts_state *posts = state;
    editorial_post_stale event;
    (void)head;
    if (posts == NULL || payload == NULL) return;
    memcpy(&event, payload, sizeof event);
    for (uint32_t idx = 0u; idx < POSTS_CAP; idx++) {
        if (posts->entries[idx].state != 0u &&
            memcmp(posts->entries[idx].post_id, event.post_id, EDITORIAL_ID_BYTES) == 0) {
            posts->entries[idx].state = EDITORIAL_POST_STALE_STATE;
            posts->entries[idx].reason = event.reason;
            return;
        }
    }
}

static void bench_rules_on_any(void *state, const ev_head *head, const unsigned char *payload) {
    rigor_require(rules_fold(state, head, payload));
}

static const ev_fold bench_rules_folds[] = {
    {.kind = EDITORIAL_RULE_TERM_ADDED, .least = sizeof(editorial_rule_term),
     .entry = &editorial_rule_term_added_entry, .fold = bench_rules_on_any},
    {.kind = EDITORIAL_RULE_CADENCE_SET, .least = sizeof(editorial_rule_cadence_set),
     .entry = &editorial_rule_cadence_set_entry, .fold = bench_rules_on_any},
};

static const ev_fold bench_posts_folds[] = {
    {.kind = EDITORIAL_POST_DRAFTED, .least = sizeof(editorial_post_drafted),
     .entry = &editorial_post_drafted_entry, .fold = bench_posts_on_drafted},
    {.kind = EDITORIAL_POST_APPROVED, .least = sizeof(editorial_post_approved),
     .entry = &editorial_post_approved_entry, .fold = bench_posts_on_approved},
    {.kind = EDITORIAL_POST_STALE, .least = sizeof(editorial_post_stale),
     .entry = &editorial_post_stale_entry, .fold = bench_posts_on_stale},
};

static const ev_selector bench_rules_sel[] = {
    {.name = "editorial.rules", .bytes = sizeof(rules_state),
     .folds = bench_rules_folds, .fold_count = sizeof bench_rules_folds / sizeof bench_rules_folds[0]},
};
static const ev_selector bench_posts_sel[] = {
    {.name = "editorial.posts", .bytes = sizeof(posts_state),
     .folds = bench_posts_folds, .fold_count = sizeof bench_posts_folds / sizeof bench_posts_folds[0]},
};
static const ev_module bench_rules_mod = {
    .name = "editorial.rules", .selectors = bench_rules_sel, .selector_count = 1, .state_bytes = sizeof(rules_state)};
static const ev_module bench_posts_mod = {
    .name = "editorial.posts", .selectors = bench_posts_sel, .selector_count = 1, .state_bytes = sizeof(posts_state)};

static const ev_instance bench_instances[] = {
    {.module = &drafting_module, .state = &bench_state, .initial = &bench_initial,
     .state_bytes = sizeof bench_state},
    {.module = &bench_rules_mod, .state = &bench_rules_state, .initial = &bench_rules_initial,
     .state_bytes = sizeof bench_rules_state},
    {.module = &bench_posts_mod, .state = &bench_posts_state, .initial = &bench_posts_initial,
     .state_bytes = sizeof bench_posts_state},
};

static const ev_instance bench_shared[] = {
    {.module = &posting_content_alone, .state = &bench_content_state, .initial = &bench_content_initial,
     .state_bytes = sizeof bench_content_state},
};

static const ev_subsystem bench_subsystem = {
    .name = "editorial", .catalog = &editorial_catalog, .instances = bench_instances,
    .instance_count = 3,
};

static const ev_kind_ref bench_inputs[] = {
    {.kind = EDITORIAL_CLOCK_TICK, .entry = &clock_tick_entry},
    {.kind = EDITORIAL_ROUTE_SET, .entry = &editorial_route_set_entry},
    {.kind = EDITORIAL_ROUTE_STORY_SET, .entry = &editorial_route_story_set_entry},
    {.kind = EDITORIAL_CHANNEL_SET, .entry = &editorial_channel_set_entry},
    {.kind = EDITORIAL_PLANNING_WINDOW_SET, .entry = &editorial_planning_window_set_entry},
    {.kind = EDITORIAL_ROUTE_FORM_SET, .entry = &editorial_route_form_set_entry},
    {.kind = EDITORIAL_RULE_ZONE_SET, .entry = &editorial_rule_zone_set_entry},
    {.kind = EDITORIAL_CHANNEL_DESC, .entry = &editorial_channel_desc_entry},
    {.kind = EDITORIAL_RULE_TERM_ADDED, .entry = &editorial_rule_term_added_entry},
    {.kind = EDITORIAL_RULE_CADENCE_SET, .entry = &editorial_rule_cadence_set_entry},
};

static bool open_kit(void) {
    evtest_config config = {
        .system_name = "posting", .subsystem = &bench_subsystem, .foreign = &posting_foreign,
        .shared = bench_shared, .shared_count = 1,
        .module = "editorial.drafting", .area = bench_area, .area_bytes = sizeof bench_area,
        .scratch = &bench_scratch, .scratch_bytes = sizeof bench_scratch,
        .system_number = DRAFTING_BENCH_SYSTEM};
    evtest_kit_config extra = {
        .journal = bench_journal, .journal_bytes = sizeof bench_journal,
        .step_bytes = BENCH_STEP_BYTES, .inputs = bench_inputs,
        .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    posting_content_alone_open();
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool drafting_bench_open(void) {
    static bool opened;
    drafting_init(&bench_initial);
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    if (!opened) return false;
    drafting_bench_set_source(0);
    kit.journal_used = 0;
    bench_fold_only = false;
    drafting_bench_forget();
    bench_clock_us = (int64_t)DRAFTING_BENCH_START_UTC * DRAFTING_BENCH_SECOND;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

void drafting_bench_set_time(int64_t utc_s) { bench_clock_us = utc_s * DRAFTING_BENCH_SECOND; }
void drafting_bench_set_time_us(int64_t time_us) { bench_clock_us = time_us; }
void drafting_bench_set_source(uint64_t source_seq) { evtest_set_source(&kit.bench, source_seq); }
void drafting_bench_advance(int64_t seconds) { bench_clock_us += seconds * DRAFTING_BENCH_SECOND; }
void drafting_bench_forget(void) { taken_count = 0; log_used = 0; }
const drafting_state *drafting_bench_state(void) { return evtest_state(&kit.bench, "editorial.drafting", NULL); }

const posting_content_state *drafting_bench_places(void) { return evtest_state(&kit.bench, "posting.content", NULL); }

draft_form_aim drafting_bench_aim(uint8_t channel, const char lang[2]) {
    return (draft_form_aim){.channel = channel, .lang = {lang[0], lang[1]}};
}

static uint8_t bench_u8(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t byte = 0;
    memcpy(&byte, &masked, sizeof byte);
    return byte;
}

static uint16_t bench_u16_size(size_t value) {
    uint16_t result = 0;
    if (value > UINT16_MAX) return UINT16_MAX;
    memcpy(&result, &value, sizeof result);
    return result;
}

static uint32_t bench_u32_size(size_t value) {
    uint32_t result = 0;
    if (value > UINT32_MAX) return UINT32_MAX;
    memcpy(&result, &value, sizeof result);
    return result;
}

void drafting_bench_event_id(uint8_t out[16], uint32_t num) {
    memset(out, 0, 16);
    out[0] = 0xE1u;
    out[12] = bench_u8(num >> 24);
    out[13] = bench_u8(num >> 16);
    out[14] = bench_u8(num >> 8);
    out[15] = bench_u8(num);
}

bool drafting_bench_restart(void) {
    static uint64_t starts;
    starts += 1u;
    return evtest_kit_start(&kit, starts, bench_clock_us) == EVTEST_OK;
}

bool drafting_bench_refold(void) { return evtest_kit_refold(&kit) == EVTEST_OK; }

static void record_outputs(void) {
    uint32_t count = evtest_output_count(&kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&kit.bench, index, &head, &payload)) continue;
        if (taken_count >= DRAFTING_BENCH_TAKEN_MAX || head.len > BENCH_LOG_BYTES - log_used) continue;
        taken_list[taken_count] = (bench_taken){.kind = head.kind, .len = head.len, .offset = log_used};
        if (head.len > 0) memcpy(bench_log + log_used, payload, head.len);
        log_used += (head.len + 7u) & ~7u;
        taken_count += 1u;
    }
}

evtest_rc drafting_bench_fold(uint16_t kind, const void *payload, uint32_t len, bool stored) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_clock_us,
                          .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

void drafting_bench_set_fold_only(bool fold_only) {
    bench_fold_only = fold_only;
}

evtest_rc drafting_bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_clock_us,
                          .stored = false};
    evtest_rc result;
    if (bench_fold_only) return drafting_bench_fold(kind, payload, len, false);
    result = evtest_kit_step(&kit, &event);
    if (result == EVTEST_OK) record_outputs();
    return result;
}

evtest_rc drafting_bench_deliver(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_clock_us,
                          .stored = true};
    evtest_rc result;
    if (bench_fold_only) return drafting_bench_fold(kind, payload, len, true);
    result = evtest_kit_deliver(&kit, &event);
    if (result != EVTEST_OK) return result;
    record_outputs();
    return evtest_kit_fold_delivery(&kit, &event);
}

evtest_rc drafting_bench_enable_channel(uint8_t channel, uint8_t enabled, const char *name) {
    editorial_channel_set req;
    size_t len = strlen(name);
    if (len > EDITORIAL_CHANNEL_NAME_MAX) return EVTEST_ARG;
    memset(&req, 0, sizeof req);
    req.channel = channel;
    req.mode = EDITORIAL_MODE_API;
    req.enabled = enabled;
    req.lang_count = 1u;
    req.name_bytes = bench_u8(bench_u32_size(len));
    memcpy(bench_room, &req, sizeof req);
    memcpy(bench_room + sizeof req, name, len);
    return drafting_bench_step(EDITORIAL_CHANNEL_SET, bench_room, bench_u32_size(sizeof req + len));
}

evtest_rc drafting_bench_set_route(const drafting_bench_route *route) {
    editorial_route_set req;
    memset(&req, 0, sizeof req);
    req.route_id = route->route_id;
    req.channel = route->channel;
    req.brand = route->brand;
    req.kind_mask = route->kind_mask;
    req.enabled = route->enabled;
    req.flags = route->flags;
    memcpy(req.lang, route->lang, 2u);
    return drafting_bench_step(EDITORIAL_ROUTE_SET, &req, sizeof req);
}

evtest_rc drafting_bench_set_route_story(uint16_t route_id, uint8_t channel, uint8_t story) {
    editorial_route_story_set req = {.route_id = route_id, .channel = channel, .story = story};
    return drafting_bench_step(EDITORIAL_ROUTE_STORY_SET, &req, sizeof req);
}

evtest_rc drafting_bench_set_window(uint16_t days_before) {
    editorial_planning_window_set req = {.days_before = days_before};
    return drafting_bench_step(EDITORIAL_PLANNING_WINDOW_SET, &req, sizeof req);
}

evtest_rc drafting_bench_set_form(const editorial_route_form_set *form) {
    return drafting_bench_step(EDITORIAL_ROUTE_FORM_SET, form, sizeof *form);
}

evtest_rc drafting_bench_set_zone(void) {
    editorial_rule_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 10800, .dst_start_month = 3,
                                    .dst_start_hour_utc = 1, .dst_end_month = 10, .dst_end_hour_utc = 1};
    return drafting_bench_step(EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone);
}

evtest_rc drafting_bench_describe_channel(const editorial_channel_desc *desc) {
    return drafting_bench_step(EDITORIAL_CHANNEL_DESC, desc, sizeof *desc);
}

evtest_rc drafting_bench_put_event(const calendar_event_set *event) {
    return drafting_bench_deliver(POSTING_FOREIGN_CALENDAR_EVENT_SET, event, sizeof *event);
}

static evtest_rc put_event_text(uint16_t kind, const uint8_t event_id[16], const char *text) {
    calendar_put_name req;
    size_t len = strlen(text);
    if (len > CALENDAR_TEXT_MAX) return EVTEST_ARG;
    memset(&req, 0, sizeof req);
    memcpy(req.event_id, event_id, 16);
    req.text_bytes = bench_u16_size(len);
    memcpy(bench_room, &req, sizeof req);
    if (len > 0) memcpy(bench_room + sizeof req, text, len);
    return drafting_bench_deliver(kind, bench_room, bench_u32_size(sizeof req + len));
}

evtest_rc drafting_bench_put_name(const uint8_t event_id[16], const char *name) {
    return put_event_text(POSTING_FOREIGN_CALENDAR_EVENT_NAMED, event_id, name);
}

evtest_rc drafting_bench_put_slug(const uint8_t event_id[16], const char *slug) {
    return put_event_text(POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, event_id, slug);
}

evtest_rc drafting_bench_remove_event(const uint8_t event_id[16]) {
    calendar_drop_event req;
    memcpy(req.event_id, event_id, 16);
    return drafting_bench_deliver(POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, &req, sizeof req);
}

static void append_part(const char *src, uint32_t *offset, uint16_t *len_out) {
    size_t len = src == NULL ? 0 : strlen(src);
    *len_out = bench_u16_size(len);
    if (len > 0) memcpy(bench_room + *offset, src, len);
    *offset += bench_u32_size(len);
}

evtest_rc drafting_bench_put_content(const uint8_t event_id[16], const drafting_bench_content *content) {
    calendar_event_content_set req;
    uint32_t offset = sizeof req;
    memset(&req, 0, sizeof req);
    memcpy(req.event_id, event_id, 16);
    append_part(content->djs, &offset, &req.djs_bytes);
    append_part(content->description_en, &offset, &req.description_en_bytes);
    append_part(content->description_bg, &offset, &req.description_bg_bytes);
    append_part(content->short_en, &offset, &req.short_description_en_bytes);
    append_part(content->short_bg, &offset, &req.short_description_bg_bytes);
    append_part(content->dress_en, &offset, &req.dress_code_bytes);
    append_part(content->dress_bg, &offset, &req.dress_code_bg_bytes);
    req.cut_fields = content->cut_fields;
    memcpy(bench_room, &req, sizeof req);
    return drafting_bench_deliver(POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, bench_room, offset);
}

evtest_rc drafting_bench_put_tickets(const uint8_t event_id[16], const calendar_ticket_row *rows,
                                     uint8_t count, uint8_t cut) {
    calendar_event_tickets_set req;
    uint32_t body = (uint32_t)count * CALENDAR_TICKET_ROW_BYTES;
    memset(&req, 0, sizeof req);
    memcpy(req.event_id, event_id, 16);
    req.count = count;
    req.cut = cut;
    memcpy(bench_room, &req, sizeof req);
    if (body > 0) memcpy(bench_room + sizeof req, rows, body);
    return drafting_bench_deliver(POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET, bench_room,
                                  bench_u32_size(sizeof req) + body);
}

evtest_rc drafting_bench_put_images(const uint8_t event_id[16], const calendar_image_row *rows,
                                    uint8_t count, uint8_t cut) {
    calendar_event_images_set req;
    uint32_t body = (uint32_t)count * CALENDAR_IMAGE_ROW_BYTES;
    memset(&req, 0, sizeof req);
    memcpy(req.event_id, event_id, 16);
    req.count = count;
    req.cut = cut;
    memcpy(bench_room, &req, sizeof req);
    if (body > 0) memcpy(bench_room + sizeof req, rows, body);
    return drafting_bench_deliver(POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, bench_room,
                                  bench_u32_size(sizeof req) + body);
}

evtest_rc drafting_bench_tick(uint32_t at_s) {
    clock_tick tick;
    memset(&tick, 0, sizeof tick);
    tick.at_s = at_s;
    return drafting_bench_step(EDITORIAL_CLOCK_TICK, &tick, sizeof tick);
}

uint32_t drafting_bench_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < taken_count; index++) {
        if (taken_list[index].kind == kind) found += 1u;
    }
    return found;
}

uint32_t drafting_bench_total(void) { return taken_count; }

const unsigned char *drafting_bench_record(uint16_t kind, uint32_t nth, uint32_t *len) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < taken_count; index++) {
        if (taken_list[index].kind != kind) continue;
        if (seen == nth) {
            if (len != NULL) *len = taken_list[index].len;
            return bench_log + taken_list[index].offset;
        }
        seen += 1u;
    }
    return NULL;
}

bool drafting_bench_read_draft(uint16_t kind, uint32_t nth, drafting_bench_draft_view *view) {
    uint32_t total = 0;
    const unsigned char *raw = drafting_bench_record(kind, nth, &total);
    if (view == NULL || raw == NULL || total < sizeof view->req) return false;
    memcpy(&view->req, raw, sizeof view->req);
    view->text = (const char *)(raw + sizeof view->req);
    view->text_len = total - bench_u32_size(sizeof view->req);
    return true;
}

static bool fold_emitted_kind(uint16_t kind) {
    static drafting_bench_draft_view view;
    editorial_post_drafted fact;
    for (uint32_t nth = 0; drafting_bench_read_draft(kind, nth, &view); nth++) {
        memcpy(&fact, &view.req, sizeof fact);
        memcpy(bench_room, &fact, sizeof fact);
        if (view.text_len > 0) memcpy(bench_room + sizeof fact, view.text, view.text_len);
        if (drafting_bench_fold(EDITORIAL_POST_DRAFTED, bench_room,
                                bench_u32_size(sizeof fact) + view.text_len, true) != EVTEST_OK) return false;
    }
    return true;
}

bool drafting_bench_fold_emitted_drafts(void) {
    return fold_emitted_kind(EDITORIAL_DRAFT_WANTED) && fold_emitted_kind(EDITORIAL_EDIT_WANTED);
}
