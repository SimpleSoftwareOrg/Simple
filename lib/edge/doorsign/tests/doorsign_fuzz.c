#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/edge/doorsign/tests/doorsign_kit.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/rt/evcat/evcat.h"

enum { PLACE_BASE = 256, STEP = 3 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static doorsign_kit_world *world_ready(void) {
    static doorsign_kit_world *world;
    if (world == NULL) {
        world = doorsign_kit_fresh();
        world->request.person = DOORSIGN_KIT_ADA;
    }
    memset(&world->memory.table, 0, sizeof world->memory.table);
    world->numbers.last_session = 0;
    return world;
}

static void answer_checked(const doortalk_result *result) {
    static char scratch[DOORTALK_ANSWER_ROOM];
    jpull_t parser;
    jpull_tok_t token;
    require(jpull_init(&parser, scratch, sizeof scratch, NULL));
    require(jpull_feed(&parser, (core_str_t){result->answer, result->answer_bytes}, true));
    require(jpull_next(&parser, &token) == JP_BEGIN_OBJ);
    while (token.kind != JP_END) {
        require(jpull_next(&parser, &token) != JP_ERROR);
    }
}

static void events_checked(const doortalk_result *result) {
    for (size_t index = 0; index < result->event_count; index++) {
        const doortalk_event *event = &result->events[index];
        uint32_t bytes = event->bytes & UINT32_MAX;
        require(evcat_layout(event->entry, event->payload, bytes) == EVCAT_VALID);
        require(evcat_values(event->entry, event->payload, bytes) == EVCAT_VALID);
    }
}

static void begin_with(const uint8_t *data, size_t size) {
    doorsign_kit_world *world = world_ready();
    const doortalk_result *result = &world->memory.result;
    world->request.body = (core_str_t){(const char *)data, size};
    doorsign_begin(&world->setup, &world->request, &world->memory);
    answer_checked(result);
    require(result->event_count == 0u && result->token[0] == '\0' && result->act == 0u);
    require(world->memory.table.count == (result->status == DOORTALK_GOOD ? 1u : 0u));
}

static void good_checked(const doorsign_kit_world *world, bool for_act) {
    const doortalk_result *result = &world->memory.result;
    const ev_entry *wanted = for_act ? &acts_agreed_entry : &passkeys_session_opened_entry;
    require(result->event_count == 2u && result->events[0].entry == &passkeys_used_entry);
    require(result->events[1].entry == wanted && (result->act != 0u) == for_act);
    require((result->token[0] == '\0') == for_act && world->memory.table.count == 0u);
}

static void refused_checked(const doorsign_kit_world *world) {
    const doortalk_result *result = &world->memory.result;
    require(result->status == DOORTALK_NOT_ACCEPTED && doorsign_kit_answered(world, "{}"));
    require(result->event_count == 1u && result->events[0].entry == &passkeys_refused_entry);
    require(result->token[0] == '\0' && result->act == 0u);
}

static void send_checked(doorsign_kit_world *world, bool good, bool for_act) {
    require((doorsign_kit_send(world) == DOORTALK_GOOD) == good);
    events_checked(&world->memory.result);
    if (good) {
        good_checked(world, for_act);
    } else {
        refused_checked(world);
    }
}

static void finish_with(const uint8_t *data, size_t size, bool for_act) {
    static char good[DOORSIGN_KIT_BODY_ROOM];
    doorsign_kit_world *world = world_ready();
    size_t length;
    bool open;
    doorsign_kit_ask(world, for_act ? doorsign_kit_act : doorsign_kit_sign_in, DOORSIGN_KIT_PHONE_SYNCED);
    doorsign_kit_write_body(world);
    memcpy(good, world->body, sizeof good);
    length = strlen(good);
    for (size_t index = 0; index + STEP <= size; index += STEP) {
        size_t place = (data[index] * (size_t)PLACE_BASE + data[index + 1]) % length;
        world->body[place] = good[place] ^ (char)(data[index + 2] & INT8_MAX);
    }
    send_checked(world, memcmp(good, world->body, sizeof good) == 0, for_act);
    open = world->memory.table.count == 1u;
    memcpy(world->body, good, sizeof good);
    send_checked(world, open, for_act);
    send_checked(world, false, for_act);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2) {
        return 0;
    }
    if (data[0] % 2u == 0u) {
        begin_with(data + 1, size - 1);
    } else {
        finish_with(data + 2, size - 2, data[1] % 2u == 1u);
    }
    return 0;
}
