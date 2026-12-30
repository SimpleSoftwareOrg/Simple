#include "apps/club/app/tests/club_life_book.h"

#include <stdio.h>
#include <string.h>

enum {
    LIFE_PLANNED = 16,
    LIFE_KEY_BYTES = 16,
    LIFE_FAULT_BYTES = 256,
    LIFE_LATE_MOST_S = 60,
    LIFE_REPAIR_MOST_S = 120,
    LIFE_MISSED_LIMIT_S = 3600,
    LIFE_STOP_AFTER = 5,
    LIFE_PUB_DIGITS = 32,
    LIFE_SUBJECT_BYTES = 48,
    LIFE_WEEK_BYTES = 80
};

typedef struct life_planned {
    char key[LIFE_KEY_BYTES];
    char post[CLUB_LIFE_POST_CHARS];
    int64_t due_utc;
    int64_t taken_back_ms;
    bool excused;
    bool refusable;
    int64_t held_ms;
} life_planned;

static const char life_do_switch_on[] = "switch the channel on again";
static life_planned life_plans[LIFE_PLANNED];
static uint32_t life_plan_count;
static uint32_t life_sends_judged;
static int64_t life_trouble_until;
static bool life_stop_explained;
static char life_fault[LIFE_FAULT_BYTES];

void club_life_book_open(void) {
    memset(life_plans, 0, sizeof life_plans);
    life_plan_count = 0;
    life_sends_judged = 0;
    life_trouble_until = 0;
    life_stop_explained = false;
    life_fault[0] = '\0';
}

const char *club_life_fault(void) {
    return life_fault;
}

bool club_life_blame(const char *who, const char *complaint) {
    if (life_fault[0] == '\0') (void)snprintf(life_fault, sizeof life_fault, "%s %s", who, complaint);
    return false;
}

bool club_life_book_plan(const char *key, const char *post, int64_t due_utc) {
    life_planned *plan = &life_plans[life_plan_count];
    if (life_plan_count >= LIFE_PLANNED) return club_life_blame(key, "is one post too many for a row");
    (void)snprintf(plan->key, sizeof plan->key, "%s", key);
    (void)snprintf(plan->post, sizeof plan->post, "%s", post);
    plan->due_utc = due_utc;
    life_plan_count++;
    return true;
}

bool club_life_book_take_back(const char *key) {
    for (uint32_t index = 0; index < life_plan_count; index++) {
        if (strcmp(life_plans[index].key, key) == 0) life_plans[index].taken_back_ms = club_life_true_ms();
    }
    return true;
}

void club_life_book_may_refuse(void) {
    for (uint32_t index = 0; index < life_plan_count; index++) {
        life_plans[index].refusable = true;
    }
}

bool club_life_stopped(void) {
    return club_life_told("\"action\":\"alerts\"", life_do_switch_on);
}

static bool life_may_be_out(club_life_side answer) {
    return answer == CLUB_LIFE_SIDE_WELL || answer == CLUB_LIFE_SIDE_LOST || answer == CLUB_LIFE_SIDE_503;
}

static const club_life_asked *life_left(const life_planned *plan, uint32_t *times) {
    const club_life_asked *first = NULL;
    *times = 0;
    for (uint32_t index = 0; index < club_life_telegram.sends && index < CLUB_LIFE_ASKED; index++) {
        const club_life_asked *asked = &club_life_telegram.asked[index];
        if (!life_may_be_out(asked->answer) || strstr(asked->body, plan->key) == NULL) continue;
        if (first == NULL) first = asked;
        *times += 1u;
    }
    return first;
}

bool club_life_book_unsent(uint32_t number, const char **key, const char **post) {
    uint32_t times = 0;
    *key = NULL;
    if (number >= life_plan_count) return false;
    if (life_plans[number].taken_back_ms != 0 || life_left(&life_plans[number], &times) != NULL) return true;
    *key = life_plans[number].key;
    *post = life_plans[number].post;
    return true;
}

bool club_life_book_left_with(uint32_t number, const char *words) {
    uint32_t times = 0;
    const club_life_asked *asked = life_left(&life_plans[number], &times);
    if (asked != NULL && strstr(asked->body, words) != NULL) return true;
    return club_life_blame(life_plans[number].key, "left, but not with the new setting");
}

bool club_life_book_plan_again(uint32_t number, int64_t due_utc) {
    if (number >= life_plan_count) return false;
    life_plans[number].due_utc = due_utc;
    life_plans[number].excused = false;
    life_plans[number].refusable = false;
    life_plans[number].held_ms = 0;
    return true;
}

static uint32_t life_alerts_with(const char *words) {
    uint32_t rows = 0;
    return club_life_list_count("alerts", words, &rows) ? rows : 0u;
}

static bool life_alerts_name(const char *post) {
    char week[LIFE_WEEK_BYTES] = "";
    (void)snprintf(week, sizeof week, "kind=week_changed subject=%.32s", post);
    return life_alerts_with(post) > 2u * life_alerts_with(week);
}

static bool life_alerted(const char *post) {
    static const char before_post[] = " post=";
    char subject[LIFE_SUBJECT_BYTES] = "";
    const char *row;
    if (!club_life_told("\"action\":\"waiting\"", post)) return false;
    row = strstr(club_life_reply(), post) - (sizeof before_post - 1u);
    if (strncmp(row, before_post, sizeof before_post - 1u) == 0) {
        (void)snprintf(subject, sizeof subject, "subject=%.32s", row - LIFE_PUB_DIGITS);
    }
    return life_alerts_name(post) || (subject[0] != '\0' && life_alerts_with(subject) > 0u) || club_life_stopped();
}

void club_life_book_hold(void) {
    uint32_t times = 0;
    for (uint32_t index = 0; index < life_plan_count; index++) {
        if (life_plans[index].taken_back_ms == 0 && life_left(&life_plans[index], &times) == NULL) {
            life_plans[index].held_ms = club_life_true_ms();
        }
    }
}

static bool life_says_why(const life_planned *plan) {
    if (!club_life_show(plan->post)) return club_life_blame(plan->key, "has no answer from show");
    if (strstr(club_life_reply(), "not sent: ") == NULL && strstr(club_life_reply(), "plan lost, it was planned for ") == NULL) {
        return club_life_blame(plan->key, "waits, and show does not say why");
    }
    return club_life_told("\"action\":\"waiting\"", plan->post) || club_life_blame(plan->key, "is not sent and not in waiting");
}

static bool life_judge_time(const life_planned *plan, const club_life_asked *asked) {
    static char late[64];
    int64_t late_ms = asked->true_ms - plan->due_utc * 1000;
    if (late_ms < 0) return club_life_blame(plan->key, "left too early");
    if (late_ms <= (plan->excused ? LIFE_MISSED_LIMIT_S : LIFE_LATE_MOST_S) * (int64_t)1000) return true;
    (void)snprintf(late, sizeof late, "left %lld s late", (long long)(late_ms / 1000));
    return club_life_blame(plan->key, late);
}

static bool life_judge_taken_back(const life_planned *plan, const club_life_asked *asked) {
    return asked == NULL || asked->true_ms <= plan->taken_back_ms || club_life_blame(plan->key, "left, though taken back");
}

static bool life_judge_held(const life_planned *plan, const club_life_asked *asked) {
    return asked == NULL ? life_says_why(plan) : club_life_blame(plan->key, "left without a new approval");
}

static bool life_judge(const life_planned *plan) {
    uint32_t times = 0;
    const club_life_asked *asked = life_left(plan, &times);
    if (times > 1u) return club_life_blame(plan->key, "left twice");
    if (plan->taken_back_ms != 0) return life_judge_taken_back(plan, asked);
    if (plan->held_ms != 0) return life_judge_held(plan, asked);
    if (asked != NULL && asked->answer == CLUB_LIFE_SIDE_WELL) return life_judge_time(plan, asked);
    if (plan->refusable) return life_says_why(plan);
    if (!plan->excused) return club_life_blame(plan->key, "did not leave");
    return life_alerted(plan->post) || club_life_blame(plan->key, "is lost, nobody is told");
}

static bool life_all_approved(void) {
    if (club_life_telegram.sends > CLUB_LIFE_ASKED) return club_life_blame("the row", "makes too many calls to keep");
    while (life_sends_judged < club_life_telegram.sends) {
        const char *body = club_life_telegram.asked[life_sends_judged].body;
        bool planned = false;
        for (uint32_t index = 0; index < life_plan_count; index++) {
            if (strstr(body, life_plans[index].key) != NULL) planned = true;
        }
        if (!planned) return club_life_blame("not approved, but left:", body);
        life_sends_judged++;
    }
    return true;
}

static bool life_side_stops_it(void) {
    uint32_t failed = 0;
    for (uint32_t index = 0; index < club_life_telegram.sends && index < CLUB_LIFE_ASKED; index++) {
        club_life_side answer = club_life_telegram.asked[index].answer;
        if (answer == CLUB_LIFE_SIDE_401 || answer == CLUB_LIFE_SIDE_403) return true;
        failed = answer == CLUB_LIFE_SIDE_WELL ? 0 : failed + 1u;
        if (failed >= LIFE_STOP_AFTER) return true;
    }
    return false;
}

static bool life_stop_is_right(bool stopped, club_life_mood mood) {
    if (!stopped) life_stop_explained = false;
    if (stopped && (mood != CLUB_LIFE_ALL_WELL || life_side_stops_it())) life_stop_explained = true;
    return !stopped || life_stop_explained || club_life_blame("the channel", "stopped without a cause");
}

static bool life_time_to_judge(const life_planned *plan, club_life_mood mood, int64_t now_utc) {
    if (mood == CLUB_LIFE_HELD_BACK || now_utc <= plan->due_utc + LIFE_LATE_MOST_S) return false;
    return !plan->excused || life_trouble_until == now_utc || now_utc > life_trouble_until + LIFE_REPAIR_MOST_S;
}

bool club_life_book_look(club_life_mood mood) {
    bool stopped = club_life_stopped();
    int64_t now_utc = club_life_true_ms() / 1000;
    if (!life_stop_is_right(stopped, mood)) return false;
    if (stopped || mood != CLUB_LIFE_ALL_WELL) life_trouble_until = now_utc;
    for (uint32_t index = 0; index < life_plan_count; index++) {
        life_planned *plan = &life_plans[index];
        if (now_utc >= plan->due_utc && life_trouble_until == now_utc) plan->excused = true;
        if (life_time_to_judge(plan, mood, now_utc) && !life_judge(plan)) return false;
    }
    return life_all_approved();
}

bool club_life_book_close(void) {
    for (uint32_t index = 0; index < life_plan_count; index++) {
        if (!life_judge(&life_plans[index])) return false;
    }
    if (club_life_stopped()) return club_life_blame("the stop alert", "stays after the repair");
    return life_all_approved();
}
