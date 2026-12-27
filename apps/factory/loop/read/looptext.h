#ifndef APPS_FACTORY_LOOP_READ_LOOPTEXT_H
#define APPS_FACTORY_LOOP_READ_LOOPTEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

core_str_t looptext_rest(core_str_t text, size_t from);
core_str_t looptext_head(core_str_t text, size_t bytes);
bool looptext_line(core_str_t *text, core_str_t *line);
bool looptext_has(core_str_t text, const char *word);
bool looptext_has_any(core_str_t text, const char *const *words, size_t count);
bool looptext_is_name(core_str_t text);
bool looptext_is(core_str_t text, const char *word);
bool looptext_begins(core_str_t text, const char *word);
bool looptext_take(core_str_t *text, const char *word);
bool looptext_take_number(core_str_t *text, uint64_t *number);
bool looptext_number_before(core_str_t text, size_t end, uint64_t *number);
bool looptext_letter(char byte);
bool looptext_between(char byte, char first, char last);
bool looptext_same_blind(core_str_t text, core_str_t small);
bool looptext_whole(core_str_t text);
core_str_t looptext_cut(core_str_t text, size_t characters);
core_str_t looptext_cut_bytes(core_str_t text, size_t bytes);
void looptext_put(core_buf_t *into, const char *words);
bool looptext_copy(char *into, size_t capacity, core_str_t text);
void looptext_fit(char *into, size_t capacity, core_str_t text);

#endif
