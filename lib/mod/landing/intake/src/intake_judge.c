#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/intake/src/intake_part.h"

static const intake_verdict taken = {.result = LANDING_RESULT_TAKEN};
static const intake_verdict taken_already = {.result = LANDING_RESULT_TAKEN_ALREADY};
static const intake_verdict taken_for_later = {.result = LANDING_RESULT_TAKEN_FOR_LATER};

static intake_verdict refused(uint8_t why) {
    return (intake_verdict){.result = LANDING_RESULT_REFUSED, .why = why};
}

static bool same_commit(const intake_offer *offer, const uint8_t *commit, uint32_t id_bytes) {
    return offer->id_bytes == id_bytes && memcmp(offer->commit, commit, LANDING_DIGEST_BYTES) == 0;
}

static bool same_word(const intake_offer *offer, const landing_brought *event) {
    if (offer->project != event->project || offer->word_kind != event->word_kind || offer->word != event->word) return false;
    return event->word_kind != LANDING_WORD_ITEM || memcmp(&offer->item, &event->item, sizeof offer->item) == 0;
}

static const intake_offer *offer_of_word(const intake_book *book, const landing_brought *event) {
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        const intake_offer *offer = &book->changes[index].offer;
        if (offer->change != 0 && same_word(offer, event)) return offer;
    }
    const intake_past *found = NULL;
    for (uint32_t index = 0; index < INTAKE_PAST; index++) {
        const intake_past *past = &book->past[index];
        if (past->end != INTAKE_WENT_BACK || !same_word(&past->offer, event)) continue;
        if (found == NULL || past->stamp > found->stamp) found = past;
    }
    return found == NULL ? NULL : &found->offer;
}

static uint8_t why_no_new_version(const intake_book *book, const landing_brought *event, const intake_offer *old) {
    if (old->word_kind == LANDING_WORD_PUSH && old->author.person != event->person) return LANDING_REFUSED_OTHER_PERSON;
    const intake_change *row = intake_find(book, old->change);
    if (row == NULL) return LANDING_REFUSED_NOT;
    if (same_commit(old, event->commit, event->id_bytes)) return LANDING_REFUSED_SAME_COMMIT;
    return intake_is_open(book, row) ? LANDING_REFUSED_LANDING_OPEN : LANDING_REFUSED_NOT;
}

static uint8_t why_not_on_this_line(const intake_latest *latest, const landing_brought *event) {
    if (latest == NULL) return event->takes_back != 0 ? LANDING_REFUSED_NO_LANDING : LANDING_REFUSED_NOT;
    if (latest->id_bytes != 0 && latest->id_bytes != event->id_bytes) return LANDING_REFUSED_NO_CHANGE;
    return event->takes_back > latest->landing ? LANDING_REFUSED_NO_LANDING : LANDING_REFUSED_NOT;
}

static uint8_t why_not_offered(const intake_book *book, const landing_brought *event, bool replaces) {
    uint8_t why = why_not_on_this_line(intake_latest_of(book, event->project), event);
    if (event->source != LANDING_SOURCE_HOOK) return LANDING_REFUSED_NOT_YET;
    if (why != LANDING_REFUSED_NOT) return why;
    if (event->run.seq == 0 && event->person == 0) return LANDING_REFUSED_NOT_FOR_PERSON;
    if (!intake_has_room_for(book, event->project)) return LANDING_REFUSED_FULL;
    return !replaces && intake_on_the_way(book) == INTAKE_CHANGES ? LANDING_REFUSED_FULL : LANDING_REFUSED_NOT;
}

intake_place intake_judge_brought(const intake_book *book, const landing_brought *event) {
    const intake_offer *old = offer_of_word(book, event);
    intake_place place = {.verdict = taken, .change = book->newest_change + 1, .version = 1};
    bool replaces = old != NULL && intake_find(book, old->change) != NULL;
    uint8_t why = why_not_offered(book, event, replaces);
    if (why != LANDING_REFUSED_NOT) return (intake_place){.verdict = refused(why)};
    if (old == NULL) return place;
    why = why_no_new_version(book, event, old);
    place.change = old->change;
    place.version = why == LANDING_REFUSED_NOT ? old->version + 1 : old->version;
    place.replaces = replaces;
    if (why != LANDING_REFUSED_NOT) place.verdict = refused(why);
    return place;
}

static uint8_t why_not_this(const intake_offer *offer, const intake_named *named) {
    if (named->version < offer->version) return LANDING_REFUSED_OLD_VERSION;
    if (named->version > offer->version) return LANDING_REFUSED_NO_CHANGE;
    if (named->commit == NULL || same_commit(offer, named->commit, named->id_bytes)) return LANDING_REFUSED_NOT;
    return LANDING_REFUSED_OTHER_COMMIT;
}

static uint8_t why_not_on_the_way(const intake_book *book, const intake_named *named) {
    const intake_change *row = intake_find(book, named->change);
    const intake_past *past = intake_find_past(book, named->change);
    if (row != NULL) return why_not_this(&row->offer, named);
    if (past == NULL) return LANDING_REFUSED_NO_CHANGE;
    uint8_t why = why_not_this(&past->offer, named);
    if (why != LANDING_REFUSED_NOT) return why;
    return past->end == INTAKE_HAS_LANDED ? LANDING_REFUSED_LANDS_ALREADY : LANDING_REFUSED_NO_CHANGE;
}

static uint8_t why_not_this_yes(const intake_book *book, const intake_change *row, const landing_agreed *event) {
    intake_who who = {.run = event->run, .person = event->person};
    if (row->lands != 0) return LANDING_REFUSED_LANDS_ALREADY;
    if (row->goes.why != 0) return LANDING_REFUSED_NO_CHANGE;
    if (event->kind == LANDING_AGREES_PROTECTED) return LANDING_REFUSED_NOT;
    return intake_is_author(book, &row->offer, &who) ? LANDING_REFUSED_OWN_CHANGE : LANDING_REFUSED_NOT;
}

static uint8_t why_not_this_kind(const ev_head *head, const landing_agreed *event) {
    if (event->kind != LANDING_AGREES_READ && event->kind != LANDING_AGREES_PROTECTED) return LANDING_REFUSED_NOT_YET;
    bool sound = head->len == sizeof *event && intake_sound(&landing_agreed_entry, event, sizeof *event, (ev_bytes){0});
    return sound ? LANDING_REFUSED_NOT : LANDING_REFUSED_NO_CHANGE;
}

intake_word intake_word_of(const ev_head *head, const landing_agreed *event) {
    bool owns = event->kind == LANDING_AGREES_PROTECTED;
    bool agrees = owns || event->kind == LANDING_AGREES_READ;
    return (intake_word){.who = {.run = event->run, .person = event->person}, .seq = head->seq, .change = event->change,
                         .version = event->version, .agrees = agrees ? 1 : 0, .owner = owns ? 1 : 0, .class = event->class};
}

intake_verdict intake_judge_agreed(const intake_book *book, const ev_head *head, const landing_agreed *event) {
    intake_named named = {.commit = event->commit, .change = event->change, .version = event->version, .id_bytes = event->id_bytes};
    intake_word word = intake_word_of(head, event);
    intake_yes yes;
    uint8_t why = why_not_this_kind(head, event);
    if (why == LANDING_REFUSED_NOT) why = why_not_on_the_way(book, &named);
    if (why != LANDING_REFUSED_NOT) return refused(why);
    const intake_change *row = intake_find(book, event->change);
    why = why_not_this_yes(book, row, event);
    if (why != LANDING_REFUSED_NOT) return refused(why);
    return intake_take_yes(book, row, &word, &yes) ? taken : taken_already;
}

static bool take_reader(intake_yes *yes, const intake_word *word) {
    for (uint32_t index = 0; index < yes->reader_count; index++) {
        if (intake_same_who(&yes->readers[index], &word->who)) return false;
    }
    if (yes->reader_count >= INTAKE_READERS) return false;
    yes->readers[yes->reader_count] = word->who;
    yes->reader_count++;
    return true;
}

static bool take_owner(intake_yes *yes, bool author) {
    if (yes->owner == INTAKE_OTHER_OWNER || (author && yes->owner == INTAKE_AUTHOR_OWNS)) return false;
    yes->owner = author ? INTAKE_AUTHOR_OWNS : INTAKE_OTHER_OWNER;
    return true;
}

bool intake_take_yes(const intake_book *book, const intake_change *row, const intake_word *word, intake_yes *yes) {
    *yes = row->yes;
    bool is_new = word->owner != 0 ? take_owner(yes, intake_is_author(book, &row->offer, &word->who)) : take_reader(yes, word);
    if (word->class == LANDING_CLASS_USUAL || word->class == yes->class) return is_new;
    yes->class = word->class;
    return true;
}

static intake_verdict judge_going(const intake_book *book, const intake_named *named) {
    uint8_t why = why_not_on_the_way(book, named);
    if (why != LANDING_REFUSED_NOT) return refused(why);
    const intake_change *row = intake_find(book, named->change);
    if (row->goes.why != 0) return taken_already;
    return intake_is_open(book, row) ? taken_for_later : taken;
}

intake_verdict intake_judge_not_agreed(const intake_book *book, const landing_not_agreed *event) {
    intake_named named = {.commit = event->commit, .change = event->change, .version = event->version, .id_bytes = event->id_bytes};
    if (!intake_sound(&landing_not_agreed_entry, event, sizeof *event, (ev_bytes){0})) return refused(LANDING_REFUSED_NO_CHANGE);
    return judge_going(book, &named);
}

intake_verdict intake_judge_wished(const intake_book *book, const landing_wished *event) {
    intake_named named = {.change = event->change, .version = event->version};
    if (!intake_sound(&landing_wished_entry, event, sizeof *event, (ev_bytes){0})) return refused(LANDING_REFUSED_NO_CHANGE);
    return event->what == LANDING_WISH_OUT ? judge_going(book, &named) : refused(LANDING_REFUSED_NOT_YET);
}
