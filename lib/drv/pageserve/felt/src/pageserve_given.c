#include "lib/drv/pageserve/felt/pageserve_given.h"

#include <stdbool.h>

void pageserve_given_add(pageserve_given *given, uint64_t number, uint32_t person) {
    if (number == 0) return;
    given->numbers[given->next] = number;
    given->persons[given->next] = person;
    given->next = (given->next + 1u) % PAGESERVE_NUMBERS;
}

static bool was_given(const pageserve_given *given, uint64_t number, uint32_t person) {
    for (uint32_t back = 1; back <= PAGESERVE_NUMBERS; back++) {
        uint32_t place = (given->next + PAGESERVE_NUMBERS - back) % PAGESERVE_NUMBERS;
        if (given->numbers[place] == number) return given->persons[place] == person;
        if (given->numbers[place] == 0) return false;
    }
    return false;
}

void pageserve_given_own(const pageserve_given *given, uint32_t person, timetap *tap) {
    for (uint32_t index = 0; index < TIMETAP_REQUESTS; index++) {
        if (tap->numbers[index] != 0 && !was_given(given, (uint64_t)tap->numbers[index], person)) tap->numbers[index] = 0;
    }
}
