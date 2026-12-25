#ifndef LIB_DS_GOODLINE_TESTS_GOODLINE_KIT_H
#define LIB_DS_GOODLINE_TESTS_GOODLINE_KIT_H

#include <stdint.h>

#include "lib/ds/goodline/goodline.h"

enum { GOODLINE_KIT_TIME = 5000, GOODLINE_KIT_CHECK = 700, GOODLINE_KIT_OTHER = 701 };

goodline_rc goodline_kit_land(goodline *line, uint32_t landing, uint32_t time_s);
void goodline_kit_land_to(goodline *line, uint32_t landing);
goodline_rc goodline_kit_start(goodline *line, uint32_t landing);
goodline_rc goodline_kit_end(goodline *line, uint32_t landing, const goodline_red *reds, uint32_t count);
goodline_rc goodline_kit_lost(goodline *line, uint32_t landing);
goodline_rc goodline_kit_green(goodline *line, uint32_t landing);
goodline_rc goodline_kit_red(goodline *line, uint32_t landing, uint32_t check);
goodline_rc goodline_kit_owed(goodline *line, uint32_t landing, uint32_t check);
goodline_rc goodline_kit_mark(goodline *line, uint32_t check, uint32_t landing);
goodline_rc goodline_kit_gone(goodline *line, uint32_t check, uint32_t landing);
goodline_rc goodline_kit_clear(goodline *line, uint32_t check, uint32_t landing);
goodline_rc goodline_kit_since(goodline *line, uint32_t check, uint32_t landing, uint32_t since);
goodline_rc goodline_kit_withdraw(goodline *line, uint32_t landing);
goodline_rc goodline_kit_outside(goodline *line, uint32_t number);
goodline_rc goodline_kit_good(goodline *line, uint32_t number, uint8_t sign);
goodline_mark goodline_kit_of(const goodline *line, uint32_t check);

#endif
