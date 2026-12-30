#ifndef LIB_DS_RELCLASS_TESTS_RELCLASS_KIT_H
#define LIB_DS_RELCLASS_TESTS_RELCLASS_KIT_H

#include "lib/ds/relclass/relclass.h"

enum { RELCLASS_KIT_ROWS = 2 };

typedef struct relclass_kit {
    relclass_folder folders[RELCLASS_KIT_ROWS];
    relclass_handler handlers[RELCLASS_KIT_ROWS];
    relclass_facts facts;
} relclass_kit;

void relclass_kit_fill(relclass_kit *kit);

#endif
