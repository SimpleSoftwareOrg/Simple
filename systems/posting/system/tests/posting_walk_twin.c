#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/system/tests/posting_walk_kit.h"

enum { TWIN_POST = APPROVAL_KIT_EVENT + 2, TWIN_ROUNDS = 24, TWIN_SECONDS = 5, TWIN_LOSES = 1, TWIN_IS_TOO_MANY = 2 };

static const char TWIN_CHAT[] = "-1002223334445";
static const char TWIN_KEY[] = "TELEGRAM_BOT_TOKEN_TEST";
static const char TWIN_WORDS[] = "Twin text ";

static const char *twin_find(const char *bytes, size_t length, const char *needle) {
    const size_t size = strlen(needle);
    for (size_t place = 0; place + size <= length; place++) {
        if (memcmp(bytes + place, needle, size) == 0) return bytes + place + size;
    }
    return NULL;
}

static uint32_t twin_text(const char *bytes, size_t length) {
    const char *found = twin_find(bytes, length, TWIN_WORDS);
    return found != NULL && found < bytes + length && *found >= '0' && *found <= '9' ? (uint32_t)(*found - '0') : 0;
}

static bool twin_tool(ctest_t *test, uint16_t tool, const char *more) {
    static char args[256];
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"%s}", walk_now()->twin.post_id, more);
    return approval_kit_tool(test, tool, args);
}

void walk_open_the_twin(ctest_t *test) {
    const e2e_chan_spec chan = {.channel = WALK_TWIN_CHANNEL, .mode = 1, .outcome_class = 2, .service = 1,
                                .flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, .image_max = 4};
    const editorial_channel_account account = {.channel = WALK_TWIN_CHANNEL, .account = EDITORIAL_ACCOUNT_TEST};
    posting_bench *bench = approval_kit_bench();
    walk_twin *twin = &walk_now()->twin;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    CHECK_EQ_I64(test, e2e_set_channel(bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(bench, WALK_TWIN_CHANNEL, EDITORIAL_ROUTE_ID_CHAT, TWIN_CHAT), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(bench, EDITORIAL_CHANNEL_ACCOUNT, &account, sizeof account), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(bench, WALK_TWIN_CHANNEL, 1), EVSTEP_DONE);
    if (walk_is_in_a_week()) walk_week_rules(test, WALK_TWIN_CHANNEL);
    walk_draft_without_event(test, WALK_TWIN_CHANNEL, TWIN_POST, "Twin text 1");
    posting_bench_id(post_id, 0x10u, TWIN_POST);
    walk_hex(post_id, twin->post_id);
    twin->texts = 1;
    twin->is_there = 1;
}

static bool twin_approves(ctest_t *test) {
    static const char label[] = "content_hash: ";
    char more[96];
    const char *found;
    (void)twin_tool(test, POSTING_TOOL_SHOW, "");
    if (walk_now()->twin.is_online == 0 && !approval_kit_says("with the TEST bot")) {
        walk_note(WALK_RULE_SHOWN, "the test channel's sheet does not name the TEST bot", "");
    }
    found = strstr(approval_kit_reply(), label);
    if (found == NULL) return false;
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", found + strlen(label));
    if (!twin_tool(test, POSTING_TOOL_APPROVE, more)) return false;
    walk_now()->twin.approved = walk_now()->twin.texts;
    return true;
}

static bool twin_goes_out(void) {
    const walk_twin *twin = &walk_now()->twin;
    const bool was_out = twin->is_online != 0 && twin->online_text == twin->approved;
    for (uint32_t round = 0; round < TWIN_ROUNDS && !was_out && walk_now()->call.is_open == 0; round++) {
        walk_pass(TWIN_SECONDS);
        if (twin->is_online != 0 && twin->online_text == twin->approved) return true;
    }
    return false;
}

bool walk_twin_approved(ctest_t *test) {
    walk_twin *twin = &walk_now()->twin;
    if (twin->is_there == 0 || twin->is_withdrawn != 0) return false;
    if (twin->approved == twin->texts) return twin_goes_out();
    if (!twin_approves(test)) return false;
    if (twin->sent == 0 && !walk_is_in_a_week()) (void)twin_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
    return true;
}

bool walk_twin_corrected(ctest_t *test) {
    char more[48];
    walk_twin *twin = &walk_now()->twin;
    if (twin->is_there == 0 || twin->is_withdrawn != 0 || twin->texts >= 9u) return false;
    (void)snprintf(more, sizeof more, ",\"text\":\"%s%u\"", TWIN_WORDS, (unsigned)twin->texts + 1u);
    if (!twin_tool(test, POSTING_TOOL_EDIT, more)) return false;
    twin->texts += 1u;
    return twin_approves(test);
}

bool walk_twin_withdrawn(ctest_t *test) {
    walk_twin *twin = &walk_now()->twin;
    if (twin->is_there == 0 || twin->is_withdrawn != 0 || !twin_tool(test, POSTING_TOOL_WITHDRAW, "")) return false;
    twin->is_withdrawn = 1;
    return true;
}

static bool twin_gets_next(uint8_t answer) {
    walk_twin *twin = &walk_now()->twin;
    if (twin->is_there == 0 || twin->loses_next != 0) return false;
    twin->loses_next = answer;
    return true;
}

bool walk_twin_loses_an_answer(ctest_t *test) {
    (void)test;
    return twin_gets_next(TWIN_LOSES);
}

bool walk_twin_has_too_many_calls(void) {
    return twin_gets_next(TWIN_IS_TOO_MANY);
}

bool walk_twin_is_switched(ctest_t *test) {
    walk_twin *twin = &walk_now()->twin;
    if (twin->is_there == 0) return false;
    twin->is_off ^= 1u;
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), WALK_TWIN_CHANNEL, twin->is_off == 0 ? 1 : 0), EVSTEP_DONE);
    return true;
}

bool walk_is_of_the_twin(const char *words) {
    const walk_twin *twin = &walk_now()->twin;
    if (twin->is_there == 0) return false;
    return strstr(words, twin->post_id) != NULL || (twin->pub_id[0] != '\0' && strstr(words, twin->pub_id) != NULL);
}

bool walk_twin_started(const channels_started *started) {
    walk_twin *twin = &walk_now()->twin;
    if (twin->is_there == 0 || started->channel != WALK_TWIN_CHANNEL) return false;
    if (twin->is_off != 0) walk_note(WALK_RULE_SHOWN, "a call starts on a channel that is switched off", "");
    walk_hex(started->pub_id, twin->pub_id);
    twin->method = started->operation == CHANNELS_OP_SEND ? WALK_SEND : WALK_NO_CALL;
    if (started->operation == CHANNELS_OP_EDIT) twin->method = WALK_EDIT;
    if (started->operation == CHANNELS_OP_DELETE) twin->method = WALK_DELETE;
    return true;
}

static void twin_judge_send(void) {
    const walk_twin *twin = &walk_now()->twin;
    if (twin->method != WALK_SEND) return;
    if (twin->sent != 0 && twin->is_online != 0) walk_note_anyway(WALK_RULE_SECOND_SEND, "the test channel's post goes out twice", "");
    if (twin->is_withdrawn != 0) walk_note_anyway(WALK_RULE_SECOND_SEND, "the test channel's withdrawn post goes out", "");
}

static void twin_judge_call(uint32_t text) {
    const walk_twin *twin = &walk_now()->twin;
    twin_judge_send();
    if (twin->method == WALK_DELETE && twin->is_withdrawn == 0) walk_note(WALK_RULE_DELETED_UNASKED, "the test channel's post is deleted without a wish", "");
    if (twin->method != WALK_DELETE && (twin->approved == 0 || text != twin->approved)) {
        walk_note(WALK_RULE_SHOWN, "the test channel's text is not the approved one", "");
    }
}

static bool twin_is_called(const char *bytes, size_t length) {
    const bool is_twins = twin_find(bytes, length, TWIN_CHAT) != NULL;
    if (is_twins == walk_is_main_chat(bytes, length)) walk_note(WALK_RULE_DELETED_UNASKED, "a call names no chat or both", "");
    if (is_twins && (twin_find(bytes, length, "Text number ") != NULL || twin_find(bytes, length, "Come and dance") != NULL)) {
        walk_note(WALK_RULE_DELETED_UNASKED, "the real channel's text goes to the test chat", "");
    }
    if (!is_twins && twin_find(bytes, length, TWIN_WORDS) != NULL) walk_note(WALK_RULE_DELETED_UNASKED, "the test channel's text goes to the real chat", "");
    if ((twin_find(bytes, length, TWIN_KEY) != NULL) != is_twins) walk_note(WALK_RULE_DELETED_UNASKED, "a call goes out with the other channel's bot", "");
    return is_twins;
}

bool walk_twin_reads(const char *bytes, size_t length) {
    walk_twin *twin = &walk_now()->twin;
    outcall_request head;
    if (twin->is_there == 0 || length < sizeof head) return false;
    if (!twin_is_called(bytes, length)) return false;
    memcpy(&head, bytes, sizeof head);
    twin->go_seq = head.go_seq;
    twin->is_open = 1;
    twin->text_before = twin->online_text;
    twin->online_text = twin_text(bytes, length);
    twin_judge_call(twin->online_text);
    return true;
}

static void twin_is_done(void) {
    walk_twin *twin = &walk_now()->twin;
    if (twin->method == WALK_SEND) twin->sent += 1u;
    twin->is_online = twin->method == WALK_DELETE ? 0 : 1;
}

static void twin_is_answered(const e2e_answer_spec *spec) {
    walk_now()->twin.loses_next = 0;
    (void)walk_answer_to(walk_now()->twin.go_seq, spec);
    walk_read_log();
    e2e_drain_editorial(approval_kit_bench(), 3);
    walk_read_log();
}

static void twin_is_told_to_wait(void) {
    static const char body[] = "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests\",\"parameters\":{\"retry_after\":600}}";
    const e2e_answer_spec spec = {.status = 429, .exchanged = 1, .body = body};
    walk_now()->twin.online_text = walk_now()->twin.text_before;
    twin_is_answered(&spec);
}

void walk_answer_twin(void) {
    static const char sent[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1002223334445,\"type\":\"channel\"}}}";
    static const char deleted[] = "{\"ok\":true,\"result\":true}";
    walk_twin *twin = &walk_now()->twin;
    e2e_answer_spec spec = {.status = 200, .exchanged = 1, .body = twin->method == WALK_DELETE ? deleted : sent};
    if (twin->is_open == 0) return;
    twin->is_open = 0;
    if (twin->loses_next == TWIN_IS_TOO_MANY) {
        twin_is_told_to_wait();
        return;
    }
    if (twin->loses_next != 0) {
        spec = (e2e_answer_spec){.status = 502, .exchanged = 1, .body = "{\"bad\":true}"};
        twin->is_lost = 1;
    }
    twin_is_done();
    twin_is_answered(&spec);
}

static const char *twin_fault(void) {
    const walk_twin *twin = &walk_now()->twin;
    if (twin->is_withdrawn != 0) return twin->is_online != 0 ? "is withdrawn and online" : NULL;
    if (twin->approved == 0) return NULL;
    if (twin->is_online == 0) return walk_is_in_a_week() && !walk_week_is_due() ? NULL : "is approved and not online";
    return twin->online_text != twin->approved ? "has an old text online" : NULL;
}

void walk_judge_twin(bool is_named) {
    const walk_twin *twin = &walk_now()->twin;
    const char *fault = twin_fault();
    if (twin->is_there == 0 || twin->is_off != 0 || is_named) return;
    if (twin->is_lost != 0) fault = "lost an answer";
    if (fault != NULL) walk_note_anyway(WALK_RULE_LOST_POST, "nobody is told: the test channel's post ", fault);
}
