#include <stdlib.h>
#include <string.h>

#include "systems/pictures/shared/picture_people/tests/picture_people_bench.h"

enum { MODEL_STEPS = 64, MODEL_PEOPLE = 3, MODEL_EMAILS = 3, MODEL_KINDS = 5 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

typedef struct model_part {
    bool held;
    uint8_t value;
} model_part;

typedef struct model_person {
    model_part active;
    model_part email;
    model_part role;
    model_part approver;
} model_person;

static model_person model_people[MODEL_PEOPLE];
static const char *const model_emails[MODEL_EMAILS] = {"a@x.test", "b@x.test", "A@X.TEST"};

static void model_require(bool holds) {
    if (!holds) abort();
}

static void model_take(model_part *part, uint8_t value) {
    *part = (model_part){.held = true, .value = value};
}

static void model_send_person(uint32_t person, uint32_t kind, uint8_t value) {
    model_person *model = &model_people[person];
    if (kind == 0) {
        picture_people_bench_added(person + 1, model_emails[value]);
        model_take(&model->active, 1);
    } else if (kind == 1) {
        picture_people_bench_email(person + 1, model_emails[value]);
    } else {
        picture_people_bench_removed(person + 1);
        model_take(&model->active, 0);
    }
    if (kind < 2) model_take(&model->email, value);
}

static void model_send_right(uint32_t person, uint32_t kind, uint8_t value) {
    model_person *model = &model_people[person];
    if (kind == 3) {
        picture_people_bench_editor(person + 1, value);
        model_take(&model->role, value);
        return;
    }
    picture_people_bench_approver(person + 1, value % 2);
    model_take(&model->approver, value % 2);
}

static void model_step(const uint8_t *data) {
    uint32_t person = data[0] % MODEL_PEOPLE;
    uint32_t kind = data[1] % MODEL_KINDS;
    int64_t time = data[2] % 6;
    uint8_t value = data[3] % 3u;
    picture_people_bench_time(time);
    if (kind < 3) {
        model_send_person(person, kind, value);
        return;
    }
    model_send_right(person, kind, value);
}

static uint32_t model_right(uint32_t address, uint32_t *found) {
    uint32_t matches = 0;
    for (uint32_t person = 0; person < MODEL_PEOPLE; person++) {
        const model_person *model = &model_people[person];
        if (model->active.value != 1 || !model->email.held) continue;
        if ((model->email.value == 1) != (address == 1)) continue;
        matches++;
        *found = person;
    }
    if (matches != 1) return 0;
    uint32_t brings = model_people[*found].role.value == 2 ? 1 : 0;
    return brings + (model_people[*found].approver.value == 1 ? 2 : 0);
}

static void model_check(uint32_t address) {
    uint32_t person = 0;
    uint32_t found = 0;
    uint32_t expected = model_right(address, &found);
    uint32_t got = picture_people_bench_right(model_emails[address], &person);
    model_require(got == expected && person == (expected == 0 ? 0 : found + 1));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    picture_people_bench_open();
    memset(model_people, 0, sizeof model_people);
    for (uint32_t step = 0; step < MODEL_STEPS && (size_t)(step + 1) * 4 <= size; step++) model_step(data + (size_t)step * 4);
    for (uint32_t address = 0; address < MODEL_EMAILS; address++) model_check(address);
    return 0;
}
