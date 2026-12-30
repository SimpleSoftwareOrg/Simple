#include "lib/ds/attention/tests/attention_kit.h"

#include <string.h>

static const attention_sign *g_signs;
static uint32_t g_count;
static uint8_t g_painted[ATTENTION_KIT_SECONDS];

attention_sign attention_kit_sign(attention_kit_step step) {
    uint64_t begins_s = (uint64_t)step.day * ATTENTION_KIT_DAY_S;
    return (attention_sign){begins_s + step.second, begins_s + ATTENTION_KIT_DAY_S, step.entry, step.day, step.kind};
}

static bool add_step(attention *person, attention_kit_step step) {
    attention_sign sign = attention_kit_sign(step);
    return attention_add(person, &sign);
}

bool attention_kit_run(attention *person, const attention_kit_step *steps, uint32_t count) {
    bool taken = true;
    memset(person, 0, sizeof *person);
    for (uint32_t index = 0; index < count; index++) {
        bool now = add_step(person, steps[index]);
        taken = taken && now;
    }
    return taken;
}

bool attention_kit_spend(attention *person, uint32_t day, attention_spent spent) {
    bool taken = true;
    for (uint32_t second = 0; second < spent.seconds; second += 300) {
        bool now = add_step(person, (attention_kit_step){day, second, ATTENTION_BEGIN, 1});
        taken = taken && now;
    }
    bool ended = add_step(person, (attention_kit_step){day, spent.seconds, ATTENTION_END, 1});
    for (uint32_t index = 0; index < spent.decisions; index++) {
        bool now = add_step(person, (attention_kit_step){day, spent.seconds, ATTENTION_ANSWER, 1});
        taken = taken && now;
    }
    return taken && ended;
}

static bool is_closed(uint32_t from, uint32_t until) {
    for (uint32_t index = from + 1u; index <= until; index++) {
        const attention_sign *sign = &g_signs[index];
        bool closes = sign->kind == ATTENTION_END || sign->kind == ATTENTION_ANSWER;
        if (closes && sign->entry == g_signs[from].entry) return true;
    }
    return false;
}

static bool looks_after(uint32_t index) {
    uint64_t later_s = g_signs[index].at_s;
    for (uint32_t place = index + 1u; place > 0; place--) {
        const attention_sign *sign = &g_signs[place - 1u];
        if (sign->kind == ATTENTION_TIME) continue;
        if (later_s - sign->at_s >= 300) return false;
        if (sign->kind == ATTENTION_BEGIN) return !is_closed(place - 1u, index);
        later_s = sign->at_s;
    }
    return false;
}

static uint64_t next_sign_s(uint32_t index) {
    for (uint32_t later = index + 1u; later < g_count; later++) {
        if (g_signs[later].kind != ATTENTION_TIME) return g_signs[later].at_s;
    }
    return g_signs[g_count - 1u].at_s;
}

void attention_kit_paint(const attention_sign *signs, uint32_t count) {
    g_signs = signs;
    g_count = count;
    memset(g_painted, 0, sizeof g_painted);
    for (uint32_t index = 0; index < count; index++) {
        if (signs[index].kind == ATTENTION_TIME || !looks_after(index)) continue;
        uint64_t from_s = signs[index].at_s;
        uint64_t until_s = next_sign_s(index);
        for (uint64_t second = from_s; second < until_s && second < from_s + 300; second++) g_painted[second] = 1;
    }
}

static attention_spent plain_on(uint32_t day, const uint64_t *begins_s) {
    attention_spent spent = {0, 0};
    for (uint64_t second = begins_s[day]; second < begins_s[day + 1u]; second++) spent.seconds += g_painted[second];
    for (uint32_t index = 0; index < g_count; index++) {
        if (g_signs[index].kind == ATTENTION_ANSWER && g_signs[index].day == day) spent.decisions++;
    }
    return spent;
}

static uint32_t first_start(void) {
    uint32_t index = 0;
    while (index < g_count && g_signs[index].kind != ATTENTION_BEGIN && g_signs[index].kind != ATTENTION_ANSWER) index++;
    return index;
}

static bool is_above(uint64_t seconds, uint32_t days, uint32_t most_s) {
    for (uint32_t day = 0; day < days; day++) seconds -= seconds < most_s ? seconds : most_s;
    return seconds > 0;
}

static attention_load plain_load(const attention_rule *rule, const attention_report *plain) {
    if (plain->days < rule->days_least) return ATTENTION_TOO_FEW_DAYS;
    if (is_above(plain->seconds, plain->days, rule->limit_s)) return ATTENTION_ABOVE_LIMIT;
    return is_above(plain->seconds, plain->days, rule->target_s) ? ATTENTION_ABOVE_TARGET : ATTENTION_FITS;
}

static attention_report plain_week(const attention_rule *rule, const uint64_t *begins_s, uint32_t first_day, uint32_t today) {
    attention_report plain = {0};
    for (uint32_t day = first_day; day < today; day++) {
        attention_spent spent = plain_on(day, begins_s);
        if (day + 7 < today) continue;
        plain.days++;
        plain.seconds += spent.seconds;
        plain.decisions += spent.decisions;
        if (spent.decisions > rule->decisions_most) plain.busy_days++;
    }
    plain.mean_s = plain.days > 0 ? plain.seconds / plain.days : 0;
    plain.load = plain_load(rule, &plain);
    plain.is_queue = plain.days >= rule->days_least && plain.busy_days >= rule->busy_days;
    return plain;
}

static bool same_report(const attention_report *left, const attention_report *right) {
    bool figures = left->seconds == right->seconds && left->mean_s == right->mean_s && left->decisions == right->decisions;
    bool days = left->days == right->days && left->busy_days == right->busy_days;
    return figures && days && left->load == right->load && left->is_queue == right->is_queue;
}

static bool same_days(const attention *person, const uint64_t *begins_s, uint32_t today) {
    bool same = person->day == today;
    for (uint32_t day = today < 7 ? 0 : today - 7; day <= today; day++) {
        attention_spent spent = plain_on(day, begins_s);
        attention_spent held = attention_on(person, day);
        same = same && held.seconds == spent.seconds && held.decisions == spent.decisions;
    }
    return same;
}

bool attention_kit_agrees(const attention *person, const attention_rule *rule, const uint64_t *begins_s) {
    uint32_t start = first_start();
    bool begun = start < g_count;
    uint32_t first_day = begun ? g_signs[start].day : 0;
    uint32_t today = begun ? g_signs[g_count - 1u].day : 0;
    attention_report week = attention_week(rule, person);
    attention_report plain = plain_week(rule, begins_s, first_day, today);
    return same_days(person, begins_s, today) && same_report(&week, &plain);
}
