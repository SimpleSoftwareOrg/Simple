#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/edge/dooradd/src/dooradd_internal.h"
#include "lib/mod/acts/catalog/acts_rules.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"

enum { ADDRESS_LEAST = 5, FIRST_SIGN = 0x21, LAST_SIGN = 0x7E };

static const char foreign_signs[] = "<>(),;:\"\\[]";

core_str_t dooradd_str(const dooradd_text *text) { return (core_str_t){text->bytes, text->size}; }

bool dooradd_kept(dooradd_text *text, core_str_t from, size_t most) {
    memset(text, 0, sizeof *text);
    if (from.len > most || from.len > sizeof text->bytes) {
        return false;
    }
    if (from.len > 0) {
        memcpy(text->bytes, from.ptr, from.len);
    }
    text->size = from.len;
    return true;
}

bool dooradd_opened(const dooradd_job *job, const personseal_label *label, core_str_t sealed, dooradd_text *text) {
    const dooradd_seals *seals = &job->setup->seals;
    personseal_room room = {.bytes = (uint8_t *)text->bytes, .capacity = sizeof text->bytes};
    memset(text, 0, sizeof *text);
    if (sealed.len == 0) {
        return true;
    }
    if (!seals->open(seals->context, label, sealed, &room) || room.length > sizeof text->bytes) {
        return false;
    }
    text->size = room.length;
    return true;
}

bool dooradd_sealed(const dooradd_job *job, personseal_label *label, core_str_t text, dooradd_text *sealed) {
    const dooradd_seals *seals = &job->setup->seals;
    personseal_room room = {.bytes = (uint8_t *)sealed->bytes, .capacity = sizeof sealed->bytes};
    memset(sealed, 0, sizeof *sealed);
    if (text.len == 0) {
        return true;
    }
    if (!seals->seal(seals->context, label, text, &room) || room.length != text.len + PERSONSEAL_ADDED_BYTES) {
        return false;
    }
    sealed->size = room.length;
    return true;
}

static bool signs_plain(core_str_t address) {
    const uint8_t *signs = (const uint8_t *)address.ptr;
    for (size_t index = 0; index < address.len; index++) {
        uint8_t sign = signs[index];
        if (sign < FIRST_SIGN || sign > LAST_SIGN || strchr(foreign_signs, sign) != NULL) {
            return false;
        }
    }
    return true;
}

static bool host_whole(core_str_t host) {
    const core_str_t at_sign = {"@", 1};
    const core_str_t dot = {".", 1};
    const core_str_t two_dots = {"..", 2};
    if (host.len == 0 || core_str_find(host, at_sign) != CORE_NPOS || core_str_find(host, dot) == CORE_NPOS) {
        return false;
    }
    return host.ptr[0] != '.' && host.ptr[host.len - 1u] != '.' && core_str_find(host, two_dots) == CORE_NPOS;
}

bool dooradd_address_whole(core_str_t address) {
    const core_str_t at_sign = {"@", 1};
    core_str_t name;
    core_str_t host;
    if (address.len < ADDRESS_LEAST || address.len > PEOPLE_ADDRESS_MOST || !signs_plain(address)) {
        return false;
    }
    return core_str_split_once(address, at_sign, &name, &host) && name.len > 0 && host_whole(host);
}

static const dooradd_mark_row *mark_with(const dooradd_marks *marks, uint16_t number) {
    for (size_t index = 0; index < marks->count; index++) {
        if (marks->rows[index].number == number) {
            return &marks->rows[index];
        }
    }
    return NULL;
}

bool dooradd_marked(dooradd_job *job, core_str_t address) {
    const dooradd_seals *seals = &job->setup->seals;
    dooradd_marks *marks = &job->memory->now.marks;
    memset(marks, 0, sizeof *marks);
    return seals->marks(seals->context, address, marks) && marks->count <= DOORADD_MARKS_MOST &&
           mark_with(marks, job->setup->owners->digest_key) != NULL && people_address_readable(dooradd_mark(job));
}

people_address dooradd_mark(const dooradd_job *job) {
    const dooradd_mark_row *row = mark_with(&job->memory->now.marks, job->setup->owners->digest_key);
    return (people_address){row->digest, row->number};
}

const people_person *dooradd_person_marked(const dooradd_job *job) {
    const dooradd_marks *marks = &job->memory->now.marks;
    const people_person *found = NULL;
    for (size_t index = 0; index < marks->count && found == NULL; index++) {
        found = people_person_at(job->setup->members, (people_address){marks->rows[index].digest, marks->rows[index].number});
    }
    return found;
}

people_lists dooradd_lists(const dooradd_setup *setup) {
    return (people_lists){.members = setup->members, .invites = setup->invites, .owners = setup->owners};
}

bool dooradd_owner_can_sign_in(const dooradd_setup *setup) {
    uint32_t count = people_held(setup->members);
    for (uint32_t index = 0; index < count; index++) {
        const people_person *row = &setup->members->rows[index];
        if (row->owner != 0u && passkeys_count_of(setup->keys, row->person) > 0u) {
            return true;
        }
    }
    return false;
}

uint32_t dooradd_next(uint32_t last, uint32_t given) {
    uint32_t highest = given > last ? given : last;
    return highest == UINT32_MAX ? 0u : highest + 1u;
}

static bool still_there(const dooradd_setup *setup, const dooradd_use_row *used) {
    uint32_t invite_id = 0;
    if (used->sort == DOORADD_USED_ACT) {
        return acts_of(setup->acts, used->number) != NULL;
    }
    return core_narrow_u32(used->number, &invite_id) && people_invite_of(setup->invites, invite_id) != NULL;
}

bool dooradd_used(const dooradd_given *given, uint8_t sort, uint64_t number) {
    for (size_t index = 0; index < given->used_count; index++) {
        if (given->used[index].sort == sort && given->used[index].number == number) {
            return true;
        }
    }
    return false;
}

void dooradd_use(dooradd_job *job, uint8_t sort, uint64_t number) {
    dooradd_given *given = &job->memory->given;
    size_t kept = 0;
    for (size_t index = 0; index < given->used_count; index++) {
        if (still_there(job->setup, &given->used[index])) {
            given->used[kept] = given->used[index];
            kept++;
        }
    }
    if (kept < sizeof given->used / sizeof given->used[0]) {
        given->used[kept] = (dooradd_use_row){.number = number, .sort = sort};
        kept++;
    }
    given->used_count = kept;
}
