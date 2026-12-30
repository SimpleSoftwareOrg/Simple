#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/useline/src/useline_form.h"

enum { LIST_FIELDS = 7, LIST_FIRST_SIGN = 0x21, LIST_LAST_SIGN = 0x7E };
enum { LIST_SCREEN, LIST_SCREEN_NUMBER, LIST_ELEMENT, LIST_ELEMENT_NUMBER, LIST_TYPE, LIST_PRESSED, LIST_FOLDER };

static const char list_head[] = "names 1\n";
static const uint64_t fnv_start = 2166136261;
static const uint64_t fnv_times = 16777619;

uint32_t useline_number(core_str_t name) {
    uint64_t number = fnv_start;
    for (size_t index = 0; index < name.len; index++) {
        number = ((number ^ (unsigned char)name.ptr[index]) * fnv_times) & UINT32_MAX;
    }
    return number & UINT32_MAX;
}

static bool text_ok(core_str_t text, size_t most, bool digits) {
    if (text.len == 0 || text.len > most) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char sign = (unsigned char)text.ptr[index];
        if (sign < LIST_FIRST_SIGN || sign > LIST_LAST_SIGN) return false;
        if (!digits && sign >= '0' && sign <= '9') return false;
    }
    return true;
}

static bool name_ok(core_str_t name, core_str_t number) {
    uint64_t told = 0;
    if (!text_ok(name, USELINE_NAME_MOST, false)) return false;
    return useline_hex_read(number, USELINE_NUMBER_SIGNS, &told) && told == useline_number(name);
}

static bool split_line(core_str_t line, core_str_t *fields) {
    core_str_t rest = line;
    for (uint32_t index = 0; index + 1 < LIST_FIELDS; index++) {
        if (!core_str_split_once(rest, core_str_from_cstr("\t"), &fields[index], &rest)) return false;
    }
    fields[LIST_FOLDER] = rest;
    return true;
}

static bool fields_ok(const core_str_t *fields) {
    bool pressed = core_str_eq(fields[LIST_PRESSED], core_str_from_cstr("yes"));
    if (!pressed && !core_str_eq(fields[LIST_PRESSED], core_str_from_cstr("no"))) return false;
    if (!text_ok(fields[LIST_TYPE], USELINE_NAME_MOST, true) || !text_ok(fields[LIST_FOLDER], USELINE_FOLDER_MOST, true)) return false;
    return name_ok(fields[LIST_SCREEN], fields[LIST_SCREEN_NUMBER]) && name_ok(fields[LIST_ELEMENT], fields[LIST_ELEMENT_NUMBER]);
}

static int compare(const char *known, core_str_t name) {
    size_t length = strlen(known);
    int order = memcmp(known, name.ptr, length < name.len ? length : name.len);
    if (order != 0) return order;
    if (length == name.len) return 0;
    return length < name.len ? -1 : 1;
}

static useline_list_fault add_screen(useline_list *list, core_str_t name) {
    uint32_t number = useline_number(name);
    useline_screen *screen;
    for (uint32_t index = 0; index < list->screen_count; index++) {
        if (list->screens[index].number == number) return USELINE_LIST_E_TWO_NAMES;
    }
    if (list->screen_count == USELINE_SCREENS) return USELINE_LIST_E_ROOM;
    screen = &list->screens[list->screen_count];
    list->screen_count++;
    screen->number = number;
    screen->first = list->element_count;
    memcpy(screen->name, name.ptr, name.len);
    return USELINE_LIST_GOOD;
}

static useline_list_fault add_element(useline_list *list, core_str_t name) {
    useline_screen *screen = &list->screens[list->screen_count - 1];
    uint32_t number = useline_number(name);
    useline_element *element;
    if (screen->count != 0 && compare(list->elements[list->element_count - 1].name, name) >= 0) return USELINE_LIST_E_FORM;
    for (uint32_t index = screen->first; index < list->element_count; index++) {
        if (list->elements[index].number == number) return USELINE_LIST_E_TWO_NAMES;
    }
    if (list->element_count == USELINE_ELEMENTS) return USELINE_LIST_E_ROOM;
    element = &list->elements[list->element_count];
    list->element_count++;
    element->number = number;
    memcpy(element->name, name.ptr, name.len);
    screen->count++;
    return USELINE_LIST_GOOD;
}

static useline_list_fault take_line(useline_list *list, core_str_t line) {
    core_str_t fields[LIST_FIELDS];
    useline_list_fault fault = USELINE_LIST_GOOD;
    int order = -1;
    if (!split_line(line, fields) || !fields_ok(fields)) return USELINE_LIST_E_FORM;
    if (list->screen_count != 0) order = compare(list->screens[list->screen_count - 1].name, fields[LIST_SCREEN]);
    if (order > 0) return USELINE_LIST_E_FORM;
    if (order < 0) fault = add_screen(list, fields[LIST_SCREEN]);
    return fault == USELINE_LIST_GOOD ? add_element(list, fields[LIST_ELEMENT]) : fault;
}

static useline_list_answer read_lines(useline_list *list, core_str_t text) {
    useline_list_answer answer = {USELINE_LIST_E_FORM, 1};
    core_str_t line;
    core_str_t rest = {text.ptr, 0};
    if (!core_str_starts_with(text, core_str_from_cstr(list_head))) return answer;
    rest.ptr += sizeof list_head - 1;
    rest.len = text.len - (sizeof list_head - 1);
    while (rest.len != 0) {
        answer.line++;
        answer.fault = USELINE_LIST_E_FORM;
        if (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) answer.fault = take_line(list, line);
        if (answer.fault != USELINE_LIST_GOOD) return answer;
    }
    return (useline_list_answer){USELINE_LIST_GOOD, 0};
}

useline_list_answer useline_list_read(useline_list *list, core_str_t text) {
    useline_list_answer answer;
    memset(list, 0, sizeof *list);
    answer = read_lines(list, text);
    if (answer.fault != USELINE_LIST_GOOD) memset(list, 0, sizeof *list);
    return answer;
}

static const useline_screen *find_screen(const useline_list *list, int64_t number) {
    for (uint32_t index = 0; index < list->screen_count; index++) {
        if (list->screens[index].number == number) return &list->screens[index];
    }
    return NULL;
}

static const char *find_element(const useline_list *list, const useline_screen *screen, int64_t number) {
    uint32_t end = screen == NULL ? 0 : screen->first + screen->count;
    for (uint32_t index = screen == NULL ? 0 : screen->first; index < end; index++) {
        if (list->elements[index].number == number) return list->elements[index].name;
    }
    return NULL;
}

useline_names useline_look(const useline_list *list, const useline_line *line) {
    useline_names names = {.others = 0};
    const useline_screen *screen;
    const char *element;
    if (line->kind == USELINE_BEGINS || line->kind == USELINE_ENDS) return names;
    screen = find_screen(list, line->screen);
    element = find_element(list, screen, line->element);
    names.others = screen == NULL ? 1 : 0;
    names.screen = core_str_from_cstr(screen == NULL ? "other" : screen->name);
    if (line->element == USELINE_NONE) return names;
    names.others += element == NULL ? 1 : 0;
    names.element = core_str_from_cstr(element == NULL ? "other" : element);
    return names;
}
