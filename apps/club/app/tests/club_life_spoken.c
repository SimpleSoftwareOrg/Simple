#include "apps/club/app/tests/club_life_spoken.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "lib/sim/testfit/testfit.h"

enum { SPOKEN_SENTENCE = 640, SPOKEN_TEXT = 512, SPOKEN_ARGUMENTS = 768, SPOKEN_SETTLE_S = 1200, SPOKEN_WORD = 16 };

typedef struct spoken_turn {
    char post[CLUB_LIFE_POST_CHARS];
    char pub[CLUB_LIFE_POST_CHARS];
    char message[CLUB_LIFE_POST_CHARS];
    const char *rest;
    uint32_t number;
} spoken_turn;

typedef struct spoken_verb {
    const char *word;
    bool (*call)(spoken_turn *turn);
} spoken_verb;

static char spoken_text[SPOKEN_TEXT];

static bool spoken_copy(char *into, size_t room, const char *from, size_t length) {
    if (length >= room) return false;
    memcpy(into, from, length);
    into[length] = '\0';
    return true;
}

static bool spoken_call(const char *action, const spoken_turn *turn, const char *more) {
    static char arguments[SPOKEN_ARGUMENTS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"%s\",\"post_id\":\"%s\"%s", action, turn->post, more);
    return club_life_call("posting", arguments);
}

static void spoken_keep_new_text(void) {
    static const char before[] = "\\u000anew_text:";
    static const char line[] = "\\u000a| ";
    const char *place = strstr(club_life_reply(), before);
    size_t used = 0;
    for (place = place == NULL ? NULL : place + strlen(before); place != NULL && strncmp(place, line, strlen(line)) == 0;) {
        size_t length;
        place += strlen(line);
        length = strcspn(place, "\\\"");
        if (used + length + sizeof line >= sizeof spoken_text) return;
        if (used > 0u && spoken_copy(spoken_text + used, sizeof spoken_text - used, "\\n", 2u)) used += 2u;
        if (spoken_copy(spoken_text + used, sizeof spoken_text - used, place, length)) used += length;
        place += length;
    }
}

static bool spoken_show(spoken_turn *turn) {
    if (!spoken_call("show", turn, "")) return false;
    spoken_keep_new_text();
    if (strncmp(turn->rest, ", it names the step", strlen(", it names the step")) != 0) return true;
    return strstr(club_life_reply(), "cannot go out: ") != NULL;
}

static bool spoken_edit(spoken_turn *turn) {
    static char more[SPOKEN_TEXT + SPOKEN_WORD];
    bool wants_new = strncmp(turn->rest, " with the new text", strlen(" with the new text")) == 0;
    if (wants_new && spoken_text[0] == '\0') return false;
    (void)snprintf(more, sizeof more, ",\"text\":\"%s\"", spoken_text[0] != '\0' ? spoken_text : "As told Band 02");
    return spoken_call("edit", turn, more);
}

static bool spoken_approve(spoken_turn *turn) {
    return club_life_approve(turn->post);
}

static bool spoken_schedule(spoken_turn *turn) {
    return spoken_call("schedule", turn, ",\"at\":\"now\"");
}

static bool spoken_reject(spoken_turn *turn) {
    return spoken_call("reject", turn, "");
}

static bool spoken_withdraw(spoken_turn *turn) {
    return spoken_call("withdraw", turn, "");
}

static bool spoken_delete(spoken_turn *turn) {
    if (strstr(turn->rest, "by hand") == NULL) return false;
    if (turn->message[0] != '\0') return club_life_twins_remove(turn->message);
    club_life_twins_by_hand(turn->number);
    return true;
}

static bool spoken_correct(spoken_turn *turn) {
    static const char before[] = "\\u000atext:\\u000a";
    const char *place = spoken_call("show", turn, "") ? strstr(club_life_reply(), before) : NULL;
    size_t length;
    if (strstr(turn->rest, "by hand") == NULL || place == NULL) return false;
    place += strlen(before);
    length = strcspn(place, "\"");
    if (length == 0u || !spoken_copy(spoken_text, sizeof spoken_text, place, length)) return false;
    return club_life_twins_correct(turn->number, spoken_text);
}

static bool spoken_resolve(spoken_turn *turn) {
    static char arguments[SPOKEN_ARGUMENTS];
    const char *outcome = strstr(turn->rest, "outcome ");
    char word[SPOKEN_WORD] = "";
    size_t length;
    if (outcome == NULL) return false;
    outcome += strlen("outcome ") + strspn(outcome + strlen("outcome "), "\\\"");
    length = strspn(outcome, "abcdefghijklmnopqrstuvwxyz_");
    if (length == 0u || length >= sizeof word) return false;
    memcpy(word, outcome, length);
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"resolve\",\"pub_id\":\"%s\",\"outcome\":\"%s\"", turn->pub, word);
    return club_life_call("posting", arguments);
}

static bool spoken_do_the_answer(spoken_turn *turn) {
    (void)turn;
    return strstr(club_life_reply(), "call resolve with pub_id=") == NULL || club_life_advice_answer("not_online");
}

static bool spoken_place(spoken_turn *turn) {
    static char arguments[SPOKEN_ARGUMENTS];
    unsigned route_id = 0;
    unsigned channel = 0;
    if (sscanf(turn->rest, ", route_id %u and channel %u", &route_id, &channel) != 2) return false;
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"route_ids_set\",\"route_id\":%u,\"channel\":%u,\"destinations\":[%s]", route_id,
                   channel, "{\"kind\":1,\"value\":\"-1009998887776\"}");
    return club_life_call("posting", arguments);
}

static bool spoken_switch(spoken_turn *turn) {
    (void)turn;
    return club_life_twins_switch(true) && club_life_pass(CLUB_LIFE_TWINS_SOON_S);
}

static const spoken_verb spoken_verbs[] = {
    {"show", spoken_show},         {"edit", spoken_edit},     {"approve", spoken_approve}, {"schedule", spoken_schedule},
    {"withdraw", spoken_withdraw}, {"delete", spoken_delete}, {"remove", spoken_delete}, {"resolve", spoken_resolve},
    {"correct", spoken_correct},   {"do what its answer says", spoken_do_the_answer},
    {"route_ids_set", spoken_place}, {"reject", spoken_reject}, {"switch_set", spoken_switch},
};

static bool spoken_is_word(const char *sentence, const char *place, size_t length) {
    static const char letters[] = "abcdefghijklmnopqrstuvwxyz_";
    static const char never[] = "do not call ";
    if (place > sentence && strchr(letters, place[-1]) != NULL) return false;
    if (place[length] != '\0' && strchr(letters, place[length]) != NULL) return false;
    return (size_t)(place - sentence) < strlen(never) || strncmp(place - strlen(never), never, strlen(never)) != 0;
}

static const spoken_verb *spoken_next(const char *sentence, const char **from) {
    for (const char *place = *from; *place != '\0'; place++) {
        for (size_t index = 0; index < sizeof spoken_verbs / sizeof spoken_verbs[0]; index++) {
            size_t length = strlen(spoken_verbs[index].word);
            if (strncmp(place, spoken_verbs[index].word, length) != 0 || !spoken_is_word(sentence, place, length)) continue;
            *from = place + length;
            return &spoken_verbs[index];
        }
    }
    return NULL;
}

static void spoken_cut(char *sentence) {
    static const char *const ends[] = {" channel=", " channel_name=", "; or ", ", or ", "; if the destination was changed by mistake", "\\u000a"};
    for (size_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        char *place = strstr(sentence, ends[index]);
        if (place != NULL) *place = '\0';
    }
}

static bool spoken_steps(spoken_turn *turn, const char *sentence) {
    const char *place = sentence;
    uint32_t steps = 0;
    for (const spoken_verb *verb = spoken_next(sentence, &place); verb != NULL; verb = spoken_next(sentence, &place)) {
        turn->rest = place;
        steps++;
        if (verb->call(turn)) continue;
        (void)fprintf(stderr, "named, but refused: %s, in: %s\nanswer: %.500s\n", verb->word, sentence, club_life_reply());
        return false;
    }
    if (steps == 0u) (void)fprintf(stderr, "names no step: %s\n", sentence);
    return steps > 0u;
}

static void spoken_message(const char *row, spoken_turn *turn) {
    static const char *const names[] = {" message=", " old_message="};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        const char *place = strstr(row, names[index]);
        if (place == NULL) continue;
        place += strlen(names[index]);
        testfit_sure(spoken_copy(turn->message, sizeof turn->message, place, strcspn(place, " \\")));
    }
}

static void spoken_pub(const char *row, spoken_turn *turn) {
    const char *place = strstr(row, "pub_id=");
    if (place == NULL && strstr(row, "kind=pub_attention ") != NULL) place = strstr(row, "subject=");
    if (place != NULL) (void)snprintf(turn->pub, sizeof turn->pub, "%.32s", strchr(place, '=') + 1);
}

static void spoken_first_way(char *words) {
    static const char right[] = "if the old text is right, or ";
    char *other;
    if (strncmp(words, right, strlen(right)) != 0) return;
    memmove(words, words + strlen(right), strlen(words + strlen(right)) + 1u);
    other = strstr(words, "; if ");
    if (other != NULL) *other = '\0';
}

static bool spoken_say(uint32_t number, const char *row, const char *sentence) {
    static char words[SPOKEN_SENTENCE];
    spoken_turn turn = {.number = number};
    if (!club_life_twins_id(number, turn.post)) return false;
    spoken_text[0] = '\0';
    (void)snprintf(words, sizeof words, "%s", sentence);
    spoken_pub(row, &turn);
    spoken_message(row, &turn);
    spoken_first_way(words);
    spoken_cut(words);
    return spoken_steps(&turn, words);
}

bool club_life_spoken_do(uint32_t number, const char *sentence) {
    return spoken_say(number, sentence, sentence);
}

static bool spoken_is_ours(uint32_t number, const char *row) {
    spoken_turn turn = {.number = number};
    spoken_pub(row, &turn);
    if (turn.pub[0] == '\0') return false;
    return club_life_twins_show(number, turn.pub);
}

static bool spoken_find(uint32_t number, bool last_first, char row[CLUB_LIFE_ADVICE_BYTES]) {
    char post[CLUB_LIFE_POST_CHARS];
    uint32_t open = club_life_advice_open();
    if (!club_life_twins_id(number, post)) return false;
    for (uint32_t index = 0; index < open; index++) {
        if (!club_life_advice_row(last_first ? open - 1u - index : index, row)) return false;
        if (strstr(row, post) != NULL || spoken_is_ours(number, row)) return true;
    }
    return false;
}

static bool spoken_row(uint32_t number, const char *row) {
    static char words[CLUB_LIFE_ADVICE_BYTES];
    const char *sentence = strstr(row, " do=");
    char *stands;
    if (sentence == NULL) sentence = strstr(row, " action=");
    if (sentence == NULL) return false;
    if (strncmp(sentence, " do=nothing", strlen(" do=nothing")) == 0) return true;
    (void)snprintf(words, sizeof words, "%s", strchr(sentence, '=') + 1);
    stands = strstr(words, " as_things_stand=");
    if (stands != NULL) *stands = '\0';
    words[strcspn(sentence, "=") == strlen(" action") ? strcspn(words, " ") : strlen(words)] = '\0';
    return spoken_say(number, row, words);
}

bool club_life_spoken_alert(uint32_t number) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    return spoken_find(number, false, row) && spoken_row(number, row);
}

bool club_life_spoken_alert_if_wrong(uint32_t number) {
    static const char wrong[] = "; if it is wrong, ";
    static char row[CLUB_LIFE_ADVICE_BYTES];
    const char *way = spoken_find(number, false, row) ? strstr(row, wrong) : NULL;
    return way != NULL && spoken_say(number, row, way + strlen(wrong));
}

bool club_life_spoken_waiting(uint32_t number) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    char post[CLUB_LIFE_POST_CHARS];
    const char *place;
    if (!club_life_twins_id(number, post) || !club_life_call("posting", "\"action\":\"waiting\"")) return false;
    place = strstr(club_life_reply(), post);
    if (place == NULL || !spoken_copy(row, sizeof row, place, strcspn(place, "\\"))) return false;
    return spoken_row(number, row);
}

static bool spoken_lasts(const char *row) {
    return strstr(row, "; this notice stays until the event is over") != NULL;
}

bool club_life_spoken_only_a_notice(void) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    uint32_t open = club_life_advice_open();
    for (uint32_t index = 0; index < open; index++) {
        if (!club_life_advice_row(index, row) || !spoken_lasts(row)) return false;
    }
    return open > 0u;
}

bool club_life_spoken_all(uint32_t number, uint32_t turns, bool last_first) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    for (uint32_t turn = 0; turn < turns; turn++) {
        if (!spoken_find(number, last_first, row)) return true;
        if (!spoken_row(number, row) || !club_life_pass(SPOKEN_SETTLE_S)) return false;
        if (spoken_lasts(row) && club_life_spoken_only_a_notice()) return true;
    }
    if (!spoken_find(number, last_first, row)) return true;
    (void)fprintf(stderr, "still open after its own steps: %s\n", row);
    return false;
}
