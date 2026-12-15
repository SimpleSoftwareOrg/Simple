#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/house/shared/house_roles/tests/house_roles_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEPS_MAX = 48, MODEL_PEOPLE = 132, EMAIL_POOL = 5 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

typedef struct model_person {
    bool known;
    bool active;
    uint8_t email;
} model_person;

typedef struct model_book {
    model_person people[MODEL_PEOPLE];
    uint8_t owners[HOUSE_ROLES_OWNERS];
    uint8_t owner_count;
} model_book;

static const char *const emails[EMAIL_POOL] = {"owner@example.com", "OWNER@EXAMPLE.COM", "staff@example.com", "x@",
                                               "boss@example.com"};
static model_book model;

static uint8_t next_byte(fuzz_reader *reader) {
    if (reader->place >= reader->size) return 0;
    return reader->data[reader->place++];
}

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t pick_person(fuzz_reader *reader) {
    uint8_t byte = next_byte(reader);
    if (byte == UINT8_MAX) return UINT32_MAX;
    return byte % MODEL_PEOPLE;
}

static void do_added(fuzz_reader *reader) {
    uint32_t person = pick_person(reader);
    uint8_t email = next_byte(reader) % EMAIL_POOL;
    require(roles_bench_added(person, "Fuzz Example", emails[email]) == EVTEST_OK);
    if (person == 0u || person > HOUSE_ROLES_PEOPLE) return;
    model.people[person] = (model_person){.known = true, .active = true, .email = email};
}

static void do_email(fuzz_reader *reader) {
    uint32_t person = pick_person(reader);
    uint8_t email = next_byte(reader) % EMAIL_POOL;
    require(roles_bench_email(person, emails[email]) == EVTEST_OK);
    if (person < MODEL_PEOPLE && model.people[person].known) model.people[person].email = email;
}

static void do_removed(fuzz_reader *reader) {
    uint32_t person = pick_person(reader);
    require(roles_bench_removed(person) == EVTEST_OK);
    if (person < MODEL_PEOPLE && model.people[person].known) model.people[person].active = false;
}

static void do_owners(fuzz_reader *reader) {
    const char *chosen[HOUSE_ROLES_OWNERS];
    uint8_t picks[HOUSE_ROLES_OWNERS];
    uint8_t count = next_byte(reader) % (HOUSE_ROLES_OWNERS + 1u);
    bool valid = true;
    for (uint8_t index = 0; index < HOUSE_ROLES_OWNERS; index++) {
        picks[index] = next_byte(reader) % EMAIL_POOL;
        chosen[index] = emails[picks[index]];
        if (index < count && picks[index] == 3u) valid = false;
    }
    require(roles_bench_owners(count, chosen) == EVTEST_OK);
    if (!valid) return;
    model.owner_count = count;
    memcpy(model.owners, picks, sizeof picks);
}

static bool same_folded(uint8_t left, uint8_t right) {
    return left == right || (left <= 1u && right <= 1u);
}

static uint8_t model_role(uint32_t person) {
    if (person >= MODEL_PEOPLE || !model.people[person].known || !model.people[person].active) return HOUSE_ROLE_NONE;
    for (uint8_t index = 0; index < model.owner_count; index++) {
        if (same_folded(model.owners[index], model.people[person].email) && model.people[person].email != 3u) {
            return HOUSE_ROLE_OWNER;
        }
    }
    return HOUSE_ROLE_STAFF;
}

static void check_all(void) {
    const house_roles_book *book = roles_bench_book();
    require(book != NULL && book->owner_count <= HOUSE_ROLES_OWNERS);
    for (uint32_t person = 0; person < MODEL_PEOPLE; person++) {
        house_caller caller = roles_bench_caller(person, CALL_CALLER_PERSON);
        require(caller.role == model_role(person));
        require(caller.active == (caller.role != HOUSE_ROLE_NONE));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size};
    memset(&model, 0, sizeof model);
    require(roles_bench_open());
    for (uint32_t step = 0; step < STEPS_MAX && reader.place < reader.size; step++) {
        uint8_t choice = next_byte(&reader) % 4u;
        if (choice == 0u) do_added(&reader);
        if (choice == 1u) do_email(&reader);
        if (choice == 2u) do_removed(&reader);
        if (choice == 3u) do_owners(&reader);
    }
    check_all();
    return 0;
}
