#ifndef LIB_FMT_APPWIRE_TESTS_APPWIRE_KIT_H
#define LIB_FMT_APPWIRE_TESTS_APPWIRE_KIT_H

#include "lib/fmt/appwire/appwire.h"

enum { APPWIRE_KIT_EXAMPLES = 21, APPWIRE_KIT_ROOM = APPWIRE_ANSWER_BYTES + 2 };

typedef struct appwire_kit_example {
    const char *line;
    const char *word;
    const char *place;
    const char *text;
    uint64_t number;
    uint32_t user;
    uint32_t count;
    appwire_kind kind;
    appwire_side side;
    bool unchecked;
} appwire_kit_example;

extern const appwire_kit_example appwire_kit_examples[APPWIRE_KIT_EXAMPLES];

__attribute__((warn_unused_result)) appwire_line appwire_kit_record(const appwire_kit_example *example);
__attribute__((warn_unused_result)) bool appwire_kit_same(const appwire_line *left, const appwire_line *right);

#endif
