#include <stdlib.h>
#include <string.h>

#include "lib/view/may/tests/may_kit.h"

enum { HEAD_BYTES = 8, INPUT_MOST = 512, FUZZ_NEEDS = 3 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const may_need fuzz_needs[FUZZ_NEEDS] = {
    {.action = "garden.look", .kind = MAY_AREA, .rule = MAY_ALL, .term = {{1, 1, 0}}},
    {.action = "garden.plant", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1, .term = {{1, 2, 0}}},
    {.action = "garden.sell", .kind = MAY_OWNER, .writes = 1},
};

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static bool fuzz_has(const may_person *person, uint8_t level) {
    if ((person->flags & 2) == 0) return false;
    if ((person->flags & 1) != 0) return true;
    for (uint8_t index = 0; index < person->count; index++) {
        const may_right *right = &person->rights[index];
        bool lasts = right->until_s == 0 || right->until_s > 1000;
        if (right->area == 1 && right->level >= level && lasts) return true;
    }
    return false;
}

static bool fuzz_allowed(const may_asking *asking, const char *action) {
    may_verdict got = may_decide(may_kit_needs(fuzz_needs, FUZZ_NEEDS, 1), asking, core_str_from_cstr(action));
    fuzz_require(got.text != NULL && got.allowed == (got.text[0] == '\0'));
    return got.allowed;
}

static void fuzz_ask_all(const may_person *person) {
    for (uint8_t door = 1; door <= 2; door++) {
        may_asking asking = may_kit_asks(person, door);
        fuzz_require(fuzz_allowed(&asking, "garden.look") == fuzz_has(person, 1));
        fuzz_require(fuzz_allowed(&asking, "garden.plant") == fuzz_has(person, 2));
        fuzz_require(fuzz_allowed(&asking, "garden.sell") == (person->flags == 3));
    }
}

static void fuzz_write_back(const may_person *person, const uint8_t *records, uint32_t bytes) {
    static unsigned char written[MAY_RIGHTS_MAX * MAY_RIGHT_BYTES];
    fuzz_require(may_person_write(may_kit_areas(1), person, written, sizeof written) == bytes);
    fuzz_require(bytes == 0 || memcmp(written, records, bytes) == 0);
}

static void fuzz_raw_state(const uint8_t *data, size_t size) {
    static may_person raw;
    size_t bytes = size < sizeof raw ? size : sizeof raw;
    memset(&raw, 0, sizeof raw);
    memcpy(&raw, data, bytes);
    may_asking asking = may_kit_asks(&raw, MAY_DOOR_PAGE);
    static may_person sound;
    static unsigned char rights[MAY_RIGHTS_MAX * MAY_RIGHT_BYTES];
    bool fits = raw.count <= MAY_RIGHTS_MAX;
    may_records records = {.bytes = rights, .length = fits ? raw.count * 16u : 0};
    memcpy(rights, raw.rights, sizeof rights);
    if (fits) fits = may_person_read(may_kit_areas(1), &raw, records, &sound);
    fuzz_require(fuzz_allowed(&asking, "garden.look") == (fits && fuzz_has(&raw, 1)));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static may_person head;
    static may_person person;
    if (size < HEAD_BYTES || size > INPUT_MOST) return 0;
    fuzz_raw_state(data, size);
    memset(&head, 0, sizeof head);
    memcpy(&head, data, HEAD_BYTES);
    memset(&person, 0, sizeof person);
    uint32_t bytes = (uint32_t)(size - HEAD_BYTES);
    if (!may_person_read(may_kit_areas(1), &head, (may_records){.bytes = data + HEAD_BYTES, .length = bytes}, &person)) {
        fuzz_require(person.person == 0 && person.count == 0);
        return 0;
    }
    fuzz_ask_all(&person);
    fuzz_write_back(&person, data + HEAD_BYTES, bytes);
    return 0;
}
