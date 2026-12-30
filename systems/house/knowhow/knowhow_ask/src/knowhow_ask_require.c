#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { REQUIRE_KEYS = 5, ROLES_MOST = 2, POSITIONS_MOST = 32 };

static const char *const require_keys[REQUIRE_KEYS] = {"article", "everyone", "people", "roles", "positions"};
static const char roles_text[] = "roles must be a list of the staff roles bar and door (roles are set with labour set_role)";
static const char positions_text[] = "positions must be a list of at most 32 staff position numbers from 1 to 32";
static const char people_text[] = "people must be a list of at most 16 different person numbers from the people list";
static const args_field everyone_field = {.name = "everyone", .wrong = "everyone must be true or false"};

static uint8_t role_bit(const json_value_t *value) {
    core_str_t name;
    if (!json_get_str(value, &name)) return 0;
    if (core_str_eq(name, core_str_from_cstr("bar"))) return KNOWHOW_ROLE_BAR;
    if (core_str_eq(name, core_str_from_cstr("door"))) return KNOWHOW_ROLE_DOOR;
    return 0;
}

static const json_value_t *list_of(args_reader *reader, const char *name, size_t most, const char *wrong) {
    const json_value_t *member = args_value(reader, name);
    if (member == NULL || args_failing(reader)) return NULL;
    if (json_type(member) != JSON_ARRAY || json_len(member) > most) {
        args_fail(reader, wrong);
        return NULL;
    }
    return member;
}

static void read_roles(args_reader *reader, knowhow_ask_required *ask) {
    const json_value_t *member = list_of(reader, "roles", ROLES_MOST, roles_text);
    for (size_t index = 0; member != NULL && index < json_len(member); index++) {
        uint8_t bit = role_bit(json_at(member, index));
        if (bit == 0u) {
            args_fail(reader, roles_text);
            return;
        }
        ask->wanted.roles |= bit;
    }
}

static void read_positions(args_reader *reader, knowhow_ask_required *ask) {
    const json_value_t *member = list_of(reader, "positions", POSITIONS_MOST, positions_text);
    uint64_t position = 0;
    for (size_t index = 0; member != NULL && index < json_len(member); index++) {
        if (!json_get_u64(json_at(member, index), &position) || position < 1u || position > POSITIONS_MOST) {
            args_fail(reader, positions_text);
            return;
        }
        ask->wanted.positions |= 1u << (position - 1u);
    }
}

static bool person_new(const knowhow_ask_required *ask, uint32_t person, const house_roles_book *people) {
    if (person == 0u || !house_roles_active(people, person)) return false;
    for (uint32_t place = 0; place < ask->wanted.reader_count; place++) {
        if (ask->wanted.readers[place] == person) return false;
    }
    return true;
}

static void read_people(args_reader *reader, knowhow_ask_required *ask, const house_roles_book *people) {
    const json_value_t *member = list_of(reader, "people", KNOWHOW_READERS_PEOPLE, people_text);
    uint64_t person = 0;
    uint32_t person_id = 0;
    for (size_t index = 0; member != NULL && index < json_len(member); index++) {
        if (!json_get_u64(json_at(member, index), &person) || !core_narrow_u32(person, &person_id) ||
            !person_new(ask, person_id, people)) {
            args_fail(reader, people_text);
            return;
        }
        ask->wanted.readers[ask->wanted.reader_count] = person_id;
        ask->wanted.reader_count = core_at_most_u8(ask->wanted.reader_count + 1u, KNOWHOW_READERS_PEOPLE);
    }
}

static void read_required(const knowhow_ask_run *run, knowhow_ask_required *ask) {
    static const char *const given_keys[] = {"everyone", "people", "roles", "positions"};
    knowhow_ask_known(run, require_keys, REQUIRE_KEYS);
    ask->wanted.everyone = args_bool_or(run->reader, &everyone_field, false) ? 1u : 0u;
    read_people(run->reader, ask, run->facts.roles);
    read_roles(run->reader, ask);
    read_positions(run->reader, ask);
    for (uint32_t index = 0; index < sizeof given_keys / sizeof given_keys[0]; index++) {
        if (args_value(run->reader, given_keys[index]) != NULL) return;
    }
    if (!args_failing(run->reader)) args_fail(run->reader, "give everyone, people, roles, positions or a mix; what is left out is cleared");
}

void knowhow_ask_require(const knowhow_ask_run *run) {
    uint32_t number = 0;
    knowhow_ask_required ask = {.article = NULL};
    number = knowhow_ask_id(run->reader, "article", true);
    ask.article = knowhow_ask_article(run, number, HOUSE_KNOWHOW_REQUIRE);
    if (ask.article != NULL) read_required(run, &ask);
    if (knowhow_ask_refused(run) || ask.article == NULL) return;
    knowhow_ask_require_now(run, &ask);
}
