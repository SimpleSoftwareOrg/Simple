#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/edge/dooradd/tests/dooradd_kit.h"

enum { STEPS_MOST = 32, LINKS = STEPS_MOST + 1, HELD = 4, LINK_BODY = 128, LINK_START = 39, START_RANDOM = 200, CHANGED = 0x80,
       WEEK_LESS_A_MINUTE = CHANGED + 4, FIRST_STEPS = 8 };

static const int64_t minute_us = 60000000;
static const int64_t day_us = INT64_C(86400000000);

typedef enum way { WAY_NONE = 0, WAY_CODE, WAY_LINK, WAY_ACT } way;

typedef struct held_answer {
    passkeysim_answer sent;
    way way;
    uint64_t number;
    int64_t until_us;
    uint8_t browser;
    bool faulty;
} held_answer;

typedef struct first_steps {
    uint8_t steps[FIRST_STEPS][2];
    size_t count;
} first_steps;

typedef struct model {
    held_answer held[HELD];
    char links[LINKS][DOORTALK_TOKEN_SIGNS + 1];
    uint32_t link_numbers[LINKS];
    int64_t link_until_us[LINKS];
    bool link_used[LINKS];
    char signs[DOORADD_CODE_SIGNS + 1];
    int64_t code_until_us;
    uint64_t code_number;
    uint64_t act_used;
    int64_t act_until_us;
    size_t link_count;
    uint32_t wrong;
    uint32_t owners;
    bool code_alive;
    bool rescue;
} model;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char *const addresses[] = {dooradd_kit_ada, dooradd_kit_cyd, dooradd_kit_ben, "eve@example.org"};
static dooradd_kit_world *world;
static model now;

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint32_t owner_number(void) { return world->members.count == 0u ? 1u : world->members.rows[0].person; }

static bool code_good(void) {
    return now.code_alive && now.wrong < DOORADD_CODE_TRIES && world->request.now_us < now.code_until_us;
}

static void code_step(uint8_t choice) {
    bool rescue = choice % 2u == 1u;
    dooradd_code_answer answer = dooradd_kit_code(world, rescue ? dooradd_kit_ada : NULL);
    if (rescue) {
        require((answer == DOORADD_CODE_MADE) == (now.owners == 1u && world->members.rows[0].owner == 1u &&
                                                  memcmp(world->members.rows[0].address_digest,
                                                         world->owners.rows[0].address_digest, PEOPLE_DIGEST_BYTES) == 0));
    } else {
        require((answer == DOORADD_CODE_MADE) == (now.owners == 0u));
    }
    if (answer != DOORADD_CODE_MADE) {
        require(world->signs[0] == '\0');
        return;
    }
    memcpy(now.signs, world->signs, sizeof now.signs);
    now.code_until_us = world->request.now_us + 10 * minute_us;
    now.code_number++;
    now.wrong = 0;
    now.rescue = rescue;
    now.code_alive = true;
}

static void hold(way kind, uint64_t number, uint8_t choice) {
    held_answer *held = &now.held[choice % HELD];
    passkeysim_fault fault = choice % 16u == 15u ? PASSKEYSIM_NOT_VERIFIED : PASSKEYSIM_NO_FAULT;
    if (dooradd_kit_make(world, choice % 4u, fault) != PASSKEYSIM_OK) {
        held->way = WAY_NONE;
        return;
    }
    *held = (held_answer){.sent = world->sent, .way = kind, .number = number, .browser = world->browser[0],
                          .until_us = world->request.now_us + DOORTALK_MINUTES * minute_us, .faulty = fault != PASSKEYSIM_NO_FAULT};
}

static void begin_code_once(uint8_t choice) {
    char signs[DOORADD_CODE_SIGNS + 1];
    size_t address = choice / 16u % 4u;
    bool changed = (choice & CHANGED) != 0u;
    bool wanted = code_good() && !changed && address < (now.rescue ? 1u : 2u);
    memcpy(signs, now.signs, sizeof signs);
    signs[0] = changed ? '0' : signs[0];
    if (code_good() && !wanted) {
        now.wrong++;
    }
    require((dooradd_kit_begin_code(world, addresses[address], signs) == DOORTALK_GOOD) == wanted);
    if (wanted) {
        hold(WAY_CODE, now.code_number, choice);
    }
}

static void begin_code_step(uint8_t choice) {
    size_t times = (choice & CHANGED) != 0u ? 1u + choice % 6u : 1u;
    for (size_t index = 0; index < times; index++) {
        begin_code_once(choice);
    }
}

static void invite_step(uint8_t choice) {
    char body[LINK_BODY];
    uint32_t person = choice / 4u % 4u == 0u ? owner_number() : choice / 4u % 4u;
    core_buf_t out;
    require(core_buf_init(&out, body, sizeof body));
    core_buf_put_str(&out, core_str_from_cstr("{\"address\":\""));
    core_buf_put_str(&out, core_str_from_cstr(addresses[choice % 4u]));
    core_buf_put_str(&out, core_str_from_cstr("\",\"name\":\"Ben B.\"}"));
    if (dooradd_kit_invite(world, person, core_buf_cstr(&out)) != DOORTALK_GOOD) {
        require(world->memory.result.event_count == 0u);
        return;
    }
    require(now.owners == 1u && person == owner_number());
    memcpy(now.links[now.link_count], world->memory.result.answer + LINK_START, DOORTALK_TOKEN_SIGNS);
    dooradd_kit_fold(world);
    now.link_numbers[now.link_count] = world->invites.last;
    now.link_until_us[now.link_count] = world->request.now_us + 7 * day_us;
    now.link_count++;
}

static void begin_link_step(uint8_t choice) {
    char body[LINK_BODY];
    size_t place = now.link_count == 0u ? 0u : choice / 4u % now.link_count;
    core_buf_t out;
    require(core_buf_init(&out, body, sizeof body));
    core_buf_put_str(&out, core_str_from_cstr("{\"way\":\"invite\",\"code\":\""));
    core_buf_put_str(&out, core_str_from_cstr(now.links[place]));
    core_buf_put_str(&out, core_str_from_cstr("\"}"));
    if (dooradd_kit_begin(world, core_buf_cstr(&out)) != DOORTALK_GOOD) {
        return;
    }
    require(now.link_count > 0u && !now.link_used[place] && world->request.now_us < now.link_until_us[place]);
    hold(WAY_LINK, now.link_numbers[place], choice);
}

static void second_step(uint8_t choice) {
    world->request.person = owner_number();
    if (choice % 4u == 0u) {
        (void)dooradd_kit_begin(world, "{\"way\":\"second\"}");
        dooradd_kit_fold(world);
    } else if (choice % 4u == 1u && world->acts.count == 1u) {
        (void)dooradd_kit_yes(world);
        now.act_until_us = world->request.now_us + 10 * minute_us;
    } else if (dooradd_kit_begin(world, "{\"way\":\"second\",\"act\":500}") == DOORTALK_GOOD) {
        require(world->acts.rows[0].person == world->request.person && world->request.now_us < now.act_until_us);
        require(world->acts.rows[0].act == DOORADD_KIT_FIRST_ACT && now.act_used == 0u);
        hold(WAY_ACT, DOORADD_KIT_FIRST_ACT, choice / 4u);
    }
    world->request.person = 0;
}

static void link_ended(uint64_t number) {
    for (size_t index = 0; index < now.link_count; index++) {
        if (now.link_numbers[index] == number) {
            require(!now.link_used[index] && world->request.now_us < now.link_until_us[index]);
            now.link_used[index] = true;
        }
    }
}

static void way_ended(const held_answer *held) {
    require(held->way != WAY_CODE || (code_good() && held->number == now.code_number));
    require(held->way != WAY_ACT || (now.act_used == 0u && world->request.now_us < now.act_until_us));
    if (held->way == WAY_CODE) {
        now.code_alive = false;
        now.owners = 1;
    }
    if (held->way == WAY_ACT) {
        now.act_used = held->number;
    }
    if (held->way == WAY_LINK) {
        link_ended(held->number);
    }
}

static bool finished(const held_answer *held) {
    world->sent = held->sent;
    world->request.person = held->way == WAY_ACT ? owner_number() : 0u;
    (void)dooradd_kit_finish(world, "Laptop");
    world->request.person = 0;
    require((world->memory.result.status == DOORTALK_GOOD) == (world->memory.result.event_count > 0u));
    return world->memory.result.status == DOORTALK_GOOD;
}

static void finish_step(uint8_t choice) {
    static doortalk_result result;
    held_answer *held = &now.held[choice % HELD];
    if (held->way == WAY_NONE || !finished(held)) {
        return;
    }
    require(!held->faulty && held->browser == world->browser[0] && world->request.now_us < held->until_us);
    way_ended(held);
    result = world->memory.result;
    for (size_t index = 0; index < HELD; index++) {
        const held_answer *other = &now.held[index];
        require(other->way != held->way || other->number != held->number || !finished(other));
    }
    world->memory.result = result;
    dooradd_kit_fold(world);
}

static void log_checked(void) {
    static const char *const names[] = {"example.org", "Ben B.", "Laptop"};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        require(!dooradd_kit_logged(world, core_str_from_cstr(names[index])));
    }
    for (size_t index = 0; index < now.link_count; index++) {
        require(!dooradd_kit_logged(world, core_str_from_cstr(now.links[index])));
    }
    require(now.signs[0] == '\0' || !dooradd_kit_logged(world, core_str_from_cstr(now.signs)));
}

static int64_t time_passed(uint8_t choice) {
    return (choice & CHANGED) != 0u ? (1 + choice % 7u) * day_us - minute_us : choice % 8u * minute_us;
}

static void step(uint8_t kind, uint8_t choice) {
    static void (*const steps[])(uint8_t choice) = {code_step, begin_code_step, invite_step, begin_link_step,
                                                    second_step, finish_step, finish_step};
    size_t place = kind % (sizeof steps / sizeof steps[0] + 2u);
    if (place < sizeof steps / sizeof steps[0]) {
        steps[place](choice);
    } else if (place == sizeof steps / sizeof steps[0]) {
        world->request.now_us += time_passed(choice);
    } else {
        world->browser[0] = choice % 2u;
    }
}

static void begun_with(uint8_t start) {
    static const first_steps starts[] = {
        {.count = 0},
        {{{0, 0}, {1, 0}, {5, 0}}, 3},
        {{{0, 0}, {1, 0}, {5, 0}, {2, 2}}, 4},
        {{{0, 0}, {1, 0}, {5, 0}, {4, 0}, {4, 1}}, 5},
        {{{0, 0}, {1, 0}, {5, 0}, {2, 2}, {7, WEEK_LESS_A_MINUTE}, {3, 0}}, 6},
        {{{0, 0}, {1, 0}, {5, 0}, {4, 0}, {4, 1}, {7, 7}, {7, 2}, {4, 2}}, 8},
    };
    const first_steps *first = &starts[start % (sizeof starts / sizeof starts[0])];
    for (size_t index = 0; index < first->count; index++) {
        dooradd_kit_random(world, (START_RANDOM + index) & UINT8_MAX);
        step(first->steps[index][0], first->steps[index][1]);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&now, 0, sizeof now);
    world = dooradd_kit_fresh();
    begun_with(size == 0 ? 0u : data[0]);
    for (size_t index = 1; index + 1u < size && index / 2u < STEPS_MOST; index += 2) {
        dooradd_kit_random(world, (index + 1u) & UINT8_MAX);
        step(data[index], data[index + 1]);
        require(world->members.count == 0u || world->members.rows[0].owner == 1u);
    }
    log_checked();
    return 0;
}
