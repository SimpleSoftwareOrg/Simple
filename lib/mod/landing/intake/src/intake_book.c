#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/catalog/landing_checks.h"
#include "lib/mod/landing/intake/src/intake_part.h"

const intake_change *intake_find(const intake_book *book, uint32_t change) {
    for (uint32_t index = 0; index < INTAKE_CHANGES && change != 0; index++) {
        if (book->changes[index].offer.change == change) return &book->changes[index];
    }
    return NULL;
}

intake_change *intake_row(intake_book *book, uint32_t change, uint32_t version) {
    for (uint32_t index = 0; index < INTAKE_CHANGES && change != 0; index++) {
        intake_change *row = &book->changes[index];
        if (row->offer.change == change && row->offer.version == version) return row;
    }
    return NULL;
}

const intake_change *intake_next(const intake_book *book, uint32_t change) {
    const intake_change *next = NULL;
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        const intake_change *row = &book->changes[index];
        if (row->offer.change <= change) continue;
        if (next == NULL || row->offer.change < next->offer.change) next = row;
    }
    return next;
}

uint32_t intake_on_the_way(const intake_book *book) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        if (book->changes[index].offer.change != 0) count++;
    }
    return count;
}

const intake_latest *intake_latest_of(const intake_book *book, uint32_t project) {
    for (uint32_t index = 0; index < INTAKE_PROJECTS && project != 0; index++) {
        if (book->projects[index].project == project) return &book->projects[index];
    }
    return NULL;
}

bool intake_has_room_for(const intake_book *book, uint32_t project) {
    for (uint32_t index = 0; index < INTAKE_PROJECTS; index++) {
        if (book->projects[index].project == project || book->projects[index].project == 0) return true;
    }
    return false;
}

intake_latest *intake_project_row(intake_book *book, uint32_t project) {
    for (uint32_t index = 0; index < INTAKE_PROJECTS && project != 0; index++) {
        intake_latest *latest = &book->projects[index];
        if (latest->project == project) return latest;
        if (latest->project != 0) continue;
        latest->project = project;
        return latest;
    }
    return NULL;
}

uint32_t intake_project_of_order(const intake_book *book, uint64_t order) {
    for (uint32_t index = 0; index < INTAKE_PROJECTS && order != 0; index++) {
        if (book->projects[index].open == order) return book->projects[index].project;
    }
    return 0;
}

bool intake_is_open(const intake_book *book, const intake_change *row) {
    const intake_latest *latest = intake_latest_of(book, row->offer.project);
    return latest != NULL && latest->open != 0;
}

uint32_t intake_landing_of(const intake_book *book, const intake_change *row) {
    const intake_latest *latest = intake_latest_of(book, row->offer.project);
    return latest == NULL ? 0 : latest->landing;
}

const intake_past *intake_find_past(const intake_book *book, uint32_t change) {
    const intake_past *newest = NULL;
    for (uint32_t index = 0; index < INTAKE_PAST && change != 0; index++) {
        const intake_past *past = &book->past[index];
        if (past->offer.change != change) continue;
        if (newest == NULL || past->stamp > newest->stamp) newest = past;
    }
    return newest;
}

static void end_all_versions(intake_book *book, uint32_t change) {
    for (uint32_t index = 0; index < INTAKE_PAST; index++) {
        if (book->past[index].offer.change == change) book->past[index].end = INTAKE_HAS_LANDED;
    }
}

void intake_remember(intake_book *book, const intake_change *row, intake_end end, uint64_t stamp) {
    intake_past *oldest = &book->past[0];
    for (uint32_t index = 0; index < INTAKE_PAST; index++) {
        if (book->past[index].stamp < oldest->stamp) oldest = &book->past[index];
    }
    memset(oldest, 0, sizeof *oldest);
    oldest->offer = row->offer;
    oldest->stamp = stamp;
    oldest->end = INTAKE_WENT_BACK;
    if (end == INTAKE_HAS_LANDED) end_all_versions(book, row->offer.change);
}

bool intake_is_known(const intake_book *book, uint32_t change) {
    return intake_find(book, change) != NULL || intake_find_past(book, change) != NULL;
}

bool intake_sound(const ev_entry *entry, const void *event, uint32_t bytes, ev_bytes tail) {
    ev_bytes whole = {.bytes = event, .len = bytes};
    if (tail.len != 0) whole = (ev_bytes){.bytes = tail.bytes - bytes, .len = bytes + tail.len};
    return landing_sound(entry, whole);
}

static bool same_key(const landing_key *one, const landing_key *other) {
    return one->seq != 0 && one->seq == other->seq && one->cluster == other->cluster && one->epoch == other->epoch;
}

bool intake_same_who(const intake_who *one, const intake_who *other) {
    return same_key(&one->run, &other->run) || (one->person != 0 && one->person == other->person);
}

static bool same_work(const intake_offer *one, const intake_offer *other) {
    if (one->change == 0) return false;
    if (one->change == other->change) return true;
    return one->id_bytes == other->id_bytes && memcmp(one->commit, other->commit, sizeof one->commit) == 0;
}

bool intake_is_author(const intake_book *book, const intake_offer *offer, const intake_who *who) {
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        const intake_offer *one = &book->changes[index].offer;
        if (same_work(one, offer) && intake_same_who(who, &one->author)) return true;
    }
    for (uint32_t index = 0; index < INTAKE_PAST; index++) {
        const intake_offer *one = &book->past[index].offer;
        if (same_work(one, offer) && intake_same_who(who, &one->author)) return true;
    }
    return false;
}
