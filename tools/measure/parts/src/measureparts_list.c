#include <string.h>

#include "tools/measure/parts/src/measureparts_internal.h"

enum { FIRST_SIGN = 0x21, LAST_SIGN = 0x7E };

static const uint64_t fnv_start = 2166136261u;
static const uint64_t fnv_times = 16777619u;

uint32_t measureparts_number(core_str_t name) {
    uint64_t number = fnv_start;
    for (size_t index = 0; index < name.len; index++) {
        number = ((number ^ (unsigned char)name.ptr[index]) * fnv_times) & UINT32_MAX;
    }
    return number & UINT32_MAX;
}

void measureparts_begin(measureparts_list *list) {
    memset(list, 0, sizeof *list);
}

static measureparts_why sign_why(char sign, bool digits) {
    if (sign < FIRST_SIGN || sign > LAST_SIGN) return MEASUREPARTS_SIGN;
    return !digits && sign >= '0' && sign <= '9' ? MEASUREPARTS_DIGIT : MEASUREPARTS_FINE;
}

static measureparts_why name_why(core_str_t name, bool digits) {
    if (name.len == 0) return MEASUREPARTS_EMPTY;
    if (name.len > MEASUREPARTS_NAME_MOST) return MEASUREPARTS_TOO_LONG;
    for (size_t index = 0; index < name.len; index++) {
        measureparts_why why = sign_why(name.ptr[index], digits);
        if (why != MEASUREPARTS_FINE) return why;
    }
    return MEASUREPARTS_FINE;
}

static measureparts_why sight_why(const measureparts_sight *sight) {
    measureparts_why why = name_why(sight->screen, false);
    if (why == MEASUREPARTS_FINE) why = name_why(sight->element, false);
    if (why == MEASUREPARTS_FINE && name_why(sight->type, true) != MEASUREPARTS_FINE) why = MEASUREPARTS_BAD_TYPE;
    return why;
}

static bool part_ok(core_str_t part) {
    return part.len != 0 && !core_str_eq(part, core_str_from_cstr(".")) && !core_str_eq(part, core_str_from_cstr(".."));
}

bool measureparts_folder_ok(core_str_t folder) {
    core_str_t part = folder;
    core_str_t rest = folder;
    if (folder.len > MEASUREPARTS_FOLDER_MOST) return false;
    for (size_t index = 0; index < folder.len; index++) {
        if (sign_why(folder.ptr[index], true) != MEASUREPARTS_FINE) return false;
    }
    while (core_str_split_once(rest, core_str_from_cstr("/"), &part, &rest)) {
        if (!part_ok(part)) return false;
    }
    return part_ok(part);
}

static void keep(char *place, core_str_t text) {
    memset(place, 0, MEASUREPARTS_NAME_MOST + 1);
    for (size_t index = 0; index < text.len && index < MEASUREPARTS_NAME_MOST; index++) {
        bool shown = sign_why(text.ptr[index], true) == MEASUREPARTS_FINE;
        place[index] = shown ? text.ptr[index] : '?';
    }
}

static void refuse(measureparts_list *list, const measureparts_sight *sight, measureparts_why why, core_str_t other) {
    measureparts_refusal refusal = {.why = why};
    keep(refusal.screen, sight->screen);
    keep(refusal.element, sight->element);
    keep(refusal.other, other);
    for (uint32_t index = 0; index < list->refusal_count; index++) {
        if (memcmp(&list->refusals[index], &refusal, sizeof refusal) == 0) return;
    }
    if (list->refusal_count == MEASUREPARTS_REFUSALS) list->more_refusals = true;
    if (list->refusal_count < MEASUREPARTS_REFUSALS) list->refusals[list->refusal_count++] = refusal;
}

static measureparts_fault add_screen(measureparts_list *list, const measureparts_sight *sight) {
    measureparts_screen *screen = &list->screens[list->screen_count];
    if (list->screen_count == MEASUREPARTS_SCREENS) return MEASUREPARTS_E_ROOM;
    screen->number = measureparts_number(sight->screen);
    memcpy(screen->name, sight->screen.ptr, sight->screen.len);
    memcpy(screen->folder, sight->folder.ptr, sight->folder.len);
    for (uint32_t index = 0; index < list->screen_count; index++) {
        if (list->screens[index].number != screen->number) continue;
        refuse(list, sight, MEASUREPARTS_SCREENS_CLASH, core_str_from_cstr(list->screens[index].name));
    }
    list->screen_count++;
    return MEASUREPARTS_GOOD;
}

static measureparts_fault find_screen(measureparts_list *list, const measureparts_sight *sight, uint32_t *place) {
    for (*place = 0; *place < list->screen_count; ++*place) {
        core_str_t folder = core_str_from_cstr(list->screens[*place].folder);
        if (!core_str_eq(core_str_from_cstr(list->screens[*place].name), sight->screen)) continue;
        if (!core_str_eq(folder, sight->folder)) refuse(list, sight, MEASUREPARTS_TWO_FOLDERS, folder);
        return MEASUREPARTS_GOOD;
    }
    return add_screen(list, sight);
}

static int compare_names(const char *left_screen, const char *left, const char *right_screen, const char *right) {
    int order = strcmp(left_screen, right_screen);
    return order != 0 ? order : strcmp(left, right);
}

int measureparts_compare(const measureparts_list *left, uint32_t left_place, const measureparts_list *right, uint32_t right_place) {
    const measureparts_row *one = &left->rows[left->order[left_place]];
    const measureparts_row *two = &right->rows[right->order[right_place]];
    return compare_names(left->screens[one->screen].name, one->name, right->screens[two->screen].name, two->name);
}

static uint32_t find_place(const measureparts_list *list, const measureparts_row *wanted) {
    uint32_t low = 0;
    uint32_t high = list->row_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        const measureparts_row *row = &list->rows[list->order[middle]];
        const char *screen = list->screens[row->screen].name;
        if (compare_names(screen, row->name, list->screens[wanted->screen].name, wanted->name) < 0) low = middle + 1;
        else high = middle;
    }
    return low;
}

static measureparts_fault add_row(measureparts_list *list, const measureparts_sight *sight, uint32_t place) {
    const measureparts_row *row = &list->rows[list->row_count];
    for (uint32_t index = 0; index < list->row_count; index++) {
        const measureparts_row *known = &list->rows[index];
        if (known->screen != row->screen || known->number != row->number) continue;
        refuse(list, sight, MEASUREPARTS_ELEMENTS_CLASH, core_str_from_cstr(known->name));
    }
    memmove(&list->order[place + 1], &list->order[place], (list->row_count - place) * sizeof list->order[0]);
    list->order[place] = list->row_count & UINT16_MAX;
    list->row_count++;
    return MEASUREPARTS_GOOD;
}

static measureparts_fault take_row(measureparts_list *list, const measureparts_sight *sight, const measureparts_row *wanted) {
    uint32_t place = find_place(list, wanted);
    measureparts_row *known = place < list->row_count ? &list->rows[list->order[place]] : NULL;
    if (known != NULL && known->screen == wanted->screen && strcmp(known->name, wanted->name) == 0) {
        if (strcmp(known->type, wanted->type) != 0) refuse(list, sight, MEASUREPARTS_TWO_TYPES, core_str_from_cstr(known->type));
        known->pressed = known->pressed || wanted->pressed;
        return MEASUREPARTS_GOOD;
    }
    if (list->row_count == MEASUREPARTS_ELEMENTS) return MEASUREPARTS_E_ROOM;
    list->rows[list->row_count] = *wanted;
    return add_row(list, sight, place);
}

measureparts_fault measureparts_take(measureparts_list *list, const measureparts_sight *sight) {
    measureparts_row row = {.number = measureparts_number(sight->element), .pressed = sight->pressed};
    measureparts_why why = sight_why(sight);
    measureparts_fault fault = MEASUREPARTS_GOOD;
    if (why != MEASUREPARTS_FINE) {
        refuse(list, sight, why, (core_str_t){0});
        return MEASUREPARTS_GOOD;
    }
    fault = find_screen(list, sight, &row.screen);
    if (fault != MEASUREPARTS_GOOD) return fault;
    keep(row.name, sight->element);
    keep(row.type, sight->type);
    return take_row(list, sight, &row);
}
