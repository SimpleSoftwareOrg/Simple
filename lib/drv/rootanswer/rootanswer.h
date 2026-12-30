#ifndef LIB_DRV_ROOTANSWER_ROOTANSWER_H
#define LIB_DRV_ROOTANSWER_ROOTANSWER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { ROOTANSWER_HEX_BYTES = 64, ROOTANSWER_SENTENCE_BYTES = 256, ROOTANSWER_TEXT_BYTES = 512 };

typedef enum { ROOTANSWER_NONE = 0, ROOTANSWER_TRYING, ROOTANSWER_SERVING, ROOTANSWER_KEPT, ROOTANSWER_REFUSED } rootanswer_state;

typedef struct rootanswer {
    uint64_t number;
    uint64_t tries;
    rootanswer_state state;
    char running[ROOTANSWER_HEX_BYTES + 1];
    char sentence[ROOTANSWER_SENTENCE_BYTES];
} rootanswer;

__attribute__((warn_unused_result)) bool rootanswer_read(core_str_t text, rootanswer *answer);
void rootanswer_write(const rootanswer *answer, core_buf_t *into);
void rootanswer_say(rootanswer *answer, const char *sentence);

#endif
