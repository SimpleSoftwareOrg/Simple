#ifndef LIB_VIEW_MAY_MAY_H
#define LIB_VIEW_MAY_MAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { MAY_SEE = 1, MAY_CHANGE = 2 };
enum { MAY_BASIC = 1, MAY_OWN = 2, MAY_OWNER = 3, MAY_AREA = 4 };
enum { MAY_ALL = 1, MAY_ANY = 2 };
enum { MAY_DOOR_CLAUDE = 1, MAY_DOOR_PAGE = 2 };
enum { MAY_DOOR_ANY = 0, MAY_DOOR_PAGE_ONLY = 1, MAY_DOOR_HELD = 2 };
enum { MAY_CALLER_VIEWER = 200 };
enum { MAY_IS_OWNER = 1, MAY_IS_ACTIVE = 2 };
enum { MAY_TERMS = 3, MAY_RIGHTS_MAX = 16, MAY_PEOPLE_MAX = 128, MAY_AREAS_MAX = 16, MAY_RIGHT_BYTES = 16 };

static const int64_t MAY_UNTIL_MOST_S = 4102444799;

typedef struct may_right {
    uint16_t area;
    uint8_t level;
    uint8_t reserved;
    uint32_t reserved_end;
    int64_t until_s;
} may_right;

typedef struct may_person {
    uint32_t person;
    uint8_t flags;
    uint8_t count;
    uint16_t reserved;
    may_right rights[MAY_RIGHTS_MAX];
} may_person;

typedef struct may_records {
    const unsigned char *bytes;
    uint32_t length;
    uint32_t reserved;
} may_records;

typedef struct may_people {
    uint32_t ignored;
    uint32_t reserved;
    may_person people[MAY_PEOPLE_MAX];
} may_people;

typedef struct may_term {
    uint16_t area;
    uint8_t level;
    uint8_t reserved;
} may_term;

typedef struct may_need {
    const char *action;
    uint8_t kind;
    uint8_t rule;
    uint8_t writes;
    uint8_t door;
    may_term term[MAY_TERMS];
} may_need;

typedef struct may_argument_row {
    const char *action;
    const char *argument;
    may_term term;
    uint32_t reserved;
} may_argument_row;

typedef struct may_area {
    uint16_t number;
    uint8_t armed;
    uint8_t reserved[5];
    const char *name;
    const char *says;
    const char *no_see;
    const char *no_change;
} may_area;

typedef struct may_areas {
    const may_area *rows;
    size_t count;
} may_areas;

typedef struct may_needs {
    const may_need *const *parts;
    const size_t *part_counts;
    size_t part_count;
    const may_areas *areas;
    const may_argument_row *arguments;
    size_t argument_count;
    const char *const *viewer;
    size_t viewer_count;
} may_needs;

typedef struct may_asking {
    const may_person *person;
    int64_t now_s;
    uint8_t caller;
    uint8_t door;
    uint8_t reserved[6];
} may_asking;

typedef struct may_verdict {
    const char *text;
    bool allowed;
    bool hold;
    uint8_t reserved[6];
} may_verdict;

_Static_assert(sizeof(may_right) == MAY_RIGHT_BYTES, "may_right is 16 bytes");
_Static_assert(offsetof(may_right, until_s) == 8, "may_right.until_s is at 8");
_Static_assert(sizeof(may_person) == 264, "may_person is 264 bytes");
_Static_assert(offsetof(may_person, rights) == 8, "may_person.rights is at 8");
_Static_assert(sizeof(may_people) == 33800, "may_people is 33800 bytes");

__attribute__((warn_unused_result)) may_verdict may_decide(const may_needs *needs, const may_asking *asking, core_str_t action);
__attribute__((warn_unused_result)) bool may_argument(const may_needs *needs, const may_asking *asking, core_str_t action, core_str_t argument);
__attribute__((warn_unused_result)) bool may_holds(const may_areas *areas, const may_asking *asking, uint16_t area, uint8_t level);

__attribute__((warn_unused_result)) const may_need *may_need_of(const may_needs *needs, core_str_t action);
__attribute__((warn_unused_result)) const may_area *may_area_of(const may_areas *areas, uint16_t number);
__attribute__((warn_unused_result)) const may_area *may_area_named(const may_areas *areas, core_str_t name);

__attribute__((warn_unused_result)) bool may_person_read(const may_areas *areas, const may_person *head, may_records records, may_person *person);
__attribute__((warn_unused_result)) uint32_t may_person_write(const may_areas *areas, const may_person *person, unsigned char *records, uint32_t capacity);
__attribute__((warn_unused_result)) bool may_people_put(const may_areas *areas, may_people *people, const may_person *person);
__attribute__((warn_unused_result)) const may_person *may_people_find(const may_people *people, uint32_t person);

__attribute__((warn_unused_result)) bool may_needs_sound(const may_needs *needs, const char **problem);

#endif
