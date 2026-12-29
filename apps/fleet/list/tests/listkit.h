#ifndef APPS_FLEET_LIST_TESTS_LISTKIT_H
#define APPS_FLEET_LIST_TESTS_LISTKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/fleet/list/fleetlist.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { LISTKIT_FILE_BYTES = 131072, LISTKIT_TEXT_BYTES = 8192, LISTKIT_SPEC_FILL = 0x5A, LISTKIT_RESULT_FILL = 0x7B };

typedef struct listkit_file {
    size_t length;
    unsigned char bytes[LISTKIT_FILE_BYTES];
} listkit_file;

typedef struct listkit_text {
    size_t length;
    size_t most;
    char text[LISTKIT_TEXT_BYTES];
} listkit_text;

__attribute__((warn_unused_result)) bool listkit_open(const ev_application *application);
__attribute__((warn_unused_result)) bool listkit_open_again(const ev_application *application);
void listkit_close(void);
__attribute__((warn_unused_result)) bool listkit_join(uint16_t node);
__attribute__((warn_unused_result)) bool listkit_health(uint16_t node, uint8_t health);
__attribute__((warn_unused_result)) uint64_t listkit_want(uint8_t work_class);
__attribute__((warn_unused_result)) bool listkit_try_on(uint64_t job, uint16_t node, nodework_key *key);
__attribute__((warn_unused_result)) bool listkit_report(uint16_t node, const nodework_seen *seen);
__attribute__((warn_unused_result)) bool listkit_refuse(const nodework_key *key, uint16_t node);
__attribute__((warn_unused_result)) bool listkit_write_log(void);

__attribute__((warn_unused_result)) bool listkit_empty(void);
__attribute__((warn_unused_result)) bool listkit_read(listkit_file *file);
__attribute__((warn_unused_result)) bool listkit_put(const listkit_file *file);
__attribute__((warn_unused_result)) bool listkit_put_event(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) uint64_t listkit_steps(void);
__attribute__((warn_unused_result)) fleetlist_args listkit_args(listkit_text *text);
__attribute__((warn_unused_result)) fleetlist_rc listkit_list(fleetlist *list, listkit_text *text);

#endif
