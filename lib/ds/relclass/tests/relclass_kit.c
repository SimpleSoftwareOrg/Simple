#include <stdbool.h>

#include "lib/ds/relclass/tests/relclass_kit.h"

void relclass_kit_fill(relclass_kit *kit) {
    *kit = (relclass_kit){
        .folders = {{0, true}, {0, true}},
        .handlers = {{5, 5, true}, {1, 1, true}},
        .facts = {.before = {{1}},
                  .after = {{2}},
                  .folders = {kit->folders, RELCLASS_KIT_ROWS, RELCLASS_KIT_ROWS, true},
                  .handlers = {kit->handlers, RELCLASS_KIT_ROWS, RELCLASS_KIT_ROWS, true},
                  .kinds = {0, 0, true},
                  .result = RELCLASS_RESULT_MAY_GO,
                  .state = RELCLASS_STATE_NO_SWITCH},
    };
}
