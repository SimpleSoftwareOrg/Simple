#include <string.h>

#include "tools/lake/tickets/laketickets_sides.h"
#include "tools/lake/tickets/src/laketickets_internal.h"

static laketickets_sides_code fail_with(laketickets_sides *sides, laketickets_sides_code code) {
    if (sides->code == LAKETICKETS_SIDES_FINE) sides->code = code;
    return sides->code;
}

static bool project_in_book(const laketickets_book *book, core_str_t name, uint32_t *found) {
    for (uint32_t index = 0; index < book->project_count; index++) {
        if (core_str_eq(book->projects[index].name, name)) {
            if (found != NULL) *found = index;
            return true;
        }
    }
    return false;
}

static bool project_in_head(const laketickets_head *head, core_str_t name, uint32_t *found) {
    for (uint32_t index = 0; index < head->project_count; index++) {
        if (core_str_eq((core_str_t){head->names[index], head->lengths[index]}, name)) {
            if (found != NULL) *found = index;
            return true;
        }
    }
    return false;
}

static core_str_t tail_after_hash(core_str_t text) {
    size_t pos = text.len;
    while (pos > 0) {
        pos--;
        if (text.ptr[pos] == '#') return (core_str_t){text.ptr + pos + 1, text.len - pos - 1};
    }
    return (core_str_t){NULL, 0};
}

static bool same_outside_ref(const laketickets_book *book, core_str_t here, core_str_t there) {
    core_str_t here_tail;
    core_str_t there_tail;
    if (here.len == 0 || here.ptr[0] != '?') return false;
    here_tail = tail_after_hash(here);
    there_tail = tail_after_hash(there);
    if (here_tail.ptr == NULL || there_tail.ptr == NULL || !core_str_eq(here_tail, there_tail)) return false;
    return !project_in_book(book, (core_str_t){there.ptr, there.len - there_tail.len - 1}, NULL);
}

static bool same_ref(const laketickets_book *book, core_str_t here, core_str_t there) {
    return core_str_eq(here, there) || same_outside_ref(book, here, there);
}

static bool claim_equal_wait(const laketickets_face *there, core_str_t target, bool used[FMTISSUE_NUMBERS]) {
    for (uint32_t index = 0; index < there->wait_count; index++) {
        if (used[index] || !core_str_eq(target, there->waits[index])) continue;
        used[index] = true;
        return true;
    }
    return false;
}

static bool claim_outside_wait(const laketickets_book *book, const laketickets_face *there, core_str_t target, bool used[FMTISSUE_NUMBERS]) {
    for (uint32_t index = 0; index < there->wait_count; index++) {
        if (used[index] || !same_outside_ref(book, target, there->waits[index])) continue;
        used[index] = true;
        return true;
    }
    return false;
}

static bool same_order(const laketickets_book *book, const laketickets_face *here, const laketickets_face *there) {
    bool here_used[FMTISSUE_NUMBERS] = {0};
    bool there_used[FMTISSUE_NUMBERS] = {0};
    if (here->wait_count != there->wait_count) return false;
    for (uint32_t index = 0; index < here->wait_count; index++) {
        here_used[index] = claim_equal_wait(there, here->waits[index], there_used);
    }
    for (uint32_t index = 0; index < here->wait_count; index++) {
        if (!here_used[index] && !claim_outside_wait(book, there, here->waits[index], there_used)) return false;
    }
    return true;
}

static bool sides_same(const laketickets_book *book, const laketickets_face *here, const laketickets_face *there, laketickets_field field) {
    if (field == LAKETICKETS_FIELD_STATE) return here->is_closed == there->is_closed;
    if (field == LAKETICKETS_FIELD_TITLE) return core_str_eq(here->title, there->title);
    if (field == LAKETICKETS_FIELD_WORDS) return memcmp(here->digest, there->digest, LAKETICKETS_DIGEST_BYTES) == 0;
    if (field == LAKETICKETS_FIELD_PARENT) return same_ref(book, here->parent, there->parent);
    if (field == LAKETICKETS_FIELD_ORDER) return same_order(book, here, there);
    return here->boxes_open == there->boxes_open && here->boxes_ticked == there->boxes_ticked;
}

static laketickets_why sides_why(const laketickets_sides *sides, laketickets_field field) {
    const laketickets_item *item = &sides->item;
    if (sides_same(sides->book, &sides->here, &item->was, field)) return LAKETICKETS_CHANGED_THERE;
    return sides_same(sides->book, &item->now, &item->was, field) ? LAKETICKETS_CHANGED_HERE : LAKETICKETS_CHANGED_BOTH;
}

static bool sides_tell(laketickets_sides *sides, const laketickets_difference *difference) {
    sides->differences[difference->project]++;
    if (sides->say != NULL && !sides->say(sides->context, difference)) {
        sides->code = LAKETICKETS_SIDES_STOPPED;
        return false;
    }
    return true;
}

static bool tell_item(laketickets_sides *sides, uint32_t project, laketickets_field field, laketickets_why why) {
    laketickets_difference difference = {
        why == LAKETICKETS_ONLY_THERE || why == LAKETICKETS_NOT_READABLE ? NULL : &sides->here,
        &sides->item.now,
        sides->item.item,
        project,
        sides->item.number,
        field,
        why,
    };
    return sides_tell(sides, &difference);
}

static bool sides_compare(laketickets_sides *sides, uint32_t project, laketickets_field last) {
    for (laketickets_field field = LAKETICKETS_FIELD_STATE; field <= last; field++) {
        if (sides_same(sides->book, &sides->here, &sides->item.now, field)) continue;
        if (!tell_item(sides, project, field, sides_why(sides, field))) return false;
    }
    return true;
}

static core_str_t write_tie_name(laketickets_sides *sides, const laketickets_tie *tie) {
    size_t start = core_buf_len(&sides->text);
    if (tie->project == UINT32_MAX) {
        core_buf_put_char(&sides->text, '?');
    } else {
        core_buf_put_str(&sides->text, sides->book->projects[tie->project].name);
    }
    core_buf_put_char(&sides->text, '#');
    core_buf_put_u64(&sides->text, tie->number);
    return (core_str_t){sides->text_bytes + start, core_buf_len(&sides->text) - start};
}

static bool build_row_face(laketickets_sides *sides, const laketickets_row *row) {
    laketickets_face *face = &sides->here;
    memset(face, 0, sizeof *face);
    if (!core_buf_init(&sides->text, sides->text_bytes, sizeof sides->text_bytes)) return false;
    face->title = (core_str_t){row->title, row->title_length};
    face->boxes_open = row->boxes_open;
    face->boxes_ticked = row->boxes_ticked;
    memcpy(face->digest, row->digest, LAKETICKETS_DIGEST_BYTES);
    if (row->has_parent) face->parent = write_tie_name(sides, &row->parent);
    for (uint32_t index = 0; index < row->tie_count && face->wait_count < FMTISSUE_NUMBERS; index++) {
        const laketickets_tie *tie = &sides->book->ties[row->first_tie + index];
        if (!tie->is_child) face->waits[face->wait_count++] = write_tie_name(sides, tie);
    }
    return !core_buf_overflow(&sides->text);
}

static bool is_after_last(const laketickets_sides *sides, uint32_t project, uint64_t key_number) {
    if (project != sides->last_project) return project > sides->last_project;
    if (sides->item.number != 0) return key_number > sides->last_number;
    if (key_number != sides->last_number) return key_number > sides->last_number;
    return sides->item.item > sides->last_item;
}

static bool check_order(laketickets_sides *sides, uint32_t project) {
    uint64_t key_number = sides->item.number == 0 ? (uint64_t)UINT32_MAX + 1 : sides->item.number;
    if (!is_after_last(sides, project, key_number)) return false;
    sides->last_project = project;
    sides->last_number = key_number;
    sides->last_item = sides->item.item;
    return true;
}

static bool is_unreadable_row(const laketickets_row *row) {
    return (row->look & (LAKETICKETS_UNREADABLE | LAKETICKETS_TWICE)) != 0 || !row->has_digest;
}

static laketickets_sides_code compare_found_row(laketickets_sides *sides, uint32_t project, uint32_t row_index) {
    const laketickets_row *row = &sides->book->rows[row_index];
    laketickets_field last;
    sides->seen[row_index] = true;
    if (is_unreadable_row(row)) {
        return tell_item(sides, project, LAKETICKETS_FIELD_TICKET, LAKETICKETS_NOT_READABLE) ? LAKETICKETS_SIDES_FINE : sides->code;
    }
    if (!build_row_face(sides, row)) return fail_with(sides, LAKETICKETS_SIDES_BROKEN);
    last = (row->look & LAKETICKETS_TOO_LONG) != 0 ? LAKETICKETS_FIELD_WORDS : LAKETICKETS_FIELD_BOXES;
    return sides_compare(sides, project, last) ? LAKETICKETS_SIDES_FINE : sides->code;
}

void laketickets_sides_start(laketickets_sides *sides, const laketickets_book *book, uint64_t now) {
    if (sides == NULL) return;
    sides->book = book;
    sides->say = NULL;
    sides->context = NULL;
    sides->now = now;
    sides->heads[0].project_count = 0;
    sides->heads[1].project_count = 0;
    memset(sides->seen, 0, sizeof sides->seen);
    memset(sides->compared, 0, sizeof sides->compared);
    memset(sides->differences, 0, sizeof sides->differences);
    sides->last_number = 0;
    sides->last_item = 0;
    sides->last_project = 0;
    sides->code = LAKETICKETS_SIDES_FINE;
}

static laketickets_sides_code check_head_projects(laketickets_sides *sides, laketickets_side side) {
    for (uint32_t index = 0; index < sides->book->project_count; index++) {
        uint32_t slot = 0;
        if (!project_in_head(&sides->heads[side], sides->book->projects[index].name, &slot)) {
            return fail_with(sides, LAKETICKETS_SIDES_MISSING);
        }
        if (side == LAKETICKETS_HERE && sides->book->counts[index].listed < sides->heads[side].said[slot]) {
            return fail_with(sides, LAKETICKETS_SIDES_CUT);
        }
    }
    return LAKETICKETS_SIDES_FINE;
}

laketickets_sides_code laketickets_sides_head(laketickets_sides *sides, laketickets_side side, core_str_t line) {
    laketickets_sides_code code;
    if (sides == NULL || sides->book == NULL) return LAKETICKETS_SIDES_BROKEN;
    if (sides->code != LAKETICKETS_SIDES_FINE) return sides->code;
    if (side != LAKETICKETS_HERE && side != LAKETICKETS_THERE) return fail_with(sides, LAKETICKETS_SIDES_BROKEN);
    code = laketickets_head_read(&sides->heads[side], line, sides->now);
    if (code != LAKETICKETS_SIDES_FINE) return fail_with(sides, code);
    return check_head_projects(sides, side);
}

static laketickets_sides_code compare_item(laketickets_sides *sides, uint32_t project) {
    uint32_t row_index;
    sides->compared[project]++;
    if (sides->item.number == 0) {
        return tell_item(sides, project, LAKETICKETS_FIELD_TICKET, LAKETICKETS_ONLY_THERE) ? LAKETICKETS_SIDES_FINE : sides->code;
    }
    row_index = laketickets_find(sides->book, project, sides->item.number);
    if (row_index != UINT32_MAX) return compare_found_row(sides, project, row_index);
    if (laketickets_is_closed(sides->book, project, sides->item.number)) {
        memset(&sides->here, 0, sizeof sides->here);
        sides->here.is_closed = true;
        return sides_compare(sides, project, LAKETICKETS_FIELD_STATE) ? LAKETICKETS_SIDES_FINE : sides->code;
    }
    return tell_item(sides, project, LAKETICKETS_FIELD_TICKET, LAKETICKETS_ONLY_THERE) ? LAKETICKETS_SIDES_FINE : sides->code;
}

laketickets_sides_code laketickets_sides_item(laketickets_sides *sides, core_str_t line) {
    uint32_t project = 0;
    if (sides == NULL || sides->book == NULL) return LAKETICKETS_SIDES_BROKEN;
    if (sides->code != LAKETICKETS_SIDES_FINE) return sides->code;
    if (!laketickets_item_read(&sides->item, line)) return fail_with(sides, LAKETICKETS_SIDES_BROKEN);
    if (laketickets_head_take(&sides->heads[LAKETICKETS_THERE], sides->item.project) != LAKETICKETS_SIDES_FINE) {
        return fail_with(sides, LAKETICKETS_SIDES_BROKEN);
    }
    if (!project_in_book(sides->book, sides->item.project, &project)) return LAKETICKETS_SIDES_FINE;
    if (!check_order(sides, project)) return fail_with(sides, LAKETICKETS_SIDES_BROKEN);
    return compare_item(sides, project);
}

static laketickets_sides_code check_there_counts(laketickets_sides *sides) {
    for (uint32_t index = 0; index < sides->book->project_count; index++) {
        uint32_t slot = 0;
        if (!project_in_head(&sides->heads[LAKETICKETS_THERE], sides->book->projects[index].name, &slot)) {
            return fail_with(sides, LAKETICKETS_SIDES_MISSING);
        }
        if (sides->heads[LAKETICKETS_THERE].taken[slot] < sides->heads[LAKETICKETS_THERE].said[slot]) {
            return fail_with(sides, LAKETICKETS_SIDES_CUT);
        }
    }
    return LAKETICKETS_SIDES_FINE;
}

laketickets_sides_code laketickets_sides_finish(laketickets_sides *sides) {
    laketickets_sides_code code;
    if (sides == NULL || sides->book == NULL) return LAKETICKETS_SIDES_BROKEN;
    if (sides->code != LAKETICKETS_SIDES_FINE) return sides->code;
    code = check_there_counts(sides);
    if (code != LAKETICKETS_SIDES_FINE) return code;
    for (uint32_t index = 0; index < sides->book->row_count; index++) {
        const laketickets_row *row = &sides->book->rows[index];
        laketickets_difference difference = {NULL, NULL, 0, row->project, row->number, LAKETICKETS_FIELD_TICKET, LAKETICKETS_ONLY_HERE};
        if (sides->seen[index]) continue;
        sides->compared[row->project]++;
        if (is_unreadable_row(row)) difference.why = LAKETICKETS_NOT_READABLE;
        if (!sides_tell(sides, &difference)) return sides->code;
    }
    return LAKETICKETS_SIDES_FINE;
}

uint32_t laketickets_sides_differences(const laketickets_sides *sides) {
    uint32_t total = 0;
    if (sides == NULL || sides->book == NULL) return 0;
    for (uint32_t index = 0; index < sides->book->project_count; index++) total += sides->differences[index];
    return total;
}

int laketickets_sides_exit(laketickets_sides_code code, uint32_t differences) {
    if (code == LAKETICKETS_SIDES_STOPPED) return 6;
    if (code != LAKETICKETS_SIDES_FINE) return 2;
    return differences == 0 ? 0 : 1;
}
