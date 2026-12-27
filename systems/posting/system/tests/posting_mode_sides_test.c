#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    SIDES_FIRST = 2,
    SIDES_CHANNELS = 15,
    SIDES_KINDS = 6,
    SIDES_LONGEST = 3,
    SIDES_WORD = 8
};

static uint32_t sides_kind_at(uint32_t story, uint32_t steps, uint32_t step) {
    for (uint32_t left = steps - 1u; left > step; left--) story /= SIDES_KINDS;
    return story % SIDES_KINDS;
}

static uint8_t sides_mode(uint32_t kind) {
    static const uint8_t MODES[SIDES_KINDS] = {EDITORIAL_MODE_API, EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_DESK,
                                               EDITORIAL_MODE_API, EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_DESK};
    return MODES[kind];
}

static bool sides_is_descriptor(uint32_t kind) {
    return kind >= SIDES_KINDS / 2;
}

static void sides_say(ctest_t *test, uint8_t channel, uint32_t kind) {
    unsigned char room[sizeof(editorial_channel_desc) + SIDES_WORD] = {0};
    const editorial_channel_set setting = {.channel = channel, .mode = sides_mode(kind), .enabled = 1, .lang_count = 1, .name_bytes = 4};
    const editorial_channel_desc desc = {.channel = channel, .mode = sides_mode(kind), .outcome_class = EDITORIAL_CLASS_RECORD_ONLY, .enabled = 1,
                                         .service = sides_mode(kind) == EDITORIAL_MODE_API ? 1 : 0, .lang_count = 1, .langs = "en",
                                         .image_max = 1, .name_bytes = 4};
    const uint32_t bytes = sides_is_descriptor(kind) ? sizeof desc : sizeof setting;
    if (sides_is_descriptor(kind)) memcpy(room, &desc, sizeof desc);
    else memcpy(room, &setting, sizeof setting);
    memcpy(room + bytes, "chan", 4);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), sides_is_descriptor(kind) ? EDITORIAL_CHANNEL_DESC : EDITORIAL_CHANNEL_SET,
                                          room, bytes + 4u), EVSTEP_DONE);
}

static uint8_t sides_wanted(uint32_t story, uint32_t steps) {
    uint8_t last[2] = {0};
    uint8_t by_hand = 0;
    for (uint32_t step = 0; step < steps; step++) {
        const uint32_t kind = sides_kind_at(story, steps, step);
        last[sides_is_descriptor(kind) ? 1 : 0] = sides_mode(kind);
    }
    for (uint32_t step = 0; step < steps; step++) {
        const uint32_t kind = sides_kind_at(story, steps, step);
        const uint8_t counts = last[sides_is_descriptor(kind) ? 1 : 0];
        if (counts != EDITORIAL_MODE_API) by_hand = counts;
    }
    return by_hand == 0 ? EDITORIAL_MODE_API : by_hand;
}

static void sides_check(ctest_t *test, uint8_t channel, uint8_t wanted) {
    const posting_bench *bench = approval_kit_bench();
    const posting_content_channel *content = &posting_bench_content(bench)->channels[channel - 1u];
    const publications_channel *pubs = publications_channel_of(posting_bench_pubs(bench), channel);
    CHECK_EQ_U64(test, content->mode, wanted);
    CHECK_EQ_U64(test, content->has_desc == 0 ? wanted : content->desc.mode, wanted);
    CHECK_EQ_U64(test, posting_bench_sync(bench)->channels[channel - 1u].mode, wanted);
    CHECK_EQ_U64(test, posting_channel_mode_of(posting_bench_watch(bench)->channels[channel - 1u].mode_said), wanted);
    CHECK_EQ_U64(test, schedule_channel_mode(posting_bench_schedule(bench), channel), wanted);
    CHECK(test, pubs != NULL);
    if (pubs != NULL) CHECK_EQ_U64(test, pubs->mode, wanted);
}

static void sides_play(ctest_t *test, uint32_t steps, uint32_t stories) {
    for (uint32_t first = 0; first < stories; first += SIDES_CHANNELS) {
        approval_kit_open(test, 1, 0);
        for (uint8_t channel = SIDES_FIRST; channel < SIDES_FIRST + SIDES_CHANNELS; channel++) {
            const uint32_t story = first + channel - SIDES_FIRST;
            if (story >= stories) break;
            for (uint32_t step = 0; step < steps; step++) sides_say(test, channel, sides_kind_at(story, steps, step));
            sides_check(test, channel, sides_wanted(story, steps));
        }
    }
}

static void t_mode_sides_every_order_in_every_fold(ctest_t *test) {
    uint32_t stories = 1;
    for (uint32_t steps = 1; steps <= SIDES_LONGEST; steps++) {
        stories *= SIDES_KINDS;
        sides_play(test, steps, stories);
    }
}

static void sides_describe(ctest_t *test, uint8_t mode, uint8_t service) {
    unsigned char room[sizeof(editorial_channel_desc) + SIDES_WORD] = {0};
    const editorial_channel_desc desc = {.channel = SIDES_FIRST, .mode = mode, .outcome_class = EDITORIAL_CLASS_LISTING, .enabled = 1,
                                         .service = service, .lang_count = 1, .langs = "en", .image_max = 1, .name_bytes = 4};
    memcpy(room, &desc, sizeof desc);
    memcpy(room + sizeof desc, "chan", 4);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_DESC, room, sizeof desc + 4u), EVSTEP_DONE);
}

static void sides_check_service(ctest_t *test, uint8_t wanted) {
    CHECK_EQ_U64(test, posting_bench_sync(approval_kit_bench())->channels[SIDES_FIRST - 1].service, wanted);
    CHECK_EQ_U64(test, posting_bench_watch(approval_kit_bench())->channels[SIDES_FIRST - 1].service, wanted);
}

static void t_mode_sides_sending_and_watching_keep_the_same_service(ctest_t *test) {
    for (uint32_t setting = 0; setting < SIDES_KINDS / 2; setting++) {
        approval_kit_open(test, 1, 0);
        sides_describe(test, EDITORIAL_MODE_API, 3);
        sides_say(test, SIDES_FIRST, setting);
        sides_check_service(test, 3);
        sides_describe(test, EDITORIAL_MODE_MANUAL, 0);
        sides_check_service(test, 3);
        sides_describe(test, EDITORIAL_MODE_API, 0);
        sides_check_service(test, 0);
        sides_describe(test, EDITORIAL_MODE_DESK, 4);
        sides_check_service(test, 4);
    }
}

CTEST_SUITE("posting_mode_sides", {"every_order_in_every_fold", t_mode_sides_every_order_in_every_fold},
            {"sending_and_watching_keep_the_same_service", t_mode_sides_sending_and_watching_keep_the_same_service})
