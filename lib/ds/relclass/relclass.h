#ifndef LIB_DS_RELCLASS_RELCLASS_H
#define LIB_DS_RELCLASS_RELCLASS_H

#include <stdbool.h>
#include <stdint.h>

enum { RELCLASS_DIGEST_BYTES = 32, RELCLASS_MARKS_ALL = 31 };

typedef enum { RELCLASS_A = 1, RELCLASS_B, RELCLASS_C, RELCLASS_D } relclass_letter;

typedef enum {
    RELCLASS_SIGN_IN = 1,
    RELCLASS_RIGHTS = 2,
    RELCLASS_PAYMENT = 4,
    RELCLASS_OUTSIDE = 8,
    RELCLASS_FOREIGN = 16,
    RELCLASS_FOLDERS_NOT_KNOWN = 32,
    RELCLASS_KIND_UNREAD = 64,
    RELCLASS_KINDS_NOT_KNOWN = 128,
    RELCLASS_PROGRAM_NOT_KNOWN = 256,
    RELCLASS_HANDLERS_NOT_KNOWN = 512,
    RELCLASS_CHECK_NOT_KNOWN = 1024,
    RELCLASS_CHECK_SAYS_NO = 2048,
    RELCLASS_ANSWERS_CHANGE = 4096,
    RELCLASS_KIND_NEW = 8192,
    RELCLASS_NO_HANDLER = 16384,
    RELCLASS_NEVER_RAN = 32768,
    RELCLASS_CHECK_NOT_PROVEN = 65536,
    RELCLASS_SWITCH_NOT_KNOWN = 131072,
    RELCLASS_SWITCH_NOT_PROVEN = 262144,
    RELCLASS_SWITCH_CLOSED = 524288,
    RELCLASS_SAME_PROGRAM = 1048576,
    RELCLASS_ALL_EQUAL = 2097152,
    RELCLASS_NO_WAY_BACK = 4194304
} relclass_reason;

typedef enum {
    RELCLASS_RESULT_NONE = 0,
    RELCLASS_RESULT_MAY_GO,
    RELCLASS_RESULT_NOT_PROVEN,
    RELCLASS_RESULT_MAY_NOT_GO,
    RELCLASS_RESULT_NO_WAY_BACK
} relclass_result;

typedef enum {
    RELCLASS_STATE_NOT_KNOWN = 0,
    RELCLASS_STATE_NO_SWITCH,
    RELCLASS_STATE_CLOSED,
    RELCLASS_STATE_PROVEN
} relclass_state;

typedef struct relclass_digest {
    uint8_t bytes[RELCLASS_DIGEST_BYTES];
} relclass_digest;

typedef struct relclass_folder {
    uint32_t marks;
    bool known;
} relclass_folder;

typedef struct relclass_folders {
    const relclass_folder *rows;
    uint32_t count;
    uint32_t changed;
    bool known;
} relclass_folders;

typedef struct relclass_handler {
    uint64_t ran;
    uint64_t same;
    bool known;
} relclass_handler;

typedef struct relclass_handlers {
    const relclass_handler *rows;
    uint32_t count;
    uint32_t changed;
    bool known;
} relclass_handlers;

typedef struct relclass_kinds {
    uint32_t written;
    uint32_t unread;
    bool known;
} relclass_kinds;

typedef struct relclass_facts {
    relclass_digest before;
    relclass_digest after;
    relclass_folders folders;
    relclass_handlers handlers;
    relclass_kinds kinds;
    relclass_result result;
    relclass_state state;
} relclass_facts;

typedef struct relclass_answer {
    relclass_letter letter;
    uint32_t reasons;
    bool decides;
} relclass_answer;

__attribute__((warn_unused_result)) relclass_answer relclass_judge(const relclass_facts *facts);

#endif
