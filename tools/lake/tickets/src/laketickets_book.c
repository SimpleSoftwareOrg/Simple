#include <limits.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/lake/tickets/src/laketickets_internal.h"

int laketickets_compare_bytes(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int order = shared == 0 ? 0 : memcmp(left.ptr, right.ptr, shared);
    if (order != 0) return order;
    if (left.len < right.len) return -1;
    return left.len > right.len ? 1 : 0;
}

bool laketickets_same_lower(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    for (size_t pos = 0; pos < left.len; pos++) {
        if (core_ascii_lower(left.ptr[pos]) != core_ascii_lower(right.ptr[pos])) return false;
    }
    return true;
}

static bool is_name_sign(unsigned char byte) {
    if ((byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z')) return true;
    if (byte >= '0' && byte <= '9') return true;
    return byte == '_' || byte == '-' || byte == '.';
}

static bool valid_name(core_str_t name) {
    if (name.len == 0 || name.len > LAKETICKETS_NAME_BYTES || name.ptr == NULL) return false;
    for (size_t pos = 0; pos < name.len; pos++) {
        if (!is_name_sign((unsigned char)name.ptr[pos])) return false;
    }
    return true;
}

static bool valid_repository(core_str_t repository) {
    size_t slashes = 0;
    if (repository.len == 0 || repository.len > LAKETICKETS_REPOSITORY_BYTES || repository.ptr == NULL) return false;
    for (size_t pos = 0; pos < repository.len; pos++) {
        if (repository.ptr[pos] != '/') continue;
        if (pos == 0 || pos + 1 == repository.len) return false;
        slashes++;
    }
    return slashes == 1;
}

static bool valid_login(core_str_t login) {
    if (login.len == 0 || login.len > LAKETICKETS_LOGIN_BYTES || login.ptr == NULL) return false;
    for (size_t pos = 0; pos < login.len; pos++) {
        unsigned char byte = (unsigned char)login.ptr[pos];
        if (byte < '!' || byte > '~') return false;
    }
    return true;
}

static int compare_pair(uint32_t left_project, uint32_t left_number, uint32_t right_project, uint32_t right_number) {
    if (left_project != right_project) return left_project < right_project ? -1 : 1;
    if (left_number != right_number) return left_number < right_number ? -1 : 1;
    return 0;
}

static int compare_digest(const laketickets_row *left, const laketickets_row *right) {
    if (left->has_digest != right->has_digest) return left->has_digest ? 1 : -1;
    if (!left->has_digest) return 0;
    return memcmp(left->digest, right->digest, LAKETICKETS_DIGEST_BYTES);
}

static int compare_row(const laketickets_row *left, const laketickets_row *right) {
    int order = compare_pair(left->project, left->number, right->project, right->number);
    if (order == 0) order = compare_digest(left, right);
    if (order == 0) order = laketickets_compare_bytes((core_str_t){left->title, left->title_length}, (core_str_t){right->title, right->title_length});
    if (order == 0 && left->look != right->look) order = left->look < right->look ? -1 : 1;
    if (order == 0 && left->is_user != right->is_user) order = left->is_user ? 1 : -1;
    return order;
}

void laketickets_start(laketickets_book *book) {
    if (book == NULL) return;
    book->project_count = 0;
    book->member_count = 0;
    book->row_count = 0;
    book->closed_count = 0;
    book->tie_count = 0;
    book->seen_fields = 0;
    book->is_closed = false;
    book->code = LAKETICKETS_DONE;
}

bool laketickets_add_project(laketickets_book *book, const laketickets_project *project) {
    uint32_t place = 0;
    if (book == NULL || project == NULL || book->project_count >= LAKETICKETS_PROJECTS_MOST) return false;
    if (!valid_name(project->name) || !valid_repository(project->repository)) return false;
    for (uint32_t index = 0; index < book->project_count; index++) {
        int order = laketickets_compare_bytes(book->projects[index].name, project->name);
        if (order == 0 || laketickets_same_lower(book->projects[index].repository, project->repository)) return false;
        if (order < 0) place = index + 1;
    }
    memmove(&book->projects[place + 1], &book->projects[place], (book->project_count - place) * sizeof book->projects[0]);
    memmove(&book->counts[place + 1], &book->counts[place], (book->project_count - place) * sizeof book->counts[0]);
    book->projects[place] = *project;
    book->counts[place] = (laketickets_count){0, 0, 0};
    book->project_count++;
    return true;
}

static bool keep_member(laketickets_book *book, core_str_t entry) {
    if (entry.len == 0 || entry.ptr[0] == '#') return true;
    if (!valid_login(entry) || book->member_count >= LAKETICKETS_MEMBERS_MOST) return false;
    book->members[book->member_count++] = entry;
    return true;
}

bool laketickets_add_members(laketickets_book *book, core_str_t text, uint32_t *line) {
    core_str_t rest = text;
    uint32_t number = 0;
    if (book == NULL || (text.ptr == NULL && text.len > 0)) return false;
    while (rest.len > 0) {
        core_str_t entry;
        number++;
        if (!core_str_split_once(rest, (core_str_t){"\n", 1}, &entry, &rest)) rest = (core_str_t){NULL, 0};
        if (!keep_member(book, core_str_trim(entry))) {
            if (line != NULL) *line = number;
            return false;
        }
    }
    return true;
}

bool laketickets_is_member(const laketickets_book *book, core_str_t login) {
    for (uint32_t index = 0; index < book->member_count; index++) {
        if (laketickets_same_lower(book->members[index], login)) return true;
    }
    return false;
}

uint32_t laketickets_project_of(const laketickets_book *book, uint32_t own, core_str_t repository) {
    if (repository.len == 0) return own;
    for (uint32_t index = 0; index < book->project_count; index++) {
        if (laketickets_same_lower(book->projects[index].repository, repository)) return index;
    }
    return UINT32_MAX;
}

uint32_t laketickets_find(const laketickets_book *book, uint32_t project, uint32_t number) {
    uint32_t low = 0;
    uint32_t high = book->row_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        int order = compare_pair(book->rows[middle].project, book->rows[middle].number, project, number);
        if (order < 0) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    if (low < book->row_count && book->rows[low].project == project && book->rows[low].number == number) return low;
    return UINT32_MAX;
}

static uint32_t closed_place(const laketickets_book *book, uint32_t project, uint32_t number) {
    uint32_t low = 0;
    uint32_t high = book->closed_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        int order = compare_pair(book->closed[middle].project, book->closed[middle].number, project, number);
        if (order < 0) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return low;
}

bool laketickets_is_closed(const laketickets_book *book, uint32_t project, uint32_t number) {
    uint32_t place = closed_place(book, project, number);
    return place < book->closed_count && book->closed[place].project == project && book->closed[place].number == number;
}

laketickets_state laketickets_state_of(const laketickets_book *book, uint32_t project, uint32_t number) {
    if (project == UINT32_MAX) return LAKETICKETS_NOT_GIVEN;
    if (laketickets_find(book, project, number) != UINT32_MAX) return LAKETICKETS_OPEN;
    return laketickets_is_closed(book, project, number) ? LAKETICKETS_CLOSED : LAKETICKETS_MISSING;
}

bool laketickets_keep_closed(laketickets_book *book, uint32_t project, uint32_t number) {
    uint32_t place = closed_place(book, project, number);
    if (place < book->closed_count && book->closed[place].project == project && book->closed[place].number == number) return true;
    if (book->closed_count >= LAKETICKETS_CLOSED_MOST) return false;
    memmove(&book->closed[place + 1], &book->closed[place], (book->closed_count - place) * sizeof book->closed[0]);
    book->closed[place] = (laketickets_number){project, number};
    book->closed_count++;
    return true;
}

bool laketickets_keep_row(laketickets_book *book, const laketickets_row *row) {
    uint32_t low = 0;
    uint32_t high = book->row_count;
    if (book->row_count >= LAKETICKETS_ROWS_MOST) return false;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (compare_row(&book->rows[middle], row) < 0) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    memmove(&book->rows[low + 1], &book->rows[low], (book->row_count - low) * sizeof book->rows[0]);
    book->rows[low] = *row;
    book->row_count++;
    return true;
}
