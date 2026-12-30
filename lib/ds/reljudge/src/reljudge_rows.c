#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/reljudge/reljudge.h"
#include "lib/ds/reljudge/src/reljudge_internal.h"

static uint32_t rows_in(const reljudge_book *book) {
    return book->row_count < RELJUDGE_ROWS ? book->row_count : RELJUDGE_ROWS;
}

uint64_t reljudge_rows_with(const reljudge_book *book, reljudge_rule rule, uint16_t kind) {
    uint64_t found = 0;
    for (uint32_t index = 0; index < rows_in(book); index++) {
        if (book->rows[index].rule == rule && book->rows[index].kind == kind) found |= (uint64_t)1 << index;
    }
    return found;
}

reljudge_sort reljudge_spot_sort(const reljudge_spot *spot) {
    bool tail = spot->kind->tail == RELJUDGE_TEXT_TAIL && spot->field == spot->kind->fixed_fields;
    return tail ? RELJUDGE_TEXT : spot->kind->fields[spot->field].sort;
}

static bool number_of(const unsigned char *bytes, const reljudge_field *field, reljudge_wide *number) {
    if (!reljudge_is_number(field->sort)) return false;
    *number = reljudge_number(reljudge_bits(bytes, field), field->sort);
    return true;
}

static bool in_question(const reljudge_work *work, const reljudge_place *place, reljudge_wide *number) {
    const reljudge_record *question = &work->step->question;
    const reljudge_kind *kind = reljudge_kind_of(work->book, place->question);
    if (question->kind != place->question || kind == NULL) return false;
    if (place->field >= kind->fixed_fields || !reljudge_record_fits(kind, question)) return false;
    return number_of(question->bytes, &kind->fields[place->field], number);
}

static bool in_record(const reljudge_spot *spot, uint32_t field, reljudge_wide *number) {
    const reljudge_kind *kind = spot->kind;
    bool of_item = field >= kind->fixed_fields;
    bool from_item = kind->tail == RELJUDGE_LIST_TAIL && spot->field >= kind->fixed_fields;
    uint32_t items = from_item ? kind->item_fields : 0;
    if (of_item && field - kind->fixed_fields >= items) return false;
    return number_of(spot->before->bytes + (of_item ? spot->item_start : 0), &kind->fields[field], number);
}

static bool read_place(const reljudge_work *work, const reljudge_spot *spot, const reljudge_place *place,
                       reljudge_wide *number) {
    return place->in_question ? in_question(work, place, number) : in_record(spot, place->field, number);
}

static bool conditions_hold(const reljudge_work *work, const reljudge_spot *spot, const reljudge_row *row) {
    if (row->conditions > RELJUDGE_CONDITIONS) return false;
    for (uint32_t index = 0; index < row->conditions; index++) {
        reljudge_wide number = 0;
        if (!read_place(work, spot, &row->where[index].place, &number)) return false;
        if (number != row->where[index].equals) return false;
    }
    return true;
}

static bool names_spot(const reljudge_row *row, const reljudge_spot *spot, reljudge_sort sort) {
    uint32_t field = sort == RELJUDGE_PART ? spot->kind->fixed_fields : spot->field;
    bool for_text = sort == RELJUDGE_TEXT || (sort == RELJUDGE_PART && spot->kind->tail == RELJUDGE_TEXT_TAIL);
    if (row->rule != RELJUDGE_CHANGE || row->kind != spot->kind->kind || row->field != field) return false;
    return row->range == RELJUDGE_ANY ? for_text : reljudge_is_number(sort) && row->low <= row->high;
}

static bool in_share(const reljudge_row *row, reljudge_wide base, reljudge_wide difference) {
    reljudge_wide least = row->low * (base < 0 ? -base : base) / RELJUDGE_WHOLE - 1;
    reljudge_wide most = row->high * (base < 0 ? -base : base) / RELJUDGE_WHOLE + 1;
    reljudge_wide along = base < 0 ? -difference : difference;
    return along >= least && along <= most;
}

static bool allows(const reljudge_row *row, reljudge_wide base, reljudge_wide difference) {
    if (row->range == RELJUDGE_ANY) return true;
    if (row->range == RELJUDGE_SHARE) return in_share(row, base, difference);
    return difference >= row->low && difference <= row->high;
}

reljudge_room reljudge_room_for(const reljudge_work *work, const reljudge_spot *spot, reljudge_wide difference) {
    reljudge_sort sort = reljudge_spot_sort(spot);
    reljudge_room room = {0};
    for (uint32_t index = 0; index < rows_in(work->book); index++) {
        const reljudge_row *row = &work->book->rows[index];
        uint64_t mark = (uint64_t)1 << index;
        reljudge_wide base = 0;
        if (!names_spot(row, spot, sort) || !conditions_hold(work, spot, row)) continue;
        if (row->range == RELJUDGE_SHARE && !read_place(work, spot, &row->base, &base)) continue;
        room.applied |= mark;
        room.allowed |= allows(row, base, difference) ? mark : 0;
        room.may_stay = room.may_stay || allows(row, base, 0);
    }
    return room;
}
