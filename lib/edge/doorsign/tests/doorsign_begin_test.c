#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/doorsign/tests/doorsign_kit.h"

enum { LINES = DOORSIGN_BESIDE_MOST + 1 };

static char wide[DOORSIGN_WORDS_MOST + 1];
static core_str_t lines[LINES];

static bool wide_words(void *context, const acts_open *act, doorsign_words *words) {
    const size_t *asker_bytes = context;
    (void)act;
    memset(wide, 1, sizeof wide);
    for (size_t index = 0; index < LINES; index++) {
        lines[index] = (core_str_t){wide, DOORSIGN_WORDS_MOST};
    }
    *words = (doorsign_words){{wide, *asker_bytes}, lines, LINES};
    return true;
}

static bool nothing_open(const doorsign_kit_world *world) {
    return doorsign_kit_answered(world, "{}") && world->memory.table.count == 0u && world->memory.result.event_count == 0u;
}

static void a_sign_in_is_asked_for(ctest_t *test) {
    doorsign_kit_world *world = doorsign_kit_fresh();
    CHECK_EQ_U64(test, doorsign_kit_begin(world, doorsign_kit_sign_in), DOORTALK_GOOD);
    CHECK(test, doorsign_kit_answered(world, "{\"challenge\":\"AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\","
                                             "\"rpId\":\"door.example\",\"timeout\":300000,\"allow\":[]}"));
    CHECK(test, world->memory.result.event_count == 0u && world->memory.table.count == 1u);
}

static void an_act_is_asked_for(ctest_t *test) {
    doorsign_kit_world *world = doorsign_kit_fresh();
    world->request.person = DOORSIGN_KIT_ADA;
    for (uint8_t index = 0; index < PASSKEYS_ID_LEAST; index++) {
        world->keys.rows[0].key_id[index] = 16 + index;
        world->keys.rows[1].key_id[index] = 32 + index;
    }
    world->keys.rows[0].id_bytes = PASSKEYS_ID_LEAST;
    world->keys.rows[1].id_bytes = PASSKEYS_ID_LEAST;
    CHECK_EQ_U64(test, doorsign_kit_begin(world, doorsign_kit_act), DOORTALK_GOOD);
    CHECK(test, doorsign_kit_answered(world,
        "{\"challenge\":\"utkt_6r5RpFsxpMdzYew4qcOmcw-p7fAGrq3lr3fSq4\",\"rpId\":\"door.example\",\"timeout\":300000,"
        "\"allow\":[\"EBESExQVFhcYGRobHB0eHw\",\"ICEiIyQlJicoKSorLC0uLw\"],"
        "\"text\":\"Give key 5 to program 2.\\u000aUntil 31 January.\",\"beside\":[\"Key 5: printer\","
        "\"Program 2: mailer\"],\"asker\":\"an agent\",\"until\":1767229200}"));
    CHECK(test, world->memory.result.event_count == 0u && world->memory.table.count == 1u);
}

static bool may_not(uint32_t person, uint32_t keys, const char *wanted) {
    doorsign_kit_world *world = doorsign_kit_fresh();
    world->request.person = person;
    world->keys.count = keys;
    return doorsign_kit_begin(world, doorsign_kit_act) == DOORTALK_MAY_NOT && doorsign_kit_answered(world, wanted) &&
           world->memory.table.count == 0u;
}

static void only_who_may_agree_gets_a_challenge(ctest_t *test) {
    doorsign_kit_world *world = doorsign_kit_fresh();
    CHECK_EQ_U64(test, doorsign_kit_begin(world, doorsign_kit_act), DOORTALK_NOT_SIGNED_IN);
    CHECK(test, nothing_open(world));
    CHECK(test, may_not(DOORSIGN_KIT_BEN, 3, "{\"text\":\"Somebody else has to agree to this.\"}"));
    CHECK(test, may_not(DOORSIGN_KIT_ADA, 1,
        "{\"text\":\"An owner needs two passkeys before agreeing. Please add a second one first.\"}"));
    CHECK(test, may_not(DOORSIGN_KIT_ADA, 0, "{\"text\":\"You have no passkey here.\"}"));
    CHECK(test, may_not(9, 3, "{\"text\":\"You do not belong to this application any more.\"}"));
    world = doorsign_kit_fresh();
    world->request.person = DOORSIGN_KIT_BEN;
    world->acts.rows[0].kind = ACTS_MONEY_LIMIT;
    world->acts.rows[0].whose = DOORSIGN_KIT_BEN;
    CHECK_EQ_U64(test, doorsign_kit_begin(world, doorsign_kit_act), DOORTALK_GOOD);
}

static void an_act_that_is_not_open(ctest_t *test) {
    doorsign_kit_world *world = doorsign_kit_fresh();
    world->request.person = DOORSIGN_KIT_ADA;
    CHECK_EQ_U64(test, doorsign_kit_begin(world, "{\"for\":\"act\",\"act\":901}"), DOORTALK_GONE);
    world->acts.rows[0].person = DOORSIGN_KIT_ADA;
    CHECK_EQ_U64(test, doorsign_kit_begin(world, doorsign_kit_act), DOORTALK_GONE);
    world->acts.rows[0].person = 0;
    world->acts.rows[0].until_us = doorsign_kit_now;
    CHECK_EQ_U64(test, doorsign_kit_begin(world, doorsign_kit_act), DOORTALK_GONE);
    CHECK(test, nothing_open(world));
    world->acts.rows[0].until_us = doorsign_kit_now + 1;
    CHECK_EQ_U64(test, doorsign_kit_begin(world, doorsign_kit_act), DOORTALK_GOOD);
}

static void bodies_that_say_something_else(ctest_t *test) {
    static const char *const bodies[] = {"{}", "{\"for\":\"signin\",\"act\":900}", "{\"for\":\"act\"}",
                                         "{\"for\":\"act\",\"act\":\"900\"}", "{\"for\":\"other\"}", "{\"act\":900}"};
    doorsign_kit_world *world = doorsign_kit_fresh();
    world->request.person = DOORSIGN_KIT_ADA;
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK_EQ_U64(test, doorsign_kit_begin(world, bodies[index]), DOORTALK_NOT_ACCEPTED);
        CHECK(test, nothing_open(world));
    }
}

static void not_now(ctest_t *test) {
    enum { CASES = 6 };
    for (size_t index = 0; index < CASES; index++) {
        doorsign_kit_world *world = doorsign_kit_fresh();
        world->request.person = DOORSIGN_KIT_ADA;
        world->request.now_us = index == 0 ? -1 : doorsign_kit_now;
        world->request.random = index == 1 ? NULL : world->random;
        world->request.browser = index == 2 ? NULL : world->browser;
        world->words_fail = index == 3;
        world->setup.address.len = index == 4 ? 0 : world->setup.address.len;
        world->acts.rows[0].text[0] = index == 5 ? '\xFF' : 'G';
        CHECK_EQ_U64(test, doorsign_kit_begin(world, doorsign_kit_act), DOORTALK_NOT_NOW);
        CHECK(test, nothing_open(world));
    }
}

static void sixty_four_and_no_more(ctest_t *test) {
    doorsign_kit_world *world = doorsign_kit_fresh();
    for (uint8_t index = 0; index <= DOORTALK_OPEN_MOST; index++) {
        world->browser[0] = index;
        CHECK_EQ_U64(test, doorsign_kit_begin(world, doorsign_kit_sign_in),
                     index < DOORTALK_OPEN_MOST ? DOORTALK_GOOD : DOORTALK_TOO_MANY);
    }
    CHECK(test, doorsign_kit_answered(world, "{}"));
    world->browser[0] = 0;
    CHECK_EQ_U64(test, doorsign_kit_begin(world, doorsign_kit_sign_in), DOORTALK_GOOD);
}

static void the_largest_question_fits(ctest_t *test) {
    static const char end[] = "\"asker\":\"?\",\"until\":1767229200}";
    doorsign_kit_world *world = doorsign_kit_fresh();
    const doortalk_result *result = &world->memory.result;
    size_t asker_bytes = DOORSIGN_WORDS_MOST;
    world->request.person = DOORSIGN_KIT_ADA;
    world->setup.words = wide_words;
    world->setup.context = &asker_bytes;
    world->keys.count = PASSKEYS_KEYS_PER_PERSON;
    for (uint32_t index = 0; index < PASSKEYS_KEYS_PER_PERSON; index++) {
        world->keys.rows[index].person = DOORSIGN_KIT_ADA;
        world->keys.rows[index].id_bytes = PASSKEYS_ID_MOST;
    }
    memset(world->acts.rows[0].text, 1, ACTS_TEXT_MOST);
    world->acts.rows[0].text_bytes = ACTS_TEXT_MOST;
    CHECK_EQ_U64(test, doorsign_kit_begin(world, doorsign_kit_act), DOORTALK_GOOD);
    CHECK(test, result->answer_bytes > 39000u && result->answer_bytes < DOORTALK_ANSWER_ROOM);
    asker_bytes++;
    CHECK_EQ_U64(test, doorsign_kit_begin(world, doorsign_kit_act), DOORTALK_GOOD);
    CHECK(test, memcmp(result->answer + result->answer_bytes - sizeof end + 1, end, sizeof end - 1) == 0);
}

CTEST_SUITE("doorsign_begin", {"a_sign_in_is_asked_for", a_sign_in_is_asked_for},
    {"an_act_is_asked_for", an_act_is_asked_for},
    {"only_who_may_agree_gets_a_challenge", only_who_may_agree_gets_a_challenge},
    {"an_act_that_is_not_open", an_act_that_is_not_open},
    {"bodies_that_say_something_else", bodies_that_say_something_else}, {"not_now", not_now},
    {"sixty_four_and_no_more", sixty_four_and_no_more}, {"the_largest_question_fits", the_largest_question_fits})
