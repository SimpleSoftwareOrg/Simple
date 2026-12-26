#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/dooradd/tests/dooradd_kit.h"

enum { LINK_START = 39, SECRETS = 16, CODE_BYTES = 5 };

typedef struct secret {
    char bytes[DOORTALK_TOKEN_SIGNS];
    size_t size;
} secret;

static secret secrets[SECRETS];
static size_t secret_count;

static void secret_kept(ctest_t *test, const void *bytes, size_t size) {
    CHECK(test, secret_count < SECRETS && size <= sizeof secrets[0].bytes);
    memcpy(secrets[secret_count].bytes, bytes, size);
    secrets[secret_count].size = size;
    secret_count++;
}

static void random_kept(ctest_t *test, dooradd_kit_world *world, uint8_t first) {
    dooradd_kit_random(world, first);
    secret_kept(test, world->random, sizeof world->random);
}

static void code_kept(ctest_t *test, dooradd_kit_world *world, const char *rescue, uint8_t first) {
    dooradd_kit_random(world, first);
    CHECK_EQ_U64(test, dooradd_kit_code(world, rescue), DOORADD_CODE_MADE);
    secret_kept(test, world->signs, DOORADD_CODE_SIGNS);
    secret_kept(test, world->random, CODE_BYTES);
}

static void finished(ctest_t *test, dooradd_kit_world *world, size_t phone, const char *name) {
    CHECK_EQ_U64(test, dooradd_kit_make(world, phone, PASSKEYSIM_NO_FAULT), PASSKEYSIM_OK);
    random_kept(test, world, (world->random[0] + 1u) & UINT8_MAX);
    CHECK_EQ_U64(test, dooradd_kit_finish(world, name), DOORTALK_GOOD);
    secret_kept(test, world->memory.result.token, DOORTALK_TOKEN_SIGNS);
    dooradd_kit_fold(world);
}

static dooradd_kit_world *whole_run(ctest_t *test) {
    static char link[DOORTALK_ANSWER_ROOM];
    dooradd_kit_world *world = dooradd_kit_fresh();
    secret_count = 0;
    code_kept(test, world, NULL, 10);
    dooradd_kit_random(world, 20);
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, world->signs), DOORTALK_GOOD);
    finished(test, world, 0, "Laptop");
    random_kept(test, world, 60);
    CHECK_EQ_U64(test, dooradd_kit_invite(world, 1, "{\"address\":\"ben@example.org\",\"name\":\"Ben B.\"}"), DOORTALK_GOOD);
    memcpy(link, world->memory.result.answer, sizeof link);
    secret_kept(test, link + LINK_START, DOORTALK_TOKEN_SIGNS);
    dooradd_kit_fold(world);
    memcpy(world->memory.result.answer, link, sizeof link);
    dooradd_kit_random(world, 100);
    CHECK_EQ_U64(test, dooradd_kit_begin_link(world), DOORTALK_GOOD);
    finished(test, world, 1, "Ben's Laptop");
    dooradd_kit_random(world, 140);
    dooradd_kit_second(world, 2);
    code_kept(test, world, dooradd_kit_ada, 180);
    dooradd_kit_random(world, 200);
    CHECK_EQ_U64(test, dooradd_kit_begin_code(world, dooradd_kit_ada, world->signs), DOORTALK_GOOD);
    finished(test, world, 3, "Laptop");
    return world;
}

static void no_byte_of_a_code_is_in_an_event(ctest_t *test) {
    dooradd_kit_world *world = whole_run(test);
    CHECK(test, world->log_bytes > 1000u && world->members.count == 2u && world->keys.count == 2u);
    for (size_t index = 0; index < secret_count; index++) {
        CHECK(test, !dooradd_kit_logged(world, (core_str_t){secrets[index].bytes, secrets[index].size}));
    }
    CHECK(test, dooradd_kit_logged(world, (core_str_t){(const char *)world->keys.rows[0].key_id, PASSKEYSIM_ID_BYTES}));
}

static void no_name_and_no_address_is_in_an_event(ctest_t *test) {
    static const char *const names[] = {"ada@", "ben@", "Ben", "example.org", "Laptop", "Phone"};
    dooradd_kit_world *world = whole_run(test);
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, !dooradd_kit_logged(world, core_str_from_cstr(names[index])));
    }
}

static bool wiped(dooradd_memory *memory) {
    static const dooradd_code empty;
    bool numbered = memory->code.number > 0u;
    memory->code.number = 0;
    return numbered && memcmp(&memory->code, &empty, sizeof empty) == 0;
}

static dooradd_kit_world *coded(void) {
    dooradd_kit_world *world = dooradd_kit_fresh();
    (void)dooradd_kit_code(world, NULL);
    return world;
}

static void the_code_is_wiped(ctest_t *test) {
    dooradd_kit_world *world = dooradd_kit_fresh();
    dooradd_kit_first_owner(world);
    CHECK(test, wiped(&world->memory));
    world = coded();
    for (size_t index = 0; index < DOORADD_CODE_TRIES; index++) {
        CHECK(test, world->memory.code.alive);
        (void)dooradd_kit_begin_code(world, dooradd_kit_ada, "22222222");
    }
    CHECK(test, wiped(&world->memory));
    world = coded();
    world->request.now_us += INT64_C(600000000);
    (void)dooradd_kit_begin_code(world, dooradd_kit_ada, world->signs);
    CHECK(test, wiped(&world->memory));
}

static bool all_zero(const void *bytes, size_t size) {
    const uint8_t *from = bytes;
    uint32_t together = 0;
    for (size_t index = 0; index < size; index++) {
        together |= from[index];
    }
    return together == 0u;
}

static bool nothing_left(const dooradd_memory *memory) {
    return all_zero(&memory->work, sizeof memory->work) && all_zero(&memory->parts, sizeof memory->parts) &&
           all_zero(&memory->now, sizeof memory->now);
}

static void nothing_of_a_call_stays_in_the_memory(ctest_t *test) {
    dooradd_kit_world *world = coded();
    (void)dooradd_kit_begin_code(world, dooradd_kit_ada, world->signs);
    CHECK(test, nothing_left(&world->memory));
    (void)dooradd_kit_make(world, 0, PASSKEYSIM_NO_FAULT);
    CHECK_EQ_U64(test, dooradd_kit_finish(world, "Laptop"), DOORTALK_GOOD);
    CHECK(test, nothing_left(&world->memory));
    dooradd_kit_fold(world);
    CHECK_EQ_U64(test, dooradd_kit_invite(world, 1, "{\"address\":\"ben@example.org\"}"), DOORTALK_GOOD);
    CHECK(test, nothing_left(&world->memory));
    (void)dooradd_kit_code(world, dooradd_kit_ada);
    CHECK(test, nothing_left(&world->memory));
}

CTEST_SUITE("dooradd_secret",
    {"no_byte_of_a_code_is_in_an_event", no_byte_of_a_code_is_in_an_event},
    {"no_name_and_no_address_is_in_an_event", no_name_and_no_address_is_in_an_event},
    {"the_code_is_wiped", the_code_is_wiped},
    {"nothing_of_a_call_stays_in_the_memory", nothing_of_a_call_stays_in_the_memory})
