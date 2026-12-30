#ifndef LIB_DRV_NODEKEEP_SRC_NODEKEEP_STATE_H
#define LIB_DRV_NODEKEEP_SRC_NODEKEEP_STATE_H

#include "lib/drv/nodekeep/nodekeep.h"

enum { NODEKEEP_NOTHING = 0 };

typedef struct nodekeep_found {
    attemptfile_spec spec;
    attemptfile_started started;
    attemptfile_end end;
    bool has_spec;
    bool has_started;
    bool has_end;
} nodekeep_found;

__attribute__((warn_unused_result)) attemptfile_key nodekeep_key(const nodework_key *key);

void nodekeep_load(nodekeep *node);
void nodekeep_find_files(nodekeep *node);
void nodekeep_read(nodekeep *node, const attemptfile_key *key, nodekeep_found *found);
__attribute__((warn_unused_result)) bool nodekeep_store_spec(nodekeep *node, const nodework_want *want);
__attribute__((warn_unused_result)) bool nodekeep_store_end(nodekeep *node, const attemptfile_end *end);
__attribute__((warn_unused_result)) bool nodekeep_close(nodekeep *node, const attemptfile_key *key);
void nodekeep_remove(nodekeep *node, const attemptfile_key *key);

__attribute__((warn_unused_result)) nodekeep_try *nodekeep_find(nodekeep *node, const attemptfile_key *key);
__attribute__((warn_unused_result)) nodekeep_try *nodekeep_look(nodekeep *node, const attemptfile_key *key);
void nodekeep_meet(nodekeep *node, const attemptfile_key *key);
void nodekeep_settle(nodekeep *node, nodekeep_try *row);
__attribute__((warn_unused_result)) bool nodekeep_is_idle(const nodekeep_try *row);
__attribute__((warn_unused_result)) bool nodekeep_never_ran(const nodekeep_try *row);
__attribute__((warn_unused_result)) bool nodekeep_has_room(const nodekeep *node, const nodekeep_try *place, const nodework_demand *demand);
void nodekeep_drop(nodekeep *node, nodekeep_try *row);

void nodekeep_order(nodekeep *node, const nodework_want *want);
void nodekeep_deny(nodekeep *node, const attemptfile_key *key, uint8_t reason);

void nodekeep_send_refused(nodekeep *node, const attemptfile_key *key, uint8_t reason);
void nodekeep_send_signs(nodekeep *node, uint64_t now_ms);

#endif
