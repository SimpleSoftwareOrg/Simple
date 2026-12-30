#ifndef LIB_DS_READERS_READERS_H
#define LIB_DS_READERS_READERS_H

#include <stdbool.h>
#include <stdint.h>

enum { READERS_TASKS_MOST = 16, READERS_CRITIC_MODULES = 8, READERS_PART_MODULES = 3 };

typedef enum { READERS_UNKNOWN = 0, READERS_NO, READERS_YES } readers_word;

typedef enum {
    READERS_GUARDS_UNKNOWN = 0,
    READERS_GUARDS_UNTOUCHED,
    READERS_GUARDS_EQUAL,
    READERS_GUARDS_TIGHTER,
    READERS_GUARDS_LOOSER
} readers_guards;

typedef enum { READERS_NO_CLASS = 0, READERS_CLASS_1, READERS_CLASS_2, READERS_CLASS_3 } readers_class;

typedef enum {
    READERS_NO_ROLE = 0,
    READERS_CRITIC,
    READERS_EXAMPLES,
    READERS_PART,
    READERS_WHOLE,
    READERS_PART_AND_WHOLE,
    READERS_OWNER
} readers_role;

typedef enum { READERS_LISTED = 0, READERS_NO_AUTHOR, READERS_SPLIT } readers_rc;

typedef struct readers_who {
    uint64_t number;
    uint32_t model;
    bool person;
    bool owner;
    uint8_t reserved[2];
} readers_who;

typedef struct readers_change {
    readers_who author;
    uint32_t modules;
    uint32_t code_modules;
    readers_word behaviour;
    readers_word contract;
    readers_word expectation;
    readers_word money;
    readers_word sign_in;
    readers_word deleting;
    readers_guards guards;
} readers_change;

typedef struct readers_task {
    readers_role role;
    uint32_t first;
    uint32_t count;
    bool other_model;
    uint8_t reserved[3];
} readers_task;

typedef struct readers_answer {
    readers_rc rc;
    readers_class class;
    uint32_t wanted;
    uint32_t count;
    readers_task tasks[READERS_TASKS_MOST];
} readers_answer;

_Static_assert(sizeof(readers_answer) == 272, "an answer is 272 bytes without a gap");

__attribute__((warn_unused_result)) readers_rc readers_of_design(const readers_who *author, uint32_t modules, readers_answer *answer);
__attribute__((warn_unused_result)) readers_rc readers_of_change(const readers_change *facts, readers_answer *answer);
__attribute__((warn_unused_result)) bool readers_may_take(const readers_task *task, const readers_who *author, const readers_who *who);

#endif
