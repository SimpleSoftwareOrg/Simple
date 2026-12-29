#ifndef LIB_FMT_PUSHOFFER_PUSHOFFER_H
#define LIB_FMT_PUSHOFFER_PUSHOFFER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { PUSHOFFER_COMMANDS = 16, PUSHOFFER_OPTIONS = 16, PUSHOFFER_ID_BYTES = 40, PUSHOFFER_NAME_BYTES = 255 };
enum { PUSHOFFER_OPTION_BYTES = 256, PUSHOFFER_REASON_BYTES = 200, PUSHOFFER_KEPT_BYTES = 338, PUSHOFFER_PACKET_BYTES = 65520 };
enum { PUSHOFFER_ANSWER_BYTES = 7413 };

typedef enum pushoffer_state {
    PUSHOFFER_HELLO = 0,
    PUSHOFFER_READS_COMMANDS,
    PUSHOFFER_READS_OPTIONS,
    PUSHOFFER_WHOLE,
    PUSHOFFER_BROKEN
} pushoffer_state;

typedef enum pushoffer_fault {
    PUSHOFFER_NO_FAULT = 0,
    PUSHOFFER_BAD_LENGTH,
    PUSHOFFER_BAD_VERSION,
    PUSHOFFER_BAD_COMMAND,
    PUSHOFFER_NAME_TOO_LONG,
    PUSHOFFER_NO_COMMAND,
    PUSHOFFER_MORE_AFTER_END
} pushoffer_fault;

typedef struct pushoffer_command {
    uint32_t name_length;
    char old_id[PUSHOFFER_ID_BYTES];
    char new_id[PUSHOFFER_ID_BYTES];
    char name[PUSHOFFER_NAME_BYTES];
} pushoffer_command;

typedef struct pushoffer_option {
    uint32_t length;
    char bytes[PUSHOFFER_OPTION_BYTES];
} pushoffer_option;

typedef struct pushoffer_reader {
    pushoffer_state state;
    pushoffer_fault fault;
    uint32_t head_length;
    uint32_t packet_left;
    uint32_t packet_length;
    uint32_t command_count;
    uint32_t option_count;
    bool version_seen;
    bool push_options;
    bool atomic;
    bool option_too_long;
    char kept[PUSHOFFER_KEPT_BYTES];
    pushoffer_command commands[PUSHOFFER_COMMANDS];
    pushoffer_option options[PUSHOFFER_OPTIONS];
} pushoffer_reader;

typedef enum pushoffer_word {
    PUSHOFFER_ITEM = 1,
    PUSHOFFER_PULL,
    PUSHOFFER_PUSH
} pushoffer_word;

typedef enum pushoffer_class {
    PUSHOFFER_CLASS_NOT_SAID = 0,
    PUSHOFFER_CLASS_NONE,
    PUSHOFFER_CLASS_REPAIR_LATEST,
    PUSHOFFER_CLASS_REPAIR_PRODUCTION
} pushoffer_class;

typedef enum pushoffer_refusal {
    PUSHOFFER_FINE = 0,
    PUSHOFFER_NOT_WHOLE,
    PUSHOFFER_MANY_COMMANDS,
    PUSHOFFER_DELETES,
    PUSHOFFER_OTHER_NAME,
    PUSHOFFER_BAD_WORD,
    PUSHOFFER_MANY_OPTIONS,
    PUSHOFFER_LONG_OPTION,
    PUSHOFFER_UNKNOWN_OPTION,
    PUSHOFFER_OPTION_TWICE,
    PUSHOFFER_BAD_ITEM,
    PUSHOFFER_BAD_CLASS,
    PUSHOFFER_REFUSALS
} pushoffer_refusal;

typedef struct pushoffer_offer {
    pushoffer_word word;
    pushoffer_class class;
    uint64_t number;
    uint64_t item;
    core_str_t name;
    core_str_t commit;
} pushoffer_offer;

typedef struct pushoffer_place {
    core_str_t name;
    core_str_t commit;
} pushoffer_place;

void pushoffer_start(pushoffer_reader *reader);
__attribute__((warn_unused_result)) pushoffer_state pushoffer_feed(pushoffer_reader *reader, core_str_t bytes);
__attribute__((warn_unused_result)) pushoffer_refusal pushoffer_judge(const pushoffer_reader *reader, pushoffer_offer *offer);
__attribute__((warn_unused_result)) const char *pushoffer_reason(pushoffer_refusal refusal);
__attribute__((warn_unused_result)) bool pushoffer_greet(const pushoffer_reader *reader, core_buf_t *into);
__attribute__((warn_unused_result)) bool pushoffer_take(const pushoffer_reader *reader, const pushoffer_place *place, core_buf_t *into);
__attribute__((warn_unused_result)) bool pushoffer_refuse(const pushoffer_reader *reader, core_str_t reason, core_buf_t *into);

#endif
