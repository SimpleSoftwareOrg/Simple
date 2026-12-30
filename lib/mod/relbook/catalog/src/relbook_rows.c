#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/relbook/catalog/src/relbook_inner.h"

void relbook_add(uint64_t *sum, uint64_t more) {
    *sum = more > UINT64_MAX - *sum ? UINT64_MAX : *sum + more;
}

bool relbook_no_digest(const uint8_t *digest) {
    static const uint8_t none[RELEASE_DIGEST_BYTES];
    return memcmp(digest, none, sizeof none) == 0;
}

uint32_t relbook_place(const relbook_book *book, uint32_t project, uint64_t release) {
    uint32_t place = 0;
    while (place < book->count && (book->rows[place].release != release || book->rows[place].project != project)) place++;
    return place;
}

relbook_row *relbook_row_of(relbook_book *book, uint32_t project, uint64_t release) {
    uint32_t place = relbook_place(book, project, release);
    return place < book->count ? &book->rows[place] : NULL;
}

static bool is_end_of(const release_ended *end, uint32_t project, uint64_t release) {
    return end->release == release && end->project == project;
}

static uint32_t ended_place(const relbook_book *book, uint32_t project, uint64_t release) {
    uint32_t place = 0;
    while (place < book->ended_count && !is_end_of(&book->ended[place].end, project, release)) place++;
    return place;
}

relbook_ended *relbook_ended_at(relbook_book *book, uint32_t project, uint64_t release) {
    uint32_t place = ended_place(book, project, release);
    return place < book->ended_count ? &book->ended[place] : NULL;
}

const relbook_ended *relbook_end_of(const relbook_book *book, uint32_t project, uint64_t release) {
    uint32_t place = ended_place(book, project, release);
    return place < book->ended_count ? &book->ended[place] : NULL;
}

static bool is_system(const relbook_system *system, uint32_t project, core_str_t name) {
    return system->project == project && core_str_eq((core_str_t){system->name, system->name_bytes}, name);
}

uint32_t relbook_system_at(const relbook_book *book, uint32_t project, core_str_t name) {
    uint32_t place = 0;
    while (place < RELBOOK_SYSTEMS && !is_system(&book->systems[place], project, name)) place++;
    return place;
}

bool relbook_system_room(const relbook_book *book, uint32_t project, core_str_t system) {
    return relbook_system_at(book, project, system) < RELBOOK_SYSTEMS ||
           relbook_system_at(book, 0, (core_str_t){0}) < RELBOOK_SYSTEMS;
}

uint32_t relbook_take_system(relbook_book *book, uint32_t project, core_str_t name) {
    uint32_t place = relbook_system_at(book, project, name);
    if (place < RELBOOK_SYSTEMS) return place;
    place = relbook_system_at(book, 0, (core_str_t){0});
    memcpy(book->systems[place].name, name.ptr, name.len);
    book->systems[place].name_bytes = core_at_most_u32(name.len, RELEASE_NAME_MOST);
    book->systems[place].project = project;
    return place;
}

uint32_t relbook_running(const relbook_book *book, uint32_t system) {
    uint32_t place = 0;
    while (place < book->count && (book->rows[place].system != system || book->rows[place].step == 0u)) place++;
    return place;
}

bool relbook_room(const relbook_book *book, uint32_t project, core_str_t system) {
    uint32_t waiting = 0;
    for (uint32_t place = 0; place < book->count; place++) {
        if (book->rows[place].step == 0u) waiting++;
    }
    return book->count < RELBOOK_OPEN && waiting < RELBOOK_WAITING && relbook_system_room(book, project, system);
}

bool relbook_from_served(const relbook_book *book, const relbook_row *row) {
    const relbook_pair *now = &book->systems[row->system].now;
    if (relbook_no_digest(now->new_digest)) return !relbook_was_stopped(book, row->old_digest);
    return memcmp(now->new_digest, row->old_digest, sizeof row->old_digest) == 0;
}
