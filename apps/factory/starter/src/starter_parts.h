#ifndef APPS_FACTORY_STARTER_SRC_STARTER_PARTS_H
#define APPS_FACTORY_STARTER_SRC_STARTER_PARTS_H

#include "apps/factory/starter/starter.h"

uint64_t starter_now(starter *self);
starter_act starter_act_now(starter *self, uint64_t who, const char *reason);
void starter_says(starter *self, const char *text, const char *more);
bool starter_path(starter *self, char path[STARTER_PATH], const char *one, const char *two);

bool starter_load(starter *self, const char *folder);
void starter_unload(starter *self);
bool starter_note_keep(starter *self);
void starter_boot_now(starter *self);
bool starter_same_boot(const starter *self);
starter_shelf *starter_shelf_of(starter *self, core_str_t name);

bool starter_wanted(starter *self, verbook_digest *digest);
void starter_begin(starter *self);
void starter_judged(starter *self, starter_end end);
void starter_wait(starter *self, bool longer);
void starter_recover(starter *self);
bool starter_ordered(starter *self);

void starter_order_do(starter *self, core_str_t line, core_buf_t *answer);

bool starter_listen(starter *self);
void starter_serve(starter *self);
void starter_sleep(starter *self, uint32_t most_ms);

#endif
