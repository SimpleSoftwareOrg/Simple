#ifndef SYSTEMS_PICTURES_SHARED_PICTURE_PEOPLE_TESTS_PICTURE_PEOPLE_BENCH_H
#define SYSTEMS_PICTURES_SHARED_PICTURE_PEOPLE_TESTS_PICTURE_PEOPLE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/pictures/foreign/pictures_foreign.h"
#include "systems/pictures/shared/picture_people/picture_people.h"

void picture_people_bench_open(void);
const picture_people_state *picture_people_bench_state(void);
const picture_people_book *picture_people_bench_book(void);
void picture_people_bench_time(int64_t time_us);
bool picture_people_bench_fold(uint16_t kind, const void *payload, uint32_t length);
void picture_people_bench_added(uint32_t person, const char *email);
void picture_people_bench_email(uint32_t person, const char *email);
void picture_people_bench_removed(uint32_t person);
void picture_people_bench_approver(uint32_t person, uint8_t enabled);
void picture_people_bench_editor(uint32_t person, uint8_t role);
uint32_t picture_people_bench_right(const char *email, uint32_t *person);

#endif
