#include <stdlib.h>
#include <string.h>

#include "systems/pictures/shared/picture_people/tests/picture_people_bench.h"

enum { BYTES_STEPS = 24, BYTES_ROOM = 512, BYTES_KINDS = 5 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const uint16_t bytes_kinds[BYTES_KINDS] = {
    PICTURES_FOREIGN_PEOPLE_ADDED, PICTURES_FOREIGN_PEOPLE_EMAIL_SET, PICTURES_FOREIGN_PEOPLE_REMOVED,
    PICTURES_FOREIGN_EDITORIAL_POSTING_APPROVER_SET, PICTURES_FOREIGN_EDITORIAL_POSTING_EDITOR_SET};

static const uint32_t bytes_fixed[BYTES_KINDS] = {sizeof(people_added), sizeof(people_email_set), sizeof(people_removed),
                                                  sizeof(editorial_posting_approver_set), sizeof(editorial_posting_editor_set)};

static void bytes_require(bool holds) {
    if (!holds) abort();
}

static size_t bytes_step(const uint8_t *data, size_t size) {
    static _Alignas(8) unsigned char payload[BYTES_ROOM];
    uint32_t kind = data[0] % BYTES_KINDS;
    uint32_t length = bytes_fixed[kind] + (uint32_t)data[1];
    size_t given = size - 2 < length ? size - 2 : length;
    memset(payload, data[1], sizeof payload);
    memcpy(payload, data + 2, given);
    bytes_require(picture_people_bench_fold(bytes_kinds[kind], payload, length));
    return given + 2;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t used = 0;
    uint32_t approvers = 0;
    picture_people_bench_open();
    for (uint32_t step = 0; step < BYTES_STEPS && size - used > 2; step++) used += bytes_step(data + used, size - used);
    for (uint32_t index = 0; index < PICTURE_PEOPLE_PEOPLE; index++) {
        const picture_people_person *person = &picture_people_bench_book()->people[index];
        bytes_require(person->email_bytes <= PICTURE_PEOPLE_EMAIL && person->role <= 2 && person->approver <= 1);
        approvers += person->approver;
    }
    bytes_require(approvers <= PICTURE_PEOPLE_APPROVERS);
    return 0;
}
