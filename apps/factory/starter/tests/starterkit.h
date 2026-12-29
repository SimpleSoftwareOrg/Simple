#ifndef APPS_FACTORY_STARTER_TESTS_STARTERKIT_H
#define APPS_FACTORY_STARTER_TESTS_STARTERKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/starter/starter.h"

enum { STARTERKIT_TEXT = 4096, STARTERKIT_LONG_MS = 60000 };

typedef struct starterkit {
    starter machine;
    starter other;
    starter_setup setup;
    char folder[STARTER_FOLDER];
    char *words[2];
    starter_note noted;
    char text[STARTERKIT_TEXT];
} starterkit;

extern starterkit starterkit_bench;

__attribute__((warn_unused_result)) bool starterkit_begin(starterkit *kit);
void starterkit_end(starterkit *kit);
__attribute__((warn_unused_result)) bool starterkit_write(const starterkit *kit, const char *name, const char *text);
__attribute__((warn_unused_result)) const char *starterkit_read(starterkit *kit, const char *name);
__attribute__((warn_unused_result)) uint32_t starterkit_count(starterkit *kit, const char *name, const char *word);

__attribute__((warn_unused_result)) bool starterkit_put(const starterkit *kit, const char *shelf, const char *script, verbook_digest *digest);
__attribute__((warn_unused_result)) bool starterkit_take(starterkit *kit, const char *script);
__attribute__((warn_unused_result)) bool starterkit_order(starterkit *kit, const char *order);
__attribute__((warn_unused_result)) bool starterkit_good(starterkit *kit, const char *name);
__attribute__((warn_unused_result)) bool starterkit_bad(starterkit *kit, const char *name);

__attribute__((warn_unused_result)) bool starterkit_open(starterkit *kit);
__attribute__((warn_unused_result)) bool starterkit_ready(starterkit *kit);
__attribute__((warn_unused_result)) bool starterkit_runs(starterkit *kit);
__attribute__((warn_unused_result)) bool starterkit_stop(starterkit *kit);
__attribute__((warn_unused_result)) bool starterkit_until(starterkit *kit, starter_state state, starter_stage stage);
__attribute__((warn_unused_result)) bool starterkit_until_starts(starterkit *kit, const char *starts);
void starterkit_turns(starterkit *kit, uint64_t milliseconds);
__attribute__((warn_unused_result)) int32_t starterkit_apart(starterkit *kit, void (*before)(starter *self));
__attribute__((warn_unused_result)) bool starterkit_kill(int32_t process);
__attribute__((warn_unused_result)) bool starterkit_alive(uint64_t process);
__attribute__((warn_unused_result)) bool starterkit_end_process(uint64_t process);
__attribute__((warn_unused_result)) bool starterkit_noted(starterkit *kit);
__attribute__((warn_unused_result)) bool starterkit_note_write(const starterkit *kit);
__attribute__((warn_unused_result)) bool starterkit_wait_noted(starterkit *kit, starter_stage stage, starter_why why);
__attribute__((warn_unused_result)) int32_t starterkit_dies(starterkit *kit);

#endif
