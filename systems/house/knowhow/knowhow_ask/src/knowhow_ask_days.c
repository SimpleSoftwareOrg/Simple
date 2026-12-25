#include <stdint.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

void knowhow_ask_put_day(rows *builder, int32_t day) {
    knowhow_columns_put_day(builder, KNOWHOW_ASK_KEY_TEXT, day);
}
