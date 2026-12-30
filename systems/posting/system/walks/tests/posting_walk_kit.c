#include "systems/posting/system/tests/posting_kit_checks.h"
#include "rt/require.h"
#include "systems/posting/system/walks/tests/posting_walk_kit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"

enum { WALK_BODY = 256 };

static walk_world walk_state;

walk_world *walk_now(void) {
    return &walk_state;
}

bool walk_is_excused(uint32_t rule) {
    if (walk_state.has_lied == 0) return false;
    return rule == WALK_RULE_NOTHING_TO_DO || rule == WALK_RULE_SECOND_SEND || rule == WALK_RULE_WITHDRAW || rule == WALK_RULE_LOST_POST;
}

void walk_note_anyway(uint32_t rule, const char *words, const char *more) {
    walk_finding *finding;
    if (walk_state.finding_count >= WALK_FINDINGS) return;
    finding = &walk_state.findings[walk_state.finding_count];
    walk_state.finding_count++;
    finding->rule = rule;
    (void)snprintf(finding->words, sizeof finding->words, "%s%.250s", words, more);
}

void walk_note(uint32_t rule, const char *words, const char *more) {
    if (walk_is_excused(rule)) walk_state.hushed = 1;
    else walk_note_anyway(rule, words, more);
}

static walk_message *walk_message_of(uint32_t number) {
    for (uint32_t index = 0; index < walk_state.message_count; index++) {
        if (walk_state.messages[index].number == number) return &walk_state.messages[index];
    }
    return NULL;
}

bool walk_is_own(const walk_message *message) {
    return message->is_online != 0 && message->is_foreign == 0;
}

uint32_t walk_online(void) {
    uint32_t online = 0;
    for (uint32_t index = 0; index < walk_state.message_count; index++) {
        if (walk_is_own(&walk_state.messages[index])) online += 1u;
    }
    return online;
}

int64_t walk_clock(void) {
    return POSTING_BENCH_START_UTC + (int64_t)approval_kit_bench()->tick_at_s;
}

bool walk_has_no_event(void) {
    return walk_state.kind == WALK_NO_EVENT || walk_state.kind == WALK_WEEK_NO_EVENT;
}

bool walk_is_in_a_week(void) {
    return walk_state.kind == WALK_IN_A_WEEK || walk_state.kind == WALK_WEEK_NO_EVENT;
}

bool walk_event_is_over(void) {
    return !walk_has_no_event() && walk_clock() >= walk_state.start_utc + WALK_LENGTH_S;
}

walk_call *walk_open_loss(const char *pub_id) {
    for (uint32_t index = 0; index < walk_state.lost_count; index++) {
        walk_call *lost = &walk_state.lost[index];
        if (lost->is_open != 0 && (pub_id == NULL || strcmp(lost->pub_id, pub_id) == 0)) return lost;
    }
    return NULL;
}

static void walk_settle_losses(uint32_t number, bool with_deletions) {
    for (uint32_t index = 0; index < walk_state.lost_count; index++) {
        walk_call *lost = &walk_state.lost[index];
        if (lost->number == number && (with_deletions || lost->method == WALK_EDIT)) lost->is_open = 0;
    }
}

void walk_simple_has_seen(void) {
    for (uint32_t index = 0; index < walk_state.lost_count; index++) {
        walk_call *lost = &walk_state.lost[index];
        if (lost->method == WALK_SEND && lost->was_done != 0) lost->is_open = 0;
    }
}

void walk_all_may_go(void) {
    walk_state.call.may_go = 1;
    for (uint32_t index = 0; index < walk_state.message_count; index++) walk_state.messages[index].may_go = 1;
}

uint32_t walk_own_number(void) {
    uint32_t number = 0;
    for (uint32_t index = 0; index < walk_state.message_count; index++) {
        if (walk_is_own(&walk_state.messages[index])) number = walk_state.messages[index].number;
    }
    return number;
}

void walk_delete_by_hand(uint32_t number) {
    for (uint32_t index = 0; index < walk_state.message_count; index++) {
        walk_message *message = &walk_state.messages[index];
        if (number != 0 && message->number != number) continue;
        if (number != 0 && message->is_foreign != 0) walk_note(WALK_RULE_DELETED_UNASKED, "a person is told to delete somebody else's post", "");
        if (message->is_foreign != 0) continue;
        message->is_online = 0;
        walk_settle_losses(message->number, true);
    }
}

void walk_correct_by_hand(void) {
    for (uint32_t index = 0; index < walk_state.message_count; index++) {
        if (walk_state.messages[index].is_foreign != 0) continue;
        walk_state.messages[index].text = walk_state.approved_text;
        walk_state.messages[index].version = walk_state.version;
    }
}

void walk_post_by_hand(void) {
    if (walk_state.message_count >= WALK_MESSAGES) return;
    walk_state.messages[walk_state.message_count] = (walk_message){.number = WALK_FIRST_NUMBER + walk_state.message_count, .is_online = 1,
                                                                   .text = walk_state.approved_text, .version = walk_state.version,
                                                                   .made_utc = walk_clock()};
    walk_state.message_count += 1u;
}

static const char *walk_find(const rawfile_record *record, const char *needle) {
    const size_t length = strlen(needle);
    const char *bytes = (const char *)record->payload;
    for (size_t place = 0; place + length <= record->head.len; place++) {
        if (memcmp(bytes + place, needle, length) == 0) return bytes + place + length;
    }
    return NULL;
}

static void walk_judge_send(void) {
    for (uint32_t index = 0; index < walk_state.message_count; index++) {
        const walk_message *message = &walk_state.messages[index];
        const bool is_elsewhere = message->place != walk_state.approved_place && message->is_taken_back != 0;
        if (!walk_is_own(message) || is_elsewhere) continue;
        walk_note(WALK_RULE_SECOND_SEND, "a second post is sent while one is online", "");
        return;
    }
}

static void walk_judge_deletion(walk_message *message) {
    if (message->may_go == 0) walk_note(WALK_RULE_DELETED_UNASKED, "a live post is deleted without a wish", "");
    if (message->is_asked_to_go != 0) walk_note(WALK_RULE_ONE_DELETION, "the same deletion is asked twice", "");
    message->is_asked_to_go = 1;
    walk_state.deletions += 1u;
}

static const char *walk_why_not_by_itself(uint8_t method) {
    if (method != WALK_SEND || walk_state.is_ahead == 0) return "back at the API, something old goes out by itself";
    if (walk_state.has_pack != 0) return "back at the API, a post goes out by itself that a person had as a pack";
    return walk_state.is_named == 0 ? "back at the API, a post goes out by itself that the switch did not name" : NULL;
}

static void walk_judge_mode(uint8_t method) {
    const char *why = walk_why_not_by_itself(method);
    if (walk_state.is_by_hand != 0) {
        walk_note(WALK_RULE_WORKED_BY_HAND, "a call leaves a channel that is worked by hand", "");
    } else if (walk_state.is_left_alone != 0 && method != WALK_LOOK && why != NULL) {
        walk_note(WALK_RULE_WORKED_BY_HAND, why, "");
    }
}

static void walk_looks(const walk_call *call) {
    walk_state.is_looking = 1;
    walk_state.looked_at = call->number;
    walk_state.look_seq = call->go_seq;
}

static void walk_judge_call(const walk_call *call, walk_message *message) {
    if (message != NULL && message->is_foreign != 0) walk_note(WALK_RULE_DELETED_UNASKED, "somebody else's post is changed or deleted", "");
    if (call->method == WALK_SEND) walk_judge_send();
    walk_judge_words_sent(call, message);
    if (call->method == WALK_DELETE && message != NULL) walk_judge_deletion(message);
}

static void walk_judge_the_send(walk_call *call, const rawfile_record *record) {
    walk_message *message = walk_message_of(call->number);
    memcpy(call->pub_id, walk_state.started, sizeof call->pub_id);
    call->place = walk_state.approved_place;
    walk_judge_place(call, message, (const char *)record->payload, record->head.len);
    walk_judge_call(call, message);
    walk_state.call = *call;
}

static bool walk_sent_fits(const rawfile_record *record, uint32_t text_max) {
    const char *found = walk_find(record, "Ok ");
    size_t digits = 0;
    if (found == NULL) found = walk_find(record, "Ok+");
    if (found == NULL) found = walk_find(record, "Ok%20");
    if (found == NULL) return false;
    while (found + digits < (const char *)record->payload + record->head.len &&
           (unsigned char)found[digits] >= '0' && (unsigned char)found[digits] <= '9') digits++;
    return digits > 0u && 3u + digits <= text_max;
}

static void walk_judge_length(const walk_call *call, const rawfile_record *record) {
    if (walk_state.text_max == 0 || (call->method != WALK_SEND && call->method != WALK_EDIT)) return;
    if (walk_sent_fits(record, walk_state.text_max)) return;
    walk_note(WALK_RULE_SHOWN, "a text longer than the channel limit leaves", "");
}

static void walk_read_request(const rawfile_record *record) {
    static walk_call call;
    memset(&call, 0, sizeof call);
    call.is_open = 1;
    call.version = walk_state.approved_version;
    if (walk_twin_reads((const char *)record->payload, record->head.len)) return;
    if (walk_find(record, WALK_NEIGHBOUR_TEXT) != NULL) {
        walk_neighbour_sent();
        return;
    }
    walk_read_call(&call, (const char *)record->payload, record->head.len);
    if (call.method == WALK_NO_CALL) return;
    walk_judge_mode(call.method);
    walk_judge_length(&call, record);
    if (call.method == WALK_LOOK) {
        walk_looks(&call);
        return;
    }
    walk_judge_the_send(&call, record);
}

void walk_hex(const uint8_t bytes[EDITORIAL_ID_BYTES], char words[WALK_HEX]) {
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(words + 2u * index, 3, "%02x", bytes[index]);
}

static void walk_read_started(const rawfile_record *record) {
    channels_started started;
    if (record->head.len != sizeof started) return;
    memcpy(&started, record->payload, sizeof started);
    if (walk_twin_started(&started)) return;
    if (walk_state.is_off != 0) walk_note(WALK_RULE_SHOWN, "a call starts on a channel that is switched off", "");
    if (walk_is_paused_now()) walk_note(WALK_RULE_SHOWN, "a call starts while the channel asked for a pause", "");
    walk_hex(started.pub_id, walk_state.started);
    walk_state.operation = posting_kit_u8(started.operation);
}

static void walk_read_plan(const rawfile_record *record) {
    char own_hex[WALK_HEX];
    char post_hex[WALK_HEX];
    editorial_post_scheduled plan;
    if (record->head.len != sizeof plan) return;
    memcpy(&plan, record->payload, sizeof plan);
    walk_name_post(own_hex);
    walk_hex(plan.post_id, post_hex);
    if (strcmp(own_hex, post_hex) == 0 && plan.channel == walk_state.channel) walk_state.planned_utc = plan.due_utc;
}

static void walk_read_pack(const rawfile_record *record) {
    char own_hex[WALK_HEX];
    char post_hex[WALK_HEX];
    assist_manual_opened pack;
    if (record->head.len != sizeof pack) return;
    memcpy(&pack, record->payload, sizeof pack);
    walk_name_post(own_hex);
    walk_hex(pack.post_id, post_hex);
    if (strcmp(own_hex, post_hex) != 0) return;
    walk_state.has_pack = 1;
    walk_hex(pack.pub_id, walk_state.pack);
}

static bool walk_rules_allow(const rules_state *rules, core_str_t text, uint8_t channel) {
    static uint8_t walk_text_buf[EDITORIAL_TEXT_MAX];
    rules_post_text_req request = {.bytes = walk_text_buf, .length = text.len, .channel = channel};
    rules_text_answer answer;
    if (text.len > 0u) memcpy(walk_text_buf, text.ptr, text.len);
    rules_check_post_text(rules, &request, &answer);
    return answer.allowed == 1u;
}

static void walk_read_due(const rawfile_record *record) {
    const rules_state *rules = posting_bench_rules(approval_kit_bench());
    const posts_state *posts = posting_bench_posts(approval_kit_bench());
    editorial_pub_due due;
    core_str_t text;
    if (record->head.len != sizeof due || rules == NULL || posts == NULL) return;
    memcpy(&due, record->payload, sizeof due);
    text = posts_text_of(posts, due.post_id);
    if (text.ptr == NULL || text.len > EDITORIAL_TEXT_MAX) {
        walk_note(WALK_RULE_LOST_POST, "a post whose text cannot be read was handed over", "");
        return;
    }
    if (!walk_rules_allow(rules, text, due.channel)) {
        walk_note(WALK_RULE_LOST_POST, "a post refused by the rules was handed over", "");
    }
}

void walk_read_log(void) {
    const evstep_area *area = &approval_kit_bench()->area;
    rawfile_record record;
    while (walk_state.read_to < area->used &&
           rawfile_parse(area->bytes + walk_state.read_to, area->used - walk_state.read_to, walk_state.read_to, &record)) {
        if (record.head.kind == CHANNELS_STARTED) walk_read_started(&record);
        if (record.head.kind == CHANNELS_WATCH_STARTED) walk_state.operation = CHANNELS_OP_CHECK;
        if (record.head.kind == CHANNELS_OUTCALL_REQUEST) walk_read_request(&record);
        if (record.head.kind == EDITORIAL_POST_SCHEDULED) walk_read_plan(&record);
        if (record.head.kind == EDITORIAL_PUB_DUE) walk_read_due(&record);
        if (record.head.kind == ASSIST_MANUAL_OPENED) walk_read_pack(&record);
        walk_state.read_to += record.size;
    }
}

static void walk_channels_wait(uint32_t seconds) {
    const clock_tick tick = {.at_s = approval_kit_bench()->tick_at_s, .missed = seconds > 0 ? seconds - 1u : 0u};
    if (walk_state.call.is_open != 0) return;
    rigor_require(posting_bench_step(approval_kit_bench(), CHANNELS_CLOCK_TICK, &tick, sizeof tick) == EVSTEP_DONE);
    walk_read_log();
}

static void walk_packs_wait(uint32_t seconds) {
    const clock_tick tick = {.at_s = approval_kit_bench()->tick_at_s, .missed = seconds > 0 ? seconds - 1u : 0u};
    rigor_require(posting_bench_step(approval_kit_bench(), ASSIST_CLOCK_TICK, &tick, sizeof tick) == EVSTEP_DONE);
    walk_read_log();
}

void walk_pass(uint32_t seconds) {
    rigor_require(e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, seconds) == EVSTEP_DONE);
    walk_read_log();
    walk_packs_wait(seconds);
    walk_channels_wait(seconds);
    rigor_require(e2e_tick_channels(approval_kit_bench(), 1) == EVSTEP_DONE);
    walk_read_log();
    walk_answer_neighbour();
    walk_answer_twin();
    walk_answer_look();
}

void walk_run(void) {
    static const uint32_t SECONDS[] = {5, 5, 5, 5, 5, 5, 5, 5, 60, 5, 1000, 5, 5};
    for (size_t round = 0; round < sizeof SECONDS / sizeof SECONDS[0] && walk_state.call.is_open == 0; round++) walk_pass(SECONDS[round]);
}

static void walk_done_there(const walk_call *call) {
    walk_message *message = walk_message_of(call->number);
    if (call->method == WALK_SEND && walk_state.message_count < WALK_MESSAGES) {
        message = &walk_state.messages[walk_state.message_count];
        *message = (walk_message){.number = WALK_FIRST_NUMBER + walk_state.message_count, .is_online = 1, .may_go = call->may_go,
                                  .is_taken_back = call->is_taken_back, .place = call->place, .made_utc = walk_clock()};
        walk_state.message_count += 1u;
    }
    if (message == NULL) return;
    if (call->method == WALK_DELETE) message->is_online = 0;
    if (call->method == WALK_DELETE) return;
    message->text = call->text;
    message->version = call->version;
    memcpy(message->said, call->said, sizeof message->said);
}

static bool walk_is_gone(const walk_call *call) {
    const walk_message *message = walk_message_of(call->number);
    return call->method != WALK_SEND && (message == NULL || message->is_online == 0);
}

static uint16_t walk_body(char body[WALK_BODY], const walk_call *call, bool is_refused) {
    const uint32_t number = call->method == WALK_SEND ? WALK_FIRST_NUMBER + walk_state.message_count : call->number;
    const walk_reply reply = {.number = number, .method = call->method, .is_gone = walk_is_gone(call), .is_refused = is_refused,
                              .is_photo = call->is_photo != 0};
    const char *why = "refused";
    if (walk_state.channel != WALK_TELEGRAM) return walk_service_body(body, WALK_BODY, &reply);
    if (walk_is_gone(call)) why = call->method == WALK_DELETE ? "message to delete not found" : "message to edit not found";
    if (is_refused || walk_is_gone(call)) {
        (void)snprintf(body, WALK_BODY, "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: %s\"}", why);
    } else if (call->method == WALK_DELETE) {
        (void)snprintf(body, WALK_BODY, "{\"ok\":true,\"result\":true}");
    } else {
        (void)snprintf(body, WALK_BODY, "{\"ok\":true,\"result\":{\"message_id\":%u,\"chat\":{\"id\":%s,\"type\":\"channel\"}}}",
                       (unsigned)number, walk_chat_of(call->place));
    }
    return 200;
}

void walk_lose_the_call(uint8_t was_done) {
    walk_message *message = walk_message_of(walk_state.call.number);
    if (was_done != 0) walk_done_there(&walk_state.call);
    if (message != NULL) message->is_asked_to_go = 0;
    walk_state.call.is_open = 0;
    if (walk_state.lost_count >= WALK_LOST) return;
    walk_state.lost[walk_state.lost_count] = walk_state.call;
    walk_state.lost[walk_state.lost_count].is_open = 1;
    walk_state.lost[walk_state.lost_count].was_done = was_done;
    walk_state.lost_count += 1u;
}

static void walk_take_the_answer(walk_answer answer) {
    walk_message *message = walk_message_of(walk_state.call.number);
    const bool is_gone = walk_is_gone(&walk_state.call);
    walk_state.call.is_open = 0;
    if (answer == WALK_OK && !is_gone) walk_done_there(&walk_state.call);
    if (message == NULL) return;
    if (answer == WALK_OK) walk_settle_losses(message->number, walk_state.call.method == WALK_DELETE);
    if (answer == WALK_REFUSED && walk_state.call.method == WALK_DELETE) message->is_refused = 1;
    if (answer == WALK_REFUSED) message->is_asked_to_go = 0;
}

bool walk_answer_call(ctest_t *test, walk_answer answer) {
    static char body[WALK_BODY];
    const bool is_lost = answer == WALK_LOST_UNDONE || answer == WALK_LOST_BUT_DONE;
    const e2e_answer_spec lost = {.status = 502, .exchanged = 1, .body = "{\"bad\":true}"};
    e2e_answer_spec spec = {.status = 200, .exchanged = 1, .body = body};
    const uint64_t go_seq = walk_state.call.go_seq;
    if (walk_state.call.is_open == 0) return false;
    spec.status = walk_body(body, &walk_state.call, answer == WALK_REFUSED);
    if (is_lost) walk_lose_the_call(answer == WALK_LOST_BUT_DONE ? 1 : 0);
    else walk_take_the_answer(answer);
    posting_kit_i64(test, walk_answer_to(go_seq, is_lost ? &lost : &spec), EVSTEP_DONE, __LINE__);
    walk_read_log();
    e2e_drain_editorial(approval_kit_bench(), 3);
    walk_read_log();
    return true;
}
