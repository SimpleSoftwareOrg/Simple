#include <string.h>

#include "lib/view/may/src/may_internal.h"

static bool may_number_fits(uint32_t person) {
    return person >= 1 && person <= MAY_PEOPLE_MAX;
}

static bool may_head_fits(const may_person *head) {
    if (head == NULL || !may_number_fits(head->person)) return false;
    return head->flags <= (MAY_IS_OWNER | MAY_IS_ACTIVE) && head->reserved == 0 && head->count <= MAY_RIGHTS_MAX;
}

static bool may_end_fits(int64_t until_s) {
    return until_s >= 0 && until_s <= MAY_UNTIL_MOST_S;
}

static bool may_right_fits(const may_areas *areas, const may_right *right, uint16_t before) {
    if (may_area_of(areas, right->area) == NULL) return false;
    if (right->area <= before || right->reserved != 0 || right->reserved_end != 0) return false;
    return (right->level == MAY_SEE || right->level == MAY_CHANGE) && may_end_fits(right->until_s);
}

static bool may_person_fits(const may_areas *areas, const may_person *person) {
    uint16_t before = 0;
    if (!may_head_fits(person)) return false;
    for (uint8_t index = 0; index < person->count; index++) {
        if (!may_right_fits(areas, &person->rights[index], before)) return false;
        before = person->rights[index].area;
    }
    return true;
}

bool may_person_read(const may_areas *areas, const may_person *head, may_records records, may_person *person) {
    if (person == NULL || !may_head_fits(head)) return false;
    if (records.length != (uint32_t)head->count * MAY_RIGHT_BYTES || (records.length > 0 && records.bytes == NULL)) return false;
    may_person found = {.person = head->person, .flags = head->flags, .count = head->count};
    if (records.length > 0) memcpy(found.rights, records.bytes, records.length);
    if (!may_person_fits(areas, &found)) return false;
    *person = found;
    return true;
}

uint32_t may_person_write(const may_areas *areas, const may_person *person, unsigned char *records, uint32_t capacity) {
    if (records == NULL || !may_person_fits(areas, person)) return 0;
    uint32_t bytes = (uint32_t)person->count * MAY_RIGHT_BYTES;
    if (bytes > capacity) return 0;
    memcpy(records, person->rights, bytes);
    return bytes;
}

bool may_people_put(const may_areas *areas, may_people *people, const may_person *person) {
    if (people == NULL) return false;
    if (!may_person_fits(areas, person)) {
        if (people->ignored < UINT32_MAX) people->ignored++;
        return false;
    }
    people->people[person->person - 1] = *person;
    return true;
}

const may_person *may_people_find(const may_people *people, uint32_t person) {
    if (people == NULL || !may_number_fits(person)) return NULL;
    const may_person *found = &people->people[person - 1];
    return found->person == person ? found : NULL;
}
