#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

enum { WALK_PACK_ARGS = 160, WALK_PACK_CONN = 9001 };

bool walk_says(const char *row, const char *words) {
    return strstr(row, words) != NULL;
}

static uint32_t walk_number_in(const char *row) {
    const char *found = strstr(row, "message=");
    return found == NULL ? 0 : walk_number_of(found + strlen("message="));
}

static bool walk_answers_gone(const char *row) {
    if (!walk_says(row, "not_online")) return false;
    if (walk_is_to_go() && walk_says(row, "by hand")) return true;
    return !walk_says(row, "may be this post") && !walk_says(row, "\"online\"");
}

static bool walk_is_there(const walk_step *step) {
    const walk_call *lost = walk_open_loss(step->pub_id);
    if (walk_answers_gone(step->row)) return false;
    if (!walk_says(step->row, "may be this post") && walk_says(step->row, "outcome \"online\"") && walk_says(step->row, "by hand")) return true;
    return lost != NULL ? lost->was_done != 0 : walk_online() > 0;
}

static void walk_look_at_the_channel(const walk_step *step, bool is_there) {
    if (!walk_says(step->row, "by hand")) return;
    if (walk_says(step->row, "post it there by hand")) walk_post_by_hand();
    else if (is_there) walk_correct_by_hand();
    else walk_delete_by_hand(walk_number_in(step->row));
}

static void walk_let_simple_look(void) {
    walk_world *world = walk_now();
    if (world->channel == WALK_TELEGRAM || world->waited_for == world->lost_count) return;
    world->waited_for = world->lost_count;
    for (uint32_t look = 0; look < WALK_HALF_HOUR_LOOKS && walk_now()->call.is_open == 0; look++) walk_pass(WALK_LOOK_S);
}

static bool walk_deletes_as_told(void) {
    if (!approval_kit_says("delete it there by hand") && !approval_kit_says("delete it by hand on the channel")) return false;
    if (!approval_kit_says("not_online")) return false;
    if (walk_own_number() != 0) walk_delete_by_hand(walk_own_number());
    return true;
}

static void walk_ask_how_to_check(ctest_t *test, const walk_step *step) {
    char args[96];
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"}", step->pub_id);
    if (approval_kit_tool(test, POSTING_TOOL_RESOLVE, args)) (void)walk_deletes_as_told();
}

static bool walk_resolve_known(ctest_t *test, const char *args) {
    if (approval_kit_tool(test, POSTING_TOOL_RESOLVE, args)) return true;
    if (!approval_kit_says("Simple is still looking")) return false;
    walk_let_simple_look();
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args) || approval_kit_says("it is known");
}

static const char *walk_number_given(const walk_step *step, const walk_call *lost, bool is_there) {
    static char number[64];
    char name[32];
    number[0] = '\0';
    const bool is_nameless = (lost != NULL && lost->method == WALK_SEND) || walk_says(step->row, "does not know its number");
    if (!is_nameless || !is_there) return number;
    walk_name_message(name, sizeof name, walk_own_number());
    (void)snprintf(number, sizeof number, ",\"message\":\"%s\"", name);
    return number;
}

static bool walk_resolve(ctest_t *test, const walk_step *step) {
    static char args[160];
    walk_call *lost = walk_open_loss(step->pub_id);
    const bool is_there = walk_is_there(step);
    walk_look_at_the_channel(step, is_there);
    if (!is_there && !walk_says(step->row, "by hand")) walk_ask_how_to_check(test, step);
    const char *number = walk_number_given(step, lost, is_there);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"%s\"%s}", step->pub_id, is_there ? "online" : "not_online", number);
    if (!walk_resolve_known(test, args)) return false;
    if (number[0] != '\0') walk_number_is_typed();
    if (lost == NULL) return true;
    lost->is_open = 0;
    if (!is_there) walk_now()->is_told = 1;
    return true;
}

bool walk_lie(ctest_t *test, const walk_step *step) {
    char args[96];
    walk_call *lost = walk_open_loss(step->pub_id);
    const bool is_there = walk_is_there(step);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"%s\"}", step->pub_id, is_there ? "not_online" : "online");
    if (!approval_kit_tool(test, POSTING_TOOL_RESOLVE, args)) return false;
    if (lost != NULL) lost->is_open = 0;
    walk_now()->has_lied = 1;
    return true;
}

static void walk_do_by_hand(const walk_step *step) {
    if (!walk_says(step->row, "by hand")) return;
    if (walk_says(step->row, "delete") || walk_says(step->row, "remove")) walk_delete_by_hand(walk_number_in(step->row));
    else walk_correct_by_hand();
}

static bool walk_approve_as_told(ctest_t *test, const walk_step *step) {
    if (walk_asks_for_the_neighbour(step->row)) return walk_act(test, 'N');
    if (!walk_act(test, 'a')) return false;
    if (walk_says(step->row, "change the message there by hand")) walk_correct_by_hand();
    return true;
}

static const posting_bench_record *walk_pack_tool(ctest_t *test, uint8_t action, const char *args) {
    static _Alignas(8) unsigned char room[sizeof(call_request) + WALK_PACK_ARGS];
    const uint32_t length = (uint32_t)strlen(args);
    const uint32_t started = approval_kit_count(EV_KIND_STARTED);
    const call_request request = {.ticket = {.conn = WALK_PACK_CONN, .person = APPROVAL_KIT_PERSON,
                                             .tool = (uint16_t)(ASSIST_MANUAL_TOOL_FIRST + action), .caller = CALL_CALLER_PERSON},
                                  .starts = started > 1u ? started + 1u : started, .address = {.system = 1, .slot = ASSIST_SCOPE}, .args_bytes = length};
    const posting_bench_record *record;
    call_reply reply;
    if (length > WALK_PACK_ARGS) return NULL;
    memcpy(room, &request, sizeof request);
    memcpy(room + sizeof request, args, length);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALL_REQUEST_7, room, (uint32_t)sizeof request + length),
                 EVSTEP_DONE);
    record = posting_bench_first_kind(approval_kit_bench(), ASSIST_CALL_REPLY);
    if (record == NULL || record->head.len < sizeof reply) return NULL;
    memcpy(&reply, record->payload, sizeof reply);
    return reply.is_error == 0 ? record : NULL;
}

static uint32_t walk_text_in(const posting_bench_record *record) {
    static const char label[] = "Text number ";
    const uint32_t length = (uint32_t)sizeof label - 1u;
    char number[12] = "";
    for (uint32_t place = 0; place + length < record->head.len; place++) {
        const uint32_t left = record->head.len - place - length;
        if (memcmp((const char *)record->payload + place, label, length) != 0) continue;
        memcpy(number, (const char *)record->payload + place + length, left < sizeof number ? left : sizeof number - 1u);
        break;
    }
    return (uint32_t)strtoul(number, NULL, 10);
}

static void walk_judge_pack(uint32_t text) {
    if (text != walk_now()->approved_text) walk_note(WALK_RULE_SHOWN, "a pack shows a text that is not the approved one", "");
    if (walk_now()->is_withdrawn != 0) walk_note(WALK_RULE_WITHDRAW, "a person is told to post a withdrawn post", "");
    if (walk_own_number() != 0) walk_note(WALK_RULE_SECOND_SEND, "a person is told to post while one is online", "");
}

static bool walk_post_the_pack(ctest_t *test, const walk_step *step) {
    char args[WALK_PACK_ARGS];
    const posting_bench_record *pack;
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"}", step->pub_id);
    pack = walk_pack_tool(test, ASSIST_MANUAL_ACTION_PACK, args);
    if (pack == NULL) return false;
    walk_judge_pack(walk_text_in(pack));
    walk_post_by_hand();
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"url\":\"https://chan.example.test/%u\"}", step->pub_id, (unsigned)walk_own_number());
    return walk_pack_tool(test, ASSIST_MANUAL_ACTION_POSTED, args) != NULL;
}

static bool walk_skip_the_pack(ctest_t *test, const walk_step *step) {
    char args[WALK_PACK_ARGS];
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"close_reason\":%u}", step->pub_id, (unsigned)ASSIST_MANUAL_CLOSE_SKIPPED);
    if (walk_pack_tool(test, ASSIST_MANUAL_ACTION_SKIP, args) == NULL) return false;
    if (walk_own_number() == 0) walk_now()->is_told = 1;
    return true;
}

bool walk_open_the_pack(ctest_t *test) {
    char args[WALK_PACK_ARGS];
    walk_pass(5u);
    if (walk_now()->pack[0] == '\0') return false;
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"}", walk_now()->pack);
    return walk_pack_tool(test, ASSIST_MANUAL_ACTION_PACK, args) != NULL;
}

bool walk_posts_the_pack(ctest_t *test) {
    static walk_step step;
    if (walk_now()->is_by_hand == 0) return false;
    walk_pass(5u);
    if (walk_now()->pack[0] == '\0' || walk_own_number() != 0) return false;
    memset(&step, 0, sizeof step);
    memcpy(step.pub_id, walk_now()->pack, sizeof step.pub_id);
    if (!walk_post_the_pack(test, &step)) return false;
    walk_pass(5u);
    walk_run();
    return true;
}

void walk_make_an_owner(ctest_t *test) {
    static const char words[] = "Ownerowner@example.test";
    static _Alignas(8) unsigned char room[sizeof(people_owners_seeded) + sizeof(people_added) + sizeof words];
    const people_added person = {.person = APPROVAL_KIT_PERSON, .name_bytes = 5, .email_bytes = sizeof words - 6u};
    const people_owners_seeded owners = {.count = 1, .email_1_bytes = sizeof words - 6u};
    memcpy(room, &person, sizeof person);
    memcpy(room + sizeof person, words, sizeof words - 1u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_PEOPLE_ADDED, room,
                                            (uint32_t)(sizeof person + sizeof words - 1u)), EVSTEP_DONE);
    memcpy(room, &owners, sizeof owners);
    memcpy(room + sizeof owners, words + 5, sizeof words - 6u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, room,
                                            (uint32_t)(sizeof owners + sizeof words - 6u)), EVSTEP_DONE);
}

static bool walk_line_has(const char *line, const char *words) {
    const char *found = strstr(line, words);
    return found != NULL && found < line + strcspn(line, "\n");
}

bool walk_answer_names(const char *answer, const walk_named *post) {
    const unsigned minute = (unsigned)((post->utc / 60 + 120 - walk_now()->zone_behind) % 1440);
    uint32_t named = 0;
    bool has_own = false;
    char at_time[16];
    (void)snprintf(at_time, sizeof at_time, "%02u:%02u", minute / 60u, minute % 60u);
    while (*answer != '\0') {
        if (walk_line_has(answer, "withdraw") && walk_line_has(answer, post->title)) {
            named += 1u;
            if (walk_line_has(answer, at_time)) has_own = true;
        }
        answer += strcspn(answer, "\n");
        answer += *answer == '\n' ? 1 : 0;
    }
    return has_own && named >= post->count;
}

static void walk_read_title(char *title, size_t room) {
    static const char LABEL[] = "\ntitle: ";
    const char *found = strstr(approval_kit_reply(), LABEL);
    title[0] = '\0';
    if (found == NULL) return;
    found += sizeof LABEL - 1u;
    (void)snprintf(title, room, "%.*s", (int)strcspn(found, "\n"), found);
}

bool walk_switch_back(ctest_t *test, uint16_t tool, const char *args) {
    walk_world *world = walk_now();
    const bool has_neighbour = walk_is_in_a_week() && world->neighbour_state == WALK_NEIGHBOUR_APPROVED && world->neighbour_sent == 0;
    walk_named post = {.utc = walk_goes_out_at(), .count = has_neighbour ? 2u : 1u};
    (void)walk_post_tool(test, POSTING_TOOL_SHOW, "");
    walk_read_title(post.title, sizeof post.title);
    walk_make_an_owner(test);
    CHECK(test, approval_kit_tool(test, tool, args));
    world->is_ahead = post.utc > walk_clock();
    world->is_named = post.title[0] != '\0' && walk_answer_names(approval_kit_reply(), &post);
    return true;
}

static char walk_letter_of(const char *name) {
    static const struct {
        const char *name;
        char letter;
    } STEPS[] = {{"reject", 'r'}, {"edit", 'e'}, {"route_ids_set", 'U'}, {"schedule", 'p'}};
    for (size_t index = 0; index < sizeof STEPS / sizeof STEPS[0]; index++) {
        if (strcmp(name, STEPS[index].name) == 0) return STEPS[index].letter;
    }
    return '\0';
}

bool walk_take(ctest_t *test, const walk_step *step) {
    const char letter = walk_letter_of(step->name);
    const size_t used = strlen(walk_now()->trail);
    (void)snprintf(walk_now()->trail + used, sizeof walk_now()->trail - used, "%s%s", used > 0 ? " " : "", step->name);
    if (letter != '\0') return walk_act(test, letter);
    if (strcmp(step->name, "approve") == 0) return walk_approve_as_told(test, step);
    if (strcmp(step->name, "resolve") == 0) return walk_resolve(test, step);
    if (strcmp(step->name, "manual_posted") == 0) return walk_post_the_pack(test, step);
    if (strcmp(step->name, "manual_skip") == 0) return walk_skip_the_pack(test, step);
    walk_do_by_hand(step);
    return strcmp(step->name, "show") == 0 || walk_act(test, 'w');
}

static void walk_answer_all(ctest_t *test) {
    for (uint32_t round = 0; round < 4u; round++) {
        walk_let_simple_look();
        walk_run();
        if (!walk_answer_call(test, WALK_OK)) return;
    }
}

void walk_settle(ctest_t *test) {
    if (walk_now()->call.is_open == 0) (void)walk_week_goes_out(test);
    walk_answer_all(test);
    if (walk_now()->call.is_open == 0 && walk_week_goes_out(test)) walk_answer_all(test);
}
