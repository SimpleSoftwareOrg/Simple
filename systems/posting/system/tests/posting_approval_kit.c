#include "systems/posting/shared/posting_refusals/tests/posting_refusals_guard.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

#include <stdio.h>
#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { APPROVAL_KIT_ROOM = 16384, APPROVAL_KIT_CHANNELS = 5, APPROVAL_KIT_REPLY = 8192, APPROVAL_KIT_ROUNDS = 2 };

typedef struct approval_kit_place {
    const char *value;
    const char *other;
    uint8_t kind;
    uint8_t outcome_class;
    uint8_t reserved[6];
} approval_kit_place;

const char APPROVAL_KIT_BASE[] = "https://www.example.test/events/";
const char APPROVAL_KIT_OTHER_BASE[] = "https://www.example.test/shows/";
static const char APPROVAL_KIT_QUOTA[] = "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";

static const approval_kit_place approval_kit_places[APPROVAL_KIT_CHANNELS] = {
    {.value = "-1009998887776", .other = "-1005556667778", .kind = EDITORIAL_ROUTE_ID_CHAT, .outcome_class = 2},
    {.value = "member-000001", .other = "member-000002", .kind = EDITORIAL_ROUTE_ID_MEMBER, .outcome_class = 2},
    {.value = "100001", .other = "100002", .kind = EDITORIAL_ROUTE_ID_ACCOUNT, .outcome_class = 1},
    {.value = "100000000001", .other = "100000000002", .kind = EDITORIAL_ROUTE_ID_PAGE, .outcome_class = 1},
    {.value = "17841400000000001", .other = "17841400000000002", .kind = 7, .outcome_class = 1}
};

static const char *const approval_kit_names[APPROVAL_KIT_PICTURES] = {"poster", "wide", "square"};
static const e2e_image_spec approval_kit_rows[APPROVAL_KIT_PICTURES] = {
    {"poster", "https://media.example.test/poster.jpg"},
    {"wide", "https://media.example.test/wide.jpg"},
    {"square", "https://media.example.test/square.jpg"}
};

static posting_bench approval_kit_system;
static _Alignas(8) unsigned char approval_kit_room[APPROVAL_KIT_ROOM];
static char approval_kit_reply_text[APPROVAL_KIT_REPLY];
static uint64_t approval_kit_starts;
static uint8_t approval_kit_channel;

posting_bench *approval_kit_bench(void) {
    return &approval_kit_system;
}

size_t approval_kit_parts(posting_bench_part *parts, size_t cap) {
    const size_t count = posting_bench_parts(&approval_kit_system, parts, cap);
    if (count == 0u || cap - count < 3u) return 0u;
    parts[count] = (posting_bench_part){.bytes = approval_kit_reply_text, .size = sizeof approval_kit_reply_text};
    parts[count + 1u] = (posting_bench_part){.bytes = &approval_kit_starts, .size = sizeof approval_kit_starts};
    parts[count + 2u] = (posting_bench_part){.bytes = &approval_kit_channel, .size = sizeof approval_kit_channel};
    return count + 3u;
}

static uint8_t approval_kit_u8(size_t value) {
    uint8_t out = 0;
    if (value <= UINT8_MAX) memcpy(&out, &value, sizeof out);
    return out;
}

static void approval_kit_ids(ctest_t *test, const char *value, const char *base) {
    editorial_route_ids_set ids = {.channel = approval_kit_channel, .id_count = 3, .len_1 = 6};
    size_t used = sizeof ids;
    ids.kinds[0] = approval_kit_places[approval_kit_channel - 1u].kind;
    ids.kinds[1] = EDITORIAL_ROUTE_ID_LOCATION;
    ids.kinds[2] = EDITORIAL_ROUTE_ID_OTHER;
    ids.len_0 = approval_kit_u8(strlen(value));
    ids.len_2 = approval_kit_u8(strlen(base));
    memcpy(approval_kit_room, &ids, sizeof ids);
    memcpy(approval_kit_room + used, value, ids.len_0);
    used += ids.len_0;
    memcpy(approval_kit_room + used, "200002", 6);
    used += 6;
    memcpy(approval_kit_room + used, base, ids.len_2);
    used += ids.len_2;
    posting_kit_i64(test, posting_bench_step(&approval_kit_system, EDITORIAL_ROUTE_IDS_SET, approval_kit_room, posting_kit_u32(used)),
                 EVSTEP_DONE, __LINE__);
}

void approval_kit_address(ctest_t *test, const char *base) {
    approval_kit_ids(test, approval_kit_places[approval_kit_channel - 1u].value, base);
}

void approval_kit_set_place(ctest_t *test, const char *value) {
    approval_kit_ids(test, value, APPROVAL_KIT_BASE);
}

void approval_kit_move_place(ctest_t *test) {
    approval_kit_set_place(test, approval_kit_places[approval_kit_channel - 1u].other);
}

static void approval_kit_event_text(ctest_t *test, uint32_t event_num, uint16_t kind, const char *text) {
    calendar_put_name event = {0};
    size_t len = strlen(text);
    posting_kit_true(test, len <= CALENDAR_TEXT_MAX, __LINE__);
    posting_bench_id(event.event_id, 0x20u, event_num);
    memcpy(&event.text_bytes, &len, sizeof event.text_bytes);
    memcpy(approval_kit_room, &event, sizeof event);
    memcpy(approval_kit_room + sizeof event, text, len);
    posting_kit_i64(test, posting_bench_routed(&approval_kit_system, kind, approval_kit_room, posting_kit_u32(sizeof event + len)),
                 EVSTEP_DONE, __LINE__);
}

void approval_kit_slug(ctest_t *test, const char *slug) {
    approval_kit_event_text(test, APPROVAL_KIT_EVENT, POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, slug);
}

void approval_kit_slug_of(ctest_t *test, uint32_t event_num, const char *slug) {
    approval_kit_event_text(test, event_num, POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, slug);
}

void approval_kit_name(ctest_t *test, const char *name) {
    approval_kit_name_of(test, APPROVAL_KIT_EVENT, name);
}

void approval_kit_name_of(ctest_t *test, uint32_t event_num, const char *name) {
    approval_kit_event_text(test, event_num, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, name);
}

void approval_kit_restart(ctest_t *test) {
    posting_kit_true(test, posting_bench_restart(&approval_kit_system), __LINE__);
    approval_kit_starts = approval_kit_count(EV_KIND_STARTED) + 1u;
}

void approval_kit_approve_in_the_old_form(void) {
    const posts_entry *post = approval_kit_post();
    editorial_post_approved fact = {.revision = post->revision, .person = APPROVAL_KIT_PERSON};
    ev_head head = {.len = sizeof fact, .kind = EDITORIAL_POST_APPROVED, .seq = approval_kit_system.next_seq};
    memcpy(fact.post_id, post->post_id, sizeof fact.post_id);
    memcpy(fact.content_hash, post->content_hash, sizeof fact.content_hash);
    evstep_fold(&approval_kit_system.plan, 0, &head, (const unsigned char *)&fact);
}

void approval_kit_event(ctest_t *test, int64_t start_utc, uint8_t status) {
    approval_kit_event_until(test, start_utc, start_utc + 7200, status);
}

void approval_kit_event_until(ctest_t *test, int64_t start_utc, int64_t end_utc, uint8_t status) {
    calendar_event_set event = {.start_utc = start_utc, .end_utc = end_utc, .brand = 1, .status = status};
    posting_bench_id(event.event_id, 0x20u, APPROVAL_KIT_EVENT);
    posting_kit_i64(test, posting_bench_routed(&approval_kit_system, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event),
                 EVSTEP_DONE, __LINE__);
}

void approval_kit_event_until_of(ctest_t *test, uint32_t event_num, int64_t start_utc, uint8_t status) {
    calendar_event_set event = {.start_utc = start_utc, .end_utc = start_utc + 7200, .brand = 1, .status = status};
    posting_bench_id(event.event_id, 0x20u, event_num);
    posting_kit_i64(test, posting_bench_routed(&approval_kit_system, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event),
                 EVSTEP_DONE, __LINE__);
}

void approval_kit_other_brand_event(ctest_t *test, int64_t start_utc, uint8_t status) {
    calendar_event_set event = {.start_utc = start_utc, .end_utc = start_utc + 3600, .brand = 2, .status = status};
    posting_bench_id(event.event_id, 0x20u, APPROVAL_KIT_EVENT + 1);
    posting_kit_i64(test, posting_bench_routed(&approval_kit_system, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event),
                 EVSTEP_DONE, __LINE__);
}

void approval_kit_remove_event(ctest_t *test) {
    approval_kit_remove_event_of(test, APPROVAL_KIT_EVENT);
}

void approval_kit_remove_event_of(ctest_t *test, uint32_t event_num) {
    calendar_drop_event event = {0};
    posting_bench_id(event.event_id, 0x20u, event_num);
    posting_kit_i64(test, posting_bench_routed(&approval_kit_system, POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, &event,
                                            sizeof event), EVSTEP_DONE, __LINE__);
}

static void approval_kit_rights(ctest_t *test) {
    editorial_posting_editor_set editor = {.person = APPROVAL_KIT_PERSON, .role = 2};
    editorial_posting_approver_set approver = {.person = APPROVAL_KIT_PERSON, .enabled = 1};
    ev_started started = {.starts = approval_kit_starts};
    posting_kit_i64(test, posting_bench_step(&approval_kit_system, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE, __LINE__);
    posting_kit_i64(test, posting_bench_step(&approval_kit_system, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor),
                 EVSTEP_DONE, __LINE__);
    posting_kit_i64(test, posting_bench_step(&approval_kit_system, EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver),
                 EVSTEP_DONE, __LINE__);
}

static void approval_kit_seed(ctest_t *test, uint8_t pictures) {
    posting_kit_i64(test, e2e_seed_event_images(&approval_kit_system, APPROVAL_KIT_EVENT, approval_kit_rows, pictures),
                 EVSTEP_DONE, __LINE__);
}

static uint16_t approval_kit_flags(uint8_t service, uint16_t flags) {
    return service == CHANNELS_SERVICE_PHOTO_NET ? posting_kit_u16((uint32_t)flags | EDITORIAL_CHAN_TWO_STEP) : flags;
}

void approval_kit_open(ctest_t *test, uint8_t channel, uint16_t flags) {
    e2e_chan_spec chan = {.channel = channel, .mode = 1, .service = channel, .flags = approval_kit_flags(channel, flags), .image_max = 4};
    editorial_rule_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    chan.outcome_class = approval_kit_places[channel - 1u].outcome_class;
    approval_kit_channel = channel;
    approval_kit_starts = 1;
    posting_kit_true(test, e2e_open(&approval_kit_system), __LINE__);
    approval_kit_rights(test);
    posting_kit_i64(test, e2e_set_channel(&approval_kit_system, &chan), EVSTEP_DONE, __LINE__);
    approval_kit_address(test, APPROVAL_KIT_BASE);
    posting_kit_i64(test, e2e_set_image_base(&approval_kit_system, "https://media.example.test/"), EVSTEP_DONE, __LINE__);
    posting_kit_i64(test, e2e_set_switch(&approval_kit_system, channel, 1), EVSTEP_DONE, __LINE__);
    posting_kit_i64(test, posting_bench_step(&approval_kit_system, EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVSTEP_DONE, __LINE__);
    approval_kit_event(test, APPROVAL_KIT_START, 1);
    approval_kit_name(test, "Winter Show");
    approval_kit_slug(test, "winter-show-01-15");
    approval_kit_seed(test, 1);
}

void approval_kit_mode(ctest_t *test, uint8_t mode) {
    static const char name[] = "chan";
    unsigned char room[sizeof(editorial_channel_set) + sizeof name - 1u] = {0};
    const editorial_channel_set item = {.channel = approval_kit_channel, .mode = mode, .enabled = 1, .lang_count = 1, .name_bytes = sizeof name - 1u};
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, name, sizeof name - 1u);
    posting_kit_i64(test, posting_bench_step(&approval_kit_system, EDITORIAL_CHANNEL_SET, room, sizeof room), EVSTEP_DONE, __LINE__);
    if (mode == EDITORIAL_MODE_API) posting_kit_i64(test, e2e_set_switch(&approval_kit_system, approval_kit_channel, 1u), EVSTEP_DONE, __LINE__);
}

static e2e_post_spec approval_kit_spec(uint8_t channel, uint8_t pictures) {
    return (e2e_post_spec){.num = APPROVAL_KIT_EVENT, .channel = channel, .mode = 1, .has_image = 1, .image_count = pictures,
                           .variants = approval_kit_names, .text = "Come and dance"};
}

void approval_kit_schedule(ctest_t *test, uint8_t channel, int64_t due_utc) {
    approval_kit_schedule_pictures(test, channel, 1, due_utc);
}

void approval_kit_schedule_pictures(ctest_t *test, uint8_t channel, uint8_t count, int64_t due_utc) {
    e2e_post_spec spec = approval_kit_spec(channel, count);
    if (count > 1) approval_kit_seed(test, count);
    spec.due_utc = due_utc;
    posting_kit_i64(test, e2e_schedule_to_due(&approval_kit_system, &spec), EVSTEP_DONE, __LINE__);
}

void approval_kit_draft(ctest_t *test, uint8_t channel) {
    approval_kit_draft_pictures(test, channel, 1);
}

void approval_kit_draft_pictures(ctest_t *test, uint8_t channel, uint8_t count) {
    e2e_post_spec spec = approval_kit_spec(channel, count);
    if (count > 1) approval_kit_seed(test, count);
    posting_kit_i64(test, e2e_send_draft(&approval_kit_system, &spec), EVSTEP_DONE, __LINE__);
}

void approval_kit_run_to_call(ctest_t *test) {
    posting_kit_i64(test, e2e_tick_kind(&approval_kit_system, EDITORIAL_CLOCK_TICK, 1000), EVSTEP_DONE, __LINE__);
    posting_kit_i64(test, e2e_tick_channels(&approval_kit_system, 1), EVSTEP_DONE, __LINE__);
}

void approval_kit_answer(ctest_t *test, const char *body) {
    e2e_answer_spec answer = {.status = 200, .exchanged = 1, .body = body};
    posting_kit_i64(test, e2e_answer_latest_go(&approval_kit_system, &answer), EVSTEP_DONE, __LINE__);
    e2e_drain_editorial(&approval_kit_system, 3);
}

uint32_t approval_kit_count(uint16_t kind) {
    return e2e_area_count_kind(&approval_kit_system, kind);
}

uint32_t approval_kit_calls(void) {
    uint32_t calls = e2e_area_count_either(&approval_kit_system, CHANNELS_OUTCALL_REQUEST, CHANNELS_OUTCALL_REQUEST_HEADERS);
    return calls - e2e_count_token_calls(&approval_kit_system);
}

static uint32_t approval_kit_quota_reads(void) {
    return e2e_area_count_request_text(&approval_kit_system, "content_publishing_limit");
}

static void approval_kit_quota_is_free(ctest_t *test) {
    const uint32_t wanted = approval_kit_channel == CHANNELS_SERVICE_PHOTO_NET ? 1u : 0u;
    posting_kit_u64(test, approval_kit_quota_reads(), wanted, __LINE__);
    if (approval_kit_quota_reads() == 0u) return;
    approval_kit_answer(test, APPROVAL_KIT_QUOTA);
    for (uint32_t round = 0; round < APPROVAL_KIT_ROUNDS; round++) approval_kit_run_to_call(test);
}

static void approval_kit_sends_are(ctest_t *test, uint32_t wanted) {
    approval_kit_quota_is_free(test);
    posting_kit_u64(test, approval_kit_calls() - approval_kit_quota_reads(), wanted, __LINE__);
}

void approval_kit_no_send_leaves(ctest_t *test) {
    posting_kit_u64(test, approval_kit_calls() - approval_kit_quota_reads(), 0u, __LINE__);
    approval_kit_sends_are(test, 0u);
}

void approval_kit_one_send_leaves(ctest_t *test) {
    approval_kit_sends_are(test, 1u);
}

static bool approval_kit_latest_go(outcall_go *out) {
    const evstep_area *area = &approval_kit_system.area;
    uint32_t offset = 0;
    bool found = false;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        if (rec.head.kind == CHANNELS_OUTCALL_GO && rec.head.len == sizeof *out) {
            memcpy(out, rec.payload, sizeof *out);
            found = true;
        }
        offset += rec.size;
    }
    return found;
}

static bool approval_kit_deliver_go(const outcall_go *event) {
    static _Alignas(8) unsigned char scratch[POSTING_BENCH_SCRATCH_BYTES];
    static _Alignas(8) unsigned char payload[sizeof *event];
    posting_bench *bench = &approval_kit_system;
    evstep_engine engine = {.plan = &bench->plan, .scratch = scratch, .scratch_bytes = sizeof scratch};
    evstep_call_args call = {.head = {.len = sizeof *event, .kind = CHANNELS_OUTCALL_GO}, .payload = payload};
    uint16_t count = evplan_instance_count(&bench->plan, 0);
    uint32_t handled = 0;
    evstep_result result;
    memcpy(payload, event, sizeof *event);
    for (uint16_t instance = 0; instance < count; instance++) {
        call.instance = instance;
        call.head.seq = bench->next_seq;
        if (evstep_call(&engine, &call, &bench->area, &result) != EVSTEP_DONE) continue;
        bench->next_seq = result.next_seq;
        handled += 1u;
    }
    return handled > 0;
}

bool approval_kit_repeat_call(uint16_t operation) {
    outcall_go latest;
    if (!approval_kit_latest_go(&latest)) return false;
    latest.operation = operation;
    return approval_kit_deliver_go(&latest);
}

static bool approval_kit_read_reply(void) {
    const posting_bench_record *record = posting_bench_first_kind(&approval_kit_system, EDITORIAL_CALL_REPLY);
    call_reply reply;
    core_buf_t text;
    approval_kit_reply_text[0] = '\0';
    if (record == NULL || record->head.len < sizeof reply) return false;
    memcpy(&reply, record->payload, sizeof reply);
    if (!core_buf_init(&text, approval_kit_reply_text, sizeof approval_kit_reply_text - 1u)) return false;
    if (rows_render(record->payload + sizeof reply, record->head.len - CALL_REPLY_BYTES, &text) != ROWS_RENDERED) return false;
    approval_kit_reply_text[text.len] = '\0';
    return reply.is_error == 0;
}

bool approval_kit_tool(ctest_t *test, uint16_t tool, const char *args) {
    size_t args_len = strlen(args);
    call_request request = {.ticket = {.conn = 9000, .person = APPROVAL_KIT_PERSON, .tool = tool, .caller = 1},
                            .starts = approval_kit_starts, .address = {.system = 1, .slot = EDITORIAL_SCOPE}};
    request.args_bytes = posting_kit_u32(args_len);
    if (args_len > sizeof approval_kit_room - sizeof request) {
        posting_kit_true(test, args_len <= sizeof approval_kit_room - sizeof request, __LINE__);
        return false;
    }
    memcpy(approval_kit_room, &request, sizeof request);
    memcpy(approval_kit_room + sizeof request, args, args_len);
    posting_kit_i64(test, posting_bench_routed(&approval_kit_system, POSTING_FOREIGN_CALL_REQUEST_7, approval_kit_room,
                                            posting_kit_u32(sizeof request + args_len)), EVSTEP_DONE, __LINE__);
    return posting_refusals_guard_reply(tool, approval_kit_reply_text, approval_kit_read_reply());
}

const posts_entry *approval_kit_post(void) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_bench_id(post_id, 0x10u, APPROVAL_KIT_EVENT);
    return posts_find(posting_bench_posts(&approval_kit_system), post_id);
}

bool approval_kit_post_tool(ctest_t *test, uint16_t tool, const char *more) {
    static char args[512];
    int written = snprintf(args, sizeof args, "{\"post_id\":\"100000000000000000000000000000%02x\"%s}", APPROVAL_KIT_EVENT,
                           more);
    posting_kit_true(test, written > 0 && (size_t)written < sizeof args, __LINE__);
    return approval_kit_tool(test, tool, args);
}

bool approval_kit_deleted_by_hand(ctest_t *test) {
    static const char step[] = " action=resolve pub_id=";
    char args[96];
    const char *found;
    posting_kit_true(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"), __LINE__);
    found = strstr(approval_kit_reply_text, step);
    if (found == NULL || strstr(found, "by hand") == NULL || strstr(found, "then call resolve with outcome not_online") == NULL) return false;
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%.32s\",\"outcome\":\"not_online\"}", found + strlen(step));
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

bool approval_kit_approve(ctest_t *test) {
    static const char label[] = "content_hash: ";
    char more[96];
    const char *found;
    posting_kit_true(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""), __LINE__);
    found = strstr(approval_kit_reply_text, label);
    posting_kit_true(test, found != NULL, __LINE__);
    if (found == NULL) return false;
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", found + strlen(label));
    return approval_kit_post_tool(test, POSTING_TOOL_APPROVE, more);
}

bool approval_kit_says(const char *needle) {
    return strstr(approval_kit_reply_text, needle) != NULL;
}

const char *approval_kit_reply(void) {
    return approval_kit_reply_text;
}
