#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/house/shared/house_access/house_access.h"
#include "systems/house/shared/house_access/tests/house_access_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { POOL = 4, SPOTS = 4, LINKS = 2048 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t offset;
} reader;

typedef struct world {
    house_caller caller;
    int32_t today;
    house_case_facts pool[POOL];
    const house_case_facts *links[LINKS];
    house_profile_facts profile;
    house_media_facts media;
    house_article_facts article;
} world;

static world scene;

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take_byte(reader *input) {
    if (input->offset >= input->size) return 0;
    uint8_t value = input->data[input->offset];
    input->offset++;
    return value;
}

static uint32_t take_u32(reader *input) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < 4; index++) value = value << 8 | take_byte(input);
    return value;
}

static uint32_t pick_person(reader *input) {
    static const uint32_t edges[] = {0, 9, 10, 1, UINT32_MAX};
    uint8_t selector = take_byte(input);
    if (selector % 6u == 5u) return take_u32(input);
    return edges[selector % 6u];
}

static uint8_t pick_small(reader *input, uint32_t limit) {
    static const uint8_t smalls[] = {0, 1, 2, 3, 4, 5, 6};
    uint32_t selector = take_byte(input);
    if (selector >= 224u) return take_byte(input);
    return smalls[selector % limit % 7u];
}

static int32_t near_day(int32_t today, uint32_t selector) {
    if (selector == 1u && today > INT32_MIN) return today - 1;
    if (selector == 2u && today < INT32_MAX) return today + 1;
    return today;
}

static int32_t pick_day(reader *input, int32_t today) {
    static const int32_t edges[] = {INT32_MIN, INT32_MIN + 1, -1, 0, 1, INT32_MAX - 1, INT32_MAX};
    uint32_t selector = take_byte(input) % 11u;
    if (selector < 7u) return edges[selector];
    if (selector < 10u) return near_day(today, selector - 7u);
    uint32_t raw = take_u32(input);
    int32_t value;
    memcpy(&value, &raw, sizeof value);
    return value;
}

static uint32_t pick_count(reader *input, uint32_t cap) {
    uint32_t selector = take_byte(input);
    if (selector < 128u) return selector % (cap + 3u);
    if (selector < 192u) return cap + selector % 3u - 1u;
    if (selector < 224u) return UINT32_MAX;
    return take_u32(input);
}

static const house_case_facts *pick_case(reader *input) {
    uint32_t selector = take_byte(input) % (POOL + 1u);
    return selector == POOL ? NULL : &scene.pool[selector];
}

static void fill_grant(reader *input, house_grant *grant) {
    grant->person = pick_person(input);
    grant->level = pick_small(input, 4);
    uint32_t ends = take_byte(input);
    grant->ends = (ends & 1u) != 0;
    grant->end_day = pick_day(input, scene.today);
}

static void fill_case(reader *input, house_case_facts *facts) {
    uint32_t selector = take_byte(input);
    facts->case_id = selector < 192u ? selector % 3u : take_u32(input);
    uint32_t erased = take_byte(input);
    facts->erased = erased % 5u == 0u;
    facts->grant_count = pick_count(input, HOUSE_GRANTS_MAX);
    for (uint32_t index = 0; index < HOUSE_GRANTS_MAX; index++) fill_grant(input, &facts->grants[index]);
}

static void fill_links(reader *input) {
    static const uint32_t spots[] = {0, 1, 2, LINKS - 2, LINKS - 1};
    memset(scene.links, 0, sizeof scene.links);
    for (uint32_t count = 0; count < SPOTS; count++) {
        uint32_t selector = take_byte(input);
        uint32_t spot = selector < 160u ? spots[selector % 5u] : take_u32(input) % LINKS;
        scene.links[spot] = pick_case(input);
    }
    uint32_t bare = take_byte(input);
    scene.profile.links = bare % 8u == 0u ? NULL : scene.links;
    scene.profile.link_count = pick_count(input, LINKS);
    uint32_t erased = take_byte(input);
    scene.profile.erased = erased % 5u == 0u;
}

static void fill_world(reader *input) {
    scene.caller.person = pick_person(input);
    scene.caller.caller_class = pick_small(input, 5);
    scene.caller.role = pick_small(input, 4);
    uint32_t active = take_byte(input);
    scene.caller.active = active % 6u != 0u;
    uint32_t door = take_byte(input);
    scene.caller.door = (door & 1u) != 0;
    scene.today = pick_day(input, 0);
    for (uint32_t index = 0; index < POOL; index++) fill_case(input, &scene.pool[index]);
    fill_links(input);
    scene.media.scope = pick_small(input, 6);
    scene.media.scope_case = pick_case(input);
    scene.article.access = pick_small(input, 4);
}

static void same(house_verdict actual, house_verdict expected) {
    require(actual.answer == expected.answer && actual.audit == expected.audit);
    require(actual.answer != HOUSE_NOT_FOUND || actual.audit == HOUSE_REFUSED || actual.audit == HOUSE_NOT_FOUND);
}

static void judge_case(house_case_ask *ask) {
    house_verdict actual = house_access_case(&scene.caller, ask);
    same(actual, house_access_model_case(&scene.caller, ask));
    if (actual.answer != HOUSE_NOT_FOUND || ask->profile != NULL) return;
    const house_case_facts *kept = ask->target;
    ask->target = NULL;
    require(house_access_case(&scene.caller, ask).answer == HOUSE_NOT_FOUND);
    ask->target = kept;
}

static void judge_cases(reader *input) {
    house_case_ask ask = {.target = pick_case(input), .today = scene.today};
    uint32_t bare = take_byte(input);
    ask.profile = bare % 3u == 0u ? NULL : &scene.profile;
    fill_grant(input, &ask.grant);
    for (uint8_t action = 0; action <= 21; action++) {
        ask.action = action;
        judge_case(&ask);
    }
    ask.action = take_byte(input);
    judge_case(&ask);
}

static void judge_media(reader *input) {
    house_media_ask ask = {.media = &scene.media, .destination = pick_case(input), .today = scene.today};
    uint32_t bare = take_byte(input);
    if (bare % 6u == 0u) ask.media = NULL;
    for (uint8_t into = 0; into <= 3; into++) {
        ask.into = into;
        if (into == 3) ask.into = pick_small(input, 4);
        same(house_access_media_get(&scene.caller, &ask), house_access_model_media_get(&scene.caller, &ask));
        same(house_access_media_attach(&scene.caller, &ask), house_access_model_media_attach(&scene.caller, &ask));
    }
}

static void judge_knowhow(reader *input) {
    house_knowhow_ask ask = {.article = &scene.article};
    uint32_t bare = take_byte(input);
    if (bare % 6u == 0u) ask.article = NULL;
    for (uint8_t action = 0; action <= 15; action++) {
        ask.action = action;
        if (action == 15) ask.action = take_byte(input);
        same(house_access_knowhow(&scene.caller, &ask), house_access_model_knowhow(&scene.caller, &ask));
    }
    house_knowhow_ask list_ask = {.article = NULL, .action = HOUSE_KNOWHOW_LIST};
    bool model_opens = house_access_model_knowhow(&scene.caller, &list_ask).answer == HOUSE_ALLOWED;
    require(house_access_knowhow_opens(&scene.caller) == model_opens);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {.data = data, .size = size, .offset = 0};
    fill_world(&input);
    judge_cases(&input);
    judge_media(&input);
    judge_knowhow(&input);
    return 0;
}
