#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/ds/attention/attention.h"

static bool is_sound(const attention_sign *sign) {
    return sign->kind >= ATTENTION_BEGIN && sign->kind <= ATTENTION_TIME && sign->at_s < sign->day_ends_s;
}

static bool follows(const attention *person, const attention_sign *sign) {
    if (sign->at_s < person->at_s || sign->day < person->day) return false;
    return sign->day == person->day ? sign->day_ends_s == person->day_ends_s : sign->at_s >= person->day_ends_s;
}

static void put_seconds(attention *person, uint32_t day, uint64_t seconds) {
    uint32_t more = core_at_most_u32(seconds, ATTENTION_QUIET_S);
    if (person->day - day < ATTENTION_ROWS) person->rows[day % ATTENTION_ROWS].seconds += more;
}

static void move_to(attention *person, const attention_sign *sign) {
    uint32_t steps = sign->day - person->day;
    uint32_t cleared = steps < ATTENTION_ROWS ? steps : ATTENTION_ROWS;
    for (uint32_t back = 0; back < cleared; back++) {
        person->rows[(sign->day - back) % ATTENTION_ROWS] = (attention_spent){0, 0};
    }
    person->day = sign->day;
    person->day_ends_s = sign->day_ends_s;
}

static void count_look(attention *person, const attention_sign *sign) {
    uint32_t old_day = person->day;
    uint64_t old_end_s = person->day_ends_s;
    bool quiet = sign->at_s - person->sign_s >= ATTENTION_QUIET_S;
    uint64_t until_s = quiet ? person->sign_s + ATTENTION_QUIET_S : sign->at_s;
    uint64_t before_s = until_s < old_end_s ? until_s : old_end_s;
    move_to(person, sign);
    if (!person->open) return;
    if (person->counted_s < before_s) {
        put_seconds(person, old_day, before_s - person->counted_s);
        person->counted_s = before_s;
    }
    if (person->counted_s < until_s) put_seconds(person, old_day + 1u, until_s - person->counted_s);
    person->counted_s = until_s;
    person->open = !quiet;
}

static void begin_look(attention *person, const attention_sign *sign) {
    person->open = true;
    person->entry = sign->entry;
    person->counted_s = sign->at_s;
}

static void take_sign(attention *person, const attention_sign *sign) {
    if (sign->kind == ATTENTION_TIME) return;
    person->sign_s = sign->at_s;
    if (sign->kind == ATTENTION_BEGIN) {
        begin_look(person, sign);
        return;
    }
    if (sign->entry == person->entry) person->open = false;
    if (sign->kind == ATTENTION_ANSWER) person->rows[person->day % ATTENTION_ROWS].decisions++;
}

static void begin_days(attention *person, const attention_sign *sign) {
    person->begun = true;
    person->first_day = sign->day;
    person->day = sign->day;
    person->day_ends_s = sign->day_ends_s;
}

bool attention_add(attention *person, const attention_sign *sign) {
    bool starts = sign->kind == ATTENTION_BEGIN || sign->kind == ATTENTION_ANSWER;
    if (!is_sound(sign)) return false;
    if (!person->begun && !starts) return true;
    if (!person->begun) begin_days(person, sign);
    if (!follows(person, sign)) return false;
    count_look(person, sign);
    take_sign(person, sign);
    person->at_s = sign->at_s;
    return true;
}
