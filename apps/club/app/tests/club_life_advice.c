#include "apps/club/app/tests/club_life_advice.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/app/tests/club_life_twins.h"

enum {
    ADVICE_WORD = 32,
    ADVICE_ID = 40,
    ADVICE_ARGUMENTS = 256,
    ADVICE_SETTLE_S = 1200,
    ADVICE_ROWS = 16,
    ADVICE_KEPT = 128,
    ADVICE_HOURS = 8,
    ADVICE_TEXT = 1024,
    ADVICE_WAITING_MOST = 4
};

typedef struct advice_step {
    char action[ADVICE_WORD];
    char post[ADVICE_ID];
    char pub[ADVICE_ID];
    char message[ADVICE_ID];
    uint32_t number;
    bool by_hand;
    bool looks_first;
    bool is_typed;
    bool plan_again;
    bool nothing;
    bool no_number;
    bool old_by_hand;
    bool gone_by_hand;
    bool is_beside;
    bool writes;
} advice_step;

typedef struct advice_way {
    const char *action;
    bool (*follow)(const advice_step *step);
} advice_way;

static bool advice_wants;
static bool advice_reads;
static const char advice_start[] = "\\u000aalert kind=";

bool club_life_advice_row(uint32_t index, char row[CLUB_LIFE_ADVICE_BYTES]) {
    const char *place;
    const char *end;
    size_t length;
    row[0] = '\0';
    if (!club_life_call("posting", "\"action\":\"alerts\"")) return false;
    place = strstr(club_life_reply(), advice_start);
    for (uint32_t skipped = 0; place != NULL && skipped < index; skipped++) place = strstr(place + 1, advice_start);
    if (place == NULL) return false;
    place += strlen("\\u000a");
    end = strstr(place, "\\u000a");
    length = end == NULL ? strlen(place) : (size_t)(end - place);
    if (length >= CLUB_LIFE_ADVICE_BYTES) {
        (void)fprintf(stderr, "an alert is longer than the kit reads\n");
        return false;
    }
    memcpy(row, place, length);
    row[length] = '\0';
    return true;
}

static void advice_take(const char *row, const char *name, char out[ADVICE_ID]) {
    const char *place = strstr(row, name);
    size_t length = place == NULL ? 0 : strspn(place + strlen(name), "0123456789abcdefghijklmnopqrstuvwxyz_");
    if (length >= ADVICE_WORD + 1u) length = 0;
    if (length > 0) memcpy(out, place + strlen(name), length);
    out[length] = '\0';
}

static const char *advice_pointed(const char *row) {
    static const char before[] = "do=first settle whether the post is online: see the alert with ";
    static char other[CLUB_LIFE_ADVICE_BYTES];
    const char *place = strstr(row, before);
    char pub[ADVICE_ID] = "";
    char wanted[ADVICE_WORD * 2];
    if (place == NULL) return NULL;
    advice_take(place, "pub_id=", pub);
    (void)snprintf(wanted, sizeof wanted, " action=resolve pub_id=%s ", pub);
    for (uint32_t index = 0; index < ADVICE_ROWS && club_life_advice_row(index, other); index++) {
        if (strstr(other, wanted) != NULL) return other;
    }
    return NULL;
}

static bool advice_settles(const char *row) {
    return strstr(row, "action=resolve ") != NULL || advice_pointed(row) != NULL;
}

static bool advice_is_one_of(const char *row, const char *const *kinds, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const char *kind = row + strlen("alert kind=");
        size_t length = kinds[index] == NULL ? 0 : strlen(kinds[index]);
        bool settles = length > 0 && kinds[index][length - 1u] == '?';
        if (settles) length--;
        if (settles && !advice_settles(row)) continue;
        if (length > 0 && strncmp(kind, kinds[index], length) == 0 && kind[length] == ' ') return true;
    }
    return false;
}

bool club_life_advice_only(const char *const *kinds, uint32_t count) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    bool good = club_life_told("\"action\":\"alerts\"", "alerts: ");
    for (uint32_t index = 0; index < ADVICE_ROWS && club_life_advice_row(index, row); index++) {
        if (advice_is_one_of(row, kinds, count)) continue;
        (void)fprintf(stderr, "not expected: %s\n", row);
        good = false;
    }
    return good;
}

static uint32_t advice_number(const char *post) {
    char known[CLUB_LIFE_POST_CHARS];
    for (uint32_t number = CLUB_LIFE_LAST_WEEK; number <= CLUB_LIFE_THIS_WEEK; number++) {
        if (club_life_twins_id(number, known) && strcmp(known, post) == 0) return number;
    }
    return 0;
}

static uint32_t advice_number_of_pub(const char *pub) {
    for (uint32_t number = CLUB_LIFE_LAST_WEEK; number <= CLUB_LIFE_THIS_WEEK; number++) {
        if (pub[0] != '\0' && club_life_twins_show(number, pub)) return number;
    }
    return 0;
}

static bool advice_post_call(const char *action, const advice_step *step, const char *more) {
    static char arguments[ADVICE_ARGUMENTS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"%s\",\"post_id\":\"%s\"%s", action, step->post, more);
    return club_life_call("posting", arguments);
}


static bool advice_looks_first(const advice_step *step) {
    if (!step->is_typed || step->looks_first) return true;
    (void)fprintf(stderr, "a typed number, and no word to look at the message first\n");
    return false;
}

static bool advice_remove_by_hand(const advice_step *step) {
    if (!advice_looks_first(step)) return false;
    if (step->number != 0u) club_life_twins_by_hand(step->number);
    return true;
}

static bool advice_withdraw(const advice_step *step) {
    if (step->by_hand && !advice_remove_by_hand(step)) return false;
    return advice_post_call("withdraw", step, "");
}

static bool advice_schedule(const advice_step *step) {
    return advice_post_call("schedule", step, ",\"at\":\"now\"");
}

static bool advice_approve(const advice_step *step) {
    return club_life_approve(step->post) && (!step->plan_again || advice_schedule(step));
}

static bool advice_next_draft(char post[ADVICE_ID]) {
    static const char before[] = "\\u000apost ";
    const char *row = club_life_call("posting", "\"action\":\"waiting\"") ? strstr(club_life_reply(), before) : NULL;
    char action[ADVICE_ID] = "";
    while (row != NULL) {
        advice_take(row, "action=", action);
        advice_take(row, before, post);
        if (strcmp(action, "approve") == 0) return true;
        row = strstr(row + 1, before);
    }
    return false;
}

static bool advice_waiting(const advice_step *step) {
    char post[ADVICE_ID];
    uint32_t turn = 0;
    while (turn < ADVICE_WAITING_MOST && advice_next_draft(post)) {
        if (!club_life_approve(post)) return false;
        turn++;
    }
    return turn > 0u && step->post[0] == '\0';
}

static bool advice_edit(const advice_step *step) {
    const char *text = step->number == CLUB_LIFE_LAST_WEEK ? ",\"text\":\"By advice Band 01\"" : ",\"text\":\"By advice Band 02\"";
    if (!advice_post_call("edit", step, text) || !club_life_approve(step->post)) return false;
    return !step->plan_again || advice_schedule(step);
}

static bool advice_keep_the_text(const advice_step *step) {
    static const char before[] = "\\u000atext:\\u000a";
    static char more[ADVICE_ARGUMENTS];
    char kept[ADVICE_KEPT] = "";
    const char *place = strstr(club_life_reply(), before);
    size_t length;
    if (place == NULL) return false;
    place += strlen(before);
    length = strcspn(place, "\\\"");
    if (length == 0 || length >= sizeof kept) return false;
    memcpy(kept, place, length);
    (void)snprintf(more, sizeof more, ",\"text\":\"%s\"", kept);
    return advice_post_call("edit", step, more) && club_life_approve(step->post);
}

static bool advice_show(const advice_step *step) {
    if (!club_life_show(step->post)) return false;
    if (step->nothing) return true;
    if (step->old_by_hand) return club_life_twins_remove(step->message);
    if (step->writes) return advice_edit(step);
    if (strstr(club_life_reply(), "\\u000achoose: ") != NULL) return advice_keep_the_text(step);
    return strstr(club_life_reply(), "\\u000astate: draft") == NULL || club_life_approve(step->post);
}

static bool advice_switch(const advice_step *step) {
    (void)step;
    return club_life_twins_switch(true);
}

static bool advice_resolve_as(const advice_step *step, const char *more) {
    static char arguments[ADVICE_ARGUMENTS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"resolve\",\"pub_id\":\"%s\"%s", step->pub, more);
    return club_life_call("posting", arguments);
}

static bool advice_send_anew(const advice_step *step) {
    if (!advice_resolve_as(step, "")) return false;
    if (strstr(club_life_reply(), "Or delete it by hand and call resolve with outcome \\\"not_online\\\"") == NULL) return false;
    club_life_twins_by_hand(step->number);
    return advice_resolve_as(step, ",\"outcome\":\"not_online\"");
}

static void advice_note_title(const char *end, char title[ADVICE_WORD]) {
    static const char before[] = ", for \\\"";
    const char *place = strstr(club_life_reply(), before);
    size_t length = place == NULL || place > end ? 0u : strcspn(place + strlen(before), "\\");
    if (length >= ADVICE_WORD) length = 0;
    if (length > 0u) memcpy(title, place + strlen(before), length);
    title[length] = '\0';
}

static void advice_note_the_event(void) {
    const char *now = strstr(club_life_reply(), " that starts on ");
    const char *place = now != NULL ? now : strstr(club_life_reply(), "; the post still names ");
    const char *clock = place == NULL ? NULL : strstr(place, " at ");
    char hours[ADVICE_HOURS] = "";
    char title[ADVICE_WORD] = "";
    if (clock != NULL) (void)snprintf(hours, sizeof hours, "%lu,", strtoul(clock + strlen(" at "), NULL, 10));
    if (now != NULL) advice_note_title(now, title);
    club_life_twins_told(hours, title);
}

static bool advice_sees_the_text(void) {
    static const char before[] = "that begins \\\"";
    const char *place = strstr(club_life_reply(), before);
    const char *end = place == NULL ? NULL : strstr(place + strlen(before), "\\\"");
    char words[ADVICE_KEPT] = "";
    size_t length = end == NULL ? 0 : (size_t)(end - place) - strlen(before);
    if (length == 0u || length >= sizeof words) return false;
    memcpy(words, place + strlen(before), length);
    if (strstr(words, "  ") != NULL) *strstr(words, "  ") = '\0';
    advice_note_the_event();
    return club_life_twins_is_as_told(words);
}

static bool advice_shown_text(const advice_step *step, char text[ADVICE_TEXT]) {
    static const char before[] = "\\u000atext:\\u000a";
    char post[CLUB_LIFE_POST_CHARS];
    const char *place;
    size_t length;
    if (!club_life_twins_id(step->number, post) || !club_life_show(post)) return false;
    place = strstr(club_life_reply(), before);
    if (place == NULL) return false;
    place += strlen(before);
    length = strcspn(place, "\"");
    if (length == 0u || length >= ADVICE_TEXT) return false;
    memcpy(text, place, length);
    text[length] = '\0';
    return true;
}

static bool advice_close_and_send(const advice_step *step) {
    static char text[ADVICE_TEXT];
    if (!advice_resolve_as(step, ",\"outcome\":\"not_online\"")) return false;
    if (!advice_wants || strstr(club_life_reply(), "To send the new text after all, call edit with it, then approve.") == NULL) return true;
    return club_life_pass(ADVICE_SETTLE_S) && advice_shown_text(step, text) && club_life_twins_edit(step->number, text);
}

static bool advice_correct_by_hand(const advice_step *step) {
    static char text[ADVICE_TEXT];
    bool looks_first = strstr(club_life_reply(), "Look first whether message ") != NULL;
    bool done;
    advice_note_the_event();
    if (!advice_shown_text(step, text)) return false;
    done = looks_first ? club_life_twins_correct(step->number, text) : club_life_twins_correct_named(step->message, text);
    return done && advice_resolve_as(step, ",\"outcome\":\"online\"");
}

static bool advice_resolve_by_text(const advice_step *step) {
    bool again;
    if (!advice_resolve_as(step, "")) return strstr(club_life_reply(), "Simple is still looking") != NULL;
    if (strstr(club_life_reply(), "by hand, so that it is a post that begins ") != NULL) return advice_correct_by_hand(step);
    if (advice_sees_the_text()) return false;
    if (strstr(club_life_reply(), "that begins ") == NULL && club_life_twins_online(step->number) > 0u) return false;
    again = advice_wants && strstr(club_life_reply(), "send_again") != NULL;
    return again ? advice_resolve_as(step, ",\"outcome\":\"send_again\"") : advice_close_and_send(step);
}

static bool advice_may_delete(const advice_step *step) {
    if (advice_wants && !step->is_beside) {
        (void)fprintf(stderr, "a row asks to delete a post that is wanted\n");
        return false;
    }
    return advice_looks_first(step);
}

static bool advice_delete_the_one(const advice_step *step) {
    uint32_t online = club_life_twins_online(step->number);
    if (!advice_may_delete(step)) return false;
    if (!step->is_typed && step->message[0] != '\0') return club_life_twins_remove(step->message);
    if (online > 1u) {
        (void)fprintf(stderr, "more than one is online, and the row does not say which to delete\n");
        return false;
    }
    if (online == 1u) club_life_twins_by_hand(step->number);
    return true;
}

static bool advice_delete_and_resolve(const advice_step *step) {
    return advice_delete_the_one(step) && advice_resolve_as(step, ",\"outcome\":\"not_online\"");
}

static bool advice_resolve(const advice_step *step) {
    uint32_t message = club_life_twins_message(step->number);
    char more[ADVICE_WORD * 2] = ",\"outcome\":\"online\"";
    if (step->number == 0u) return false;
    if (step->gone_by_hand) return advice_delete_and_resolve(step);
    if (advice_reads && advice_resolve_by_text(step)) return true;
    if (step->no_number && message == 0u) return advice_send_anew(step);
    if (club_life_twins_online(step->number) == 0u) return advice_resolve_as(step, ",\"outcome\":\"not_online\"");
    if (message != 0u) (void)snprintf(more, sizeof more, ",\"outcome\":\"online\",\"message\":\"%u\"", (unsigned)message);
    return advice_resolve_as(step, more);
}

bool club_life_advice_settle(uint32_t number, const char *outcome, const char *more) {
    static const char before[] = "\\u000apub ";
    static char arguments[ADVICE_ARGUMENTS];
    char pub[CLUB_LIFE_POST_CHARS] = "";
    const char *place;
    if (!club_life_twins_show(number, before)) return false;
    for (place = strstr(club_life_reply(), before); strstr(place + 1, before) != NULL;) place = strstr(place + 1, before);
    memcpy(pub, place + strlen(before), sizeof pub - 1u);
    if (strspn(pub, "0123456789abcdef") != sizeof pub - 1u) return false;
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"resolve\",\"pub_id\":\"%s\",\"outcome\":\"%s\"%s", pub, outcome, more);
    return club_life_call("posting", arguments);
}

bool club_life_advice_settle_pub(const char *pub, const char *outcome) {
    static char arguments[ADVICE_ARGUMENTS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"resolve\",\"pub_id\":\"%s\",\"outcome\":\"%s\"", pub, outcome);
    return club_life_call("posting", arguments);
}

bool club_life_advice_answer(const char *outcome) {
    char pub[ADVICE_ID];
    advice_take(club_life_reply(), "call resolve with pub_id=", pub);
    if (pub[0] != '\0' && strstr(club_life_reply(), outcome) != NULL) return club_life_advice_settle_pub(pub, outcome);
    (void)fprintf(stderr, "no call of resolve with %s in: %.400s\n", outcome, club_life_reply());
    return false;
}

bool club_life_advice_names(uint32_t number) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    char post[CLUB_LIFE_POST_CHARS];
    char pub[ADVICE_ID];
    if (!club_life_twins_id(number, post)) return false;
    for (uint32_t index = 0; index < ADVICE_ROWS && club_life_advice_row(index, row); index++) {
        if (strstr(row, post) != NULL) return true;
        advice_take(row, "pub_id=", pub);
        if (advice_number_of_pub(pub) == number) return true;
    }
    return false;
}

static void advice_read(const char *row, advice_step *step) {
    advice_take(row, "post_id=", step->post);
    advice_take(row, "pub_id=", step->pub);
    advice_take(row, " message=", step->message);
    step->old_by_hand = strstr(row, "do=delete the old message there by hand") != NULL;
    step->gone_by_hand = strstr(row, "then call resolve with outcome not_online") != NULL;
    step->is_beside = strstr(row, "it takes down the new text") != NULL || strstr(row, "delete the old post there by hand") != NULL;
    step->by_hand = strstr(row, "by hand") != NULL;
    step->looks_first = strstr(row, "look first whether message ") != NULL;
    step->is_typed = strstr(row, "was typed by hand") != NULL;
    step->writes = strstr(row, "show, call edit with the new text, then approve") != NULL;
    step->plan_again = strstr(row, "schedule it again") != NULL;
    step->nothing = strstr(row, "do=nothing") != NULL;
    step->no_number = strstr(row, "Simple does not know its number: call resolve") != NULL;
    step->number = step->post[0] != '\0' ? advice_number(step->post) : advice_number_of_pub(step->pub);
}

bool club_life_advice_follow(const char *row) {
    static const advice_way ways[] = {
        {"approve", advice_approve}, {"withdraw", advice_withdraw}, {"schedule", advice_schedule}, {"edit", advice_edit},
        {"show", advice_show}, {"switch_set", advice_switch}, {"resolve", advice_resolve}, {"waiting", advice_waiting},
    };
    advice_step step = {.number = 0};
    char action[ADVICE_ID];
    const char *pointed = advice_pointed(row);
    const char *asks = pointed == NULL ? row : pointed;
    advice_take(asks, "action=", action);
    advice_read(asks, &step);
    for (uint32_t index = 0; index < sizeof ways / sizeof ways[0]; index++) {
        if (strcmp(ways[index].action, action) == 0) return ways[index].follow(&step);
    }
    (void)fprintf(stderr, "no such call: %s\n", row);
    return false;
}

void club_life_advice_wants(bool online) {
    advice_wants = online;
    advice_reads = true;
}

uint32_t club_life_advice_open(void) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    uint32_t open = 0;
    while (open < ADVICE_ROWS && club_life_advice_row(open, row)) open++;
    return open;
}

uint32_t club_life_advice_left(void) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    uint32_t left = 0;
    for (uint32_t index = 0; index < ADVICE_ROWS && club_life_advice_row(index, row); index++) {
        if (strstr(row, "do=the event has begun, nothing to do") == NULL) left++;
    }
    return left;
}

static bool advice_choose(bool last_first, char row[CLUB_LIFE_ADVICE_BYTES]) {
    uint32_t open = club_life_advice_open();
    if (open == 0u) return club_life_advice_row(0, row);
    for (uint32_t index = 0; index < open; index++) {
        if (!club_life_advice_row(last_first ? open - 1u - index : index, row)) return false;
        if (strstr(row, "nothing to do") == NULL && strstr(row, "do=nothing") == NULL) return true;
    }
    return club_life_advice_left() > 0u;
}

bool club_life_advice_follow_all(uint32_t steps, bool last_first) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    for (uint32_t step = 0; step < steps; step++) {
        if (!advice_choose(last_first, row)) return true;
        if (!club_life_advice_follow(row)) {
            (void)fprintf(stderr, "advice refused: %s\nanswer: %.400s\n", row, club_life_reply());
            return false;
        }
        if (!club_life_pass(ADVICE_SETTLE_S)) return false;
    }
    if (club_life_advice_left() == 0u || !club_life_advice_row(0, row)) return true;
    (void)fprintf(stderr, "still open after its advice: %s\n", row);
    return false;
}
