#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    OTHERS_DAY_S = 86400,
    OTHERS_FIVE_MINUTES_S = 300,
    OTHERS_HOUR_S = 3600,
    OTHERS_BRIEF = 4,
    OTHERS_QUICK = 14,
    OTHERS_SLOW = 28,
    OTHERS_SOON = POSTING_BENCH_START_UTC + 50,
    OTHERS_NUMBER_BYTES = 8,
    OTHERS_COMPLETED = 2,
    OTHERS_CANCELLED = 3,
    OTHERS_INSTAGRAM = 5,
    OTHERS_CONTAINER_FLAGS = EDITORIAL_CHAN_TWO_STEP | EDITORIAL_CHAN_HAS_ALBUM,
    OTHERS_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE
};

typedef struct others_place {
    const char *sent;
    const char *published;
    const char *refused;
    uint16_t flags;
    uint8_t channel;
    uint8_t reserved[5];
} others_place;

typedef struct others_case {
    const others_place *place;
    const char *steps;
    uint32_t count;
    uint32_t edits;
    bool is_week;
} others_case;

static const char OTHERS_BOT_REFUSES[] = "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message can't be edited\"}";
static const char OTHERS_PROFILE_REFUSES[] = "{\"error\":{\"code\":400,\"message\":\"not valid\",\"status\":\"INVALID_ARGUMENT\"}}";
static const char OTHERS_PAGE_REFUSES[] = "{\"error\":{\"message\":\"No\",\"code\":100}}";

static const others_place OTHERS_PLACES[] = {
    {.channel = 1, .flags = OTHERS_CAN_BOTH, .refused = OTHERS_BOT_REFUSES,
     .sent = "{\"ok\":true,\"result\":{\"message_id\":77,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}"},
    {.channel = 3, .flags = OTHERS_CAN_BOTH, .refused = OTHERS_PROFILE_REFUSES,
     .sent = "{\"name\":\"accounts/100001/locations/200002/localPosts/live77\",\"state\":\"LIVE\"}"},
    {.channel = 4, .flags = OTHERS_CAN_BOTH, .refused = OTHERS_PAGE_REFUSES,
     .sent = "{\"id\":\"101\",\"post_id\":\"100000000001_77\"}"},
    {.channel = OTHERS_INSTAGRAM, .flags = OTHERS_CONTAINER_FLAGS, .sent = "{\"id\":\"ctr_1\"}", .published = "{\"id\":\"med_1\"}"}};

static const char OTHERS_LOOKED[] =
    "{\"status_code\":\"FINISHED\",\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";
static _Alignas(8) uint8_t others_room[sizeof(editorial_pub_live) + OTHERS_NUMBER_BYTES];
static uint32_t others_read;
static uint32_t others_sends;
static uint32_t others_deletions;
static uint32_t others_edits;
static uint32_t others_made;
static bool others_refuses_edits;

static uint16_t others_next_call(void) {
    const posting_bench *bench = approval_kit_bench();
    rawfile_record record;
    outcall_go item;
    while (others_read < bench->area.used &&
           rawfile_parse(bench->area.bytes + others_read, bench->area.used - others_read, others_read, &record)) {
        others_read += record.size;
        if (record.head.kind != CHANNELS_OUTCALL_GO || record.head.len != sizeof item) continue;
        memcpy(&item, record.payload, sizeof item);
        if (item.operation != CHANNELS_OP_TOKEN_REFRESH) return item.operation;
    }
    return 0;
}

static void others_answer(ctest_t *test, const others_place *place, uint16_t operation) {
    const bool is_refused = operation == CHANNELS_OP_EDIT && others_refuses_edits;
    e2e_answer_spec answer = {.status = is_refused ? 400u : 200u, .exchanged = 1u, .body = place->sent};
    if (is_refused) answer.body = place->refused;
    if (operation == CHANNELS_OP_PUBLISH_STEP) answer.body = place->published;
    if (operation == CHANNELS_OP_CHECK) answer.body = OTHERS_LOOKED;
    others_sends += operation == (place->published == NULL ? CHANNELS_OP_SEND : CHANNELS_OP_PUBLISH_STEP) ? 1u : 0u;
    others_edits += operation == CHANNELS_OP_EDIT ? 1u : 0u;
    others_deletions += operation == CHANNELS_OP_DELETE ? 1u : 0u;
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void others_wait(ctest_t *test, const others_place *place, uint32_t ticks, uint32_t step_s) {
    for (uint32_t index = 0; index < ticks; index++) {
        uint16_t operation;
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, step_s), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
        operation = others_next_call();
        if (operation != 0) others_answer(test, place, operation);
    }
}

static void others_fold(uint16_t kind, const void *payload, size_t bytes) {
    posting_bench *bench = approval_kit_bench();
    const ev_head head = {.len = (uint32_t)bytes, .kind = kind, .seq = bench->next_seq++, .time_us = (int64_t)POSTING_BENCH_START_UTC * 1000000};
    evstep_fold(&bench->plan, 0, &head, payload);
}

static void others_one_is_published(const others_place *place, uint32_t number) {
    editorial_post_drafted post = {.event_start_utc = APPROVAL_KIT_START + 30 * (int64_t)OTHERS_DAY_S, .revision = 1, .channel = place->channel,
                                   .brand = 1, .lang = {'e', 'n'}, .origin = 1};
    editorial_pub_due due = {.due_utc = POSTING_BENCH_START_UTC, .revision = 1, .channel = place->channel, .mode = 3};
    editorial_pub_live live = {.channel = place->channel, .actor = 1, .confirmed = 1, .remote_id_bytes = OTHERS_NUMBER_BYTES,
                               .live_utc = POSTING_BENCH_START_UTC};
    posting_bench_id(post.post_id, 0xa1u, number);
    posting_bench_id(post.event_id, 0xa2u, number);
    posting_bench_id(due.pub_id, 0xa3u, number);
    memcpy(due.post_id, post.post_id, sizeof due.post_id);
    memcpy(live.pub_id, due.pub_id, sizeof live.pub_id);
    memcpy(others_room, &live, sizeof live);
    memset(others_room + sizeof live, '9', OTHERS_NUMBER_BYTES);
    others_fold(EDITORIAL_POST_DRAFTED, &post, sizeof post);
    others_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    others_fold(EDITORIAL_PUB_LIVE, others_room, sizeof others_room);
}

static void others_come(const others_case *item) {
    for (uint32_t index = 0; index < item->count; index++) others_one_is_published(item->place, ++others_made);
}

static void others_week(ctest_t *test, const others_case *item) {
    const editorial_rule_cadence_set rhythm = {.lead_s = 3600, .max_per_day = 4, .channel = item->place->channel, .pref_hour = 11};
    const editorial_rule_week_batch rule = {.channel = item->place->channel, .enabled = 1};
    if (!item->is_week) return;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule), EVSTEP_DONE);
}

static void others_step(ctest_t *test, const others_case *item, char step) {
    switch (step) {
    case 'o': others_come(item); break;
    case 'm': approval_kit_event(test, APPROVAL_KIT_START + OTHERS_DAY_S, 1); break;
    case 'E': approval_kit_event(test, APPROVAL_KIT_START, OTHERS_COMPLETED); break;
    case 'k': approval_kit_event(test, APPROVAL_KIT_START, OTHERS_CANCELLED); break;
    case 'V': approval_kit_move_place(test); break;
    case 'e': (void)approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Rewritten\""); break;
    case 'a': (void)approval_kit_approve(test); break;
    case 'p': (void)approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""); break;
    default: others_wait(test, item->place, OTHERS_BRIEF, 60); break;
    }
}

static void others_go_live(ctest_t *test, const others_case *item) {
    others_read = 0;
    others_sends = 0;
    others_deletions = 0;
    others_edits = 0;
    others_made = 0;
    approval_kit_open(test, item->place->channel, item->place->flags);
    approval_kit_schedule(test, item->place->channel, OTHERS_SOON);
    others_wait(test, item->place, OTHERS_QUICK, 60);
    CHECK_EQ_U64(test, others_sends, 1);
}

static void others_play(ctest_t *test, const others_case *item) {
    others_go_live(test, item);
    others_week(test, item);
    for (size_t index = 0; item->steps[index] != 0; index++) others_step(test, item, item->steps[index]);
    others_wait(test, item->place, OTHERS_QUICK, OTHERS_FIVE_MINUTES_S);
    others_step(test, item, 'p');
    others_wait(test, item->place, OTHERS_SLOW, OTHERS_HOUR_S);
    CHECK_EQ_U64(test, others_sends, 1);
    CHECK_EQ_U64(test, others_deletions, item->place->channel != OTHERS_INSTAGRAM && strchr(item->steps, 'k') != NULL ? 1 : 0);
    CHECK_EQ_U64(test, others_edits, item->place->channel == OTHERS_INSTAGRAM ? 0 : item->edits);
    (void)printf("others: channel %u, %u others, week %d, steps %s: %u sent, %u changed\n", item->place->channel, item->count,
                 item->is_week ? 1 : 0, item->steps, others_sends, others_edits);
}

static void others_every_place(ctest_t *test, const char *steps, uint32_t edits) {
    static const uint32_t COUNTS[] = {0, 127, 128, 200};
    for (size_t place = 0; place < sizeof OTHERS_PLACES / sizeof OTHERS_PLACES[0]; place++) {
        for (size_t count = 0; count < 2 * (sizeof COUNTS / sizeof COUNTS[0]); count++) {
            const others_case item = {.place = &OTHERS_PLACES[place], .steps = steps, .count = COUNTS[count / 2], .edits = edits,
                                      .is_week = count % 2 != 0};
            others_play(test, &item);
        }
    }
}

static void t_others_after_the_event_moved(ctest_t *test) {
    others_refuses_edits = false;
    others_every_place(test, "mtoea", 1);
}

static void t_others_before_the_event_moves(ctest_t *test) {
    others_refuses_edits = false;
    others_every_place(test, "omtea", 1);
}

static void t_others_between_the_new_text_and_its_approval(ctest_t *test) {
    others_refuses_edits = false;
    others_every_place(test, "eoa", 1);
}

static void t_others_between_two_new_texts(ctest_t *test) {
    others_refuses_edits = false;
    others_every_place(test, "eoea", 1);
}

static void t_others_after_the_approval(ctest_t *test) {
    others_refuses_edits = false;
    others_every_place(test, "eao", 1);
}

static void t_others_when_the_channel_refuses_the_change(ctest_t *test) {
    others_refuses_edits = true;
    others_every_place(test, "eoat", 1);
    others_every_place(test, "oeatea", 2);
}

static void t_others_when_the_destination_changed(ctest_t *test) {
    others_refuses_edits = false;
    others_every_place(test, "Voea", 0);
    others_every_place(test, "eoVa", 0);
}

static void t_others_when_the_event_is_cancelled(ctest_t *test) {
    others_refuses_edits = false;
    others_every_place(test, "koea", 0);
}

static void t_others_when_the_event_is_completed(ctest_t *test) {
    others_refuses_edits = false;
    others_every_place(test, "Eoea", 1);
}

static void others_on_instagram(ctest_t *test, uint32_t count) {
    const others_case item = {.place = &OTHERS_PLACES[3], .steps = "mtoea", .count = count, .is_week = true};
    others_refuses_edits = false;
    others_play(test, &item);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, !approval_kit_says("waiting: 0"));
}

static void t_others_on_instagram_with_127(ctest_t *test) { others_on_instagram(test, 127); }
static void t_others_on_instagram_with_128(ctest_t *test) { others_on_instagram(test, 128); }
static void t_others_on_instagram_with_200(ctest_t *test) { others_on_instagram(test, 200); }

static void t_others_a_thousand_on_instagram(ctest_t *test) {
    const others_case item = {.place = &OTHERS_PLACES[3], .steps = "mtoea", .count = 1000, .is_week = true};
    others_refuses_edits = false;
    others_play(test, &item);
}

CTEST_SUITE("posting_others",
            {"after_the_event_moved", t_others_after_the_event_moved},
            {"before_the_event_moves", t_others_before_the_event_moves},
            {"between_the_new_text_and_its_approval", t_others_between_the_new_text_and_its_approval},
            {"between_two_new_texts", t_others_between_two_new_texts},
            {"after_the_approval", t_others_after_the_approval},
            {"when_the_channel_refuses_the_change", t_others_when_the_channel_refuses_the_change},
            {"when_the_destination_changed", t_others_when_the_destination_changed},
            {"when_the_event_is_cancelled", t_others_when_the_event_is_cancelled},
            {"when_the_event_is_completed", t_others_when_the_event_is_completed},
            {"on_instagram_with_127", t_others_on_instagram_with_127},
            {"on_instagram_with_128", t_others_on_instagram_with_128},
            {"on_instagram_with_200", t_others_on_instagram_with_200},
            {"a_thousand_on_instagram", t_others_a_thousand_on_instagram})
