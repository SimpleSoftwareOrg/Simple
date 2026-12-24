#ifndef APPS_DESK_ROOT_TESTS_DESK_ROOT_PAGES_KIT_H
#define APPS_DESK_ROOT_TESTS_DESK_ROOT_PAGES_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "lib/sim/readsim/readsim.h"
#include "systems/desk/work/page_run/page_run.h"

enum { PAGES_TURNS_MOST = 400 };

typedef struct pages_files {
    const char *plan;
    const char *site;
    const char *plan_as_named;
} pages_files;

extern const char pages_plan[];
extern const char pages_site[];
extern const pages_files pages_good;
extern desk_root_kit pages_kit;
extern readsim pages_reader;
extern uint8_t pages_plan_hash[WORK_HASH_BYTES];
extern char pages_status[DESK_CTL_STATUS_BUF_MAX];

bool pages_write(const pages_files *files);
bool pages_open(void);
bool pages_turns(uint32_t count, uint64_t step_ms);
bool pages_begin_with(const pages_files *files, const char *reader_socket);
bool pages_begin(const pages_files *files);
bool pages_order(const desk_ctl_request_spec *spec);
bool pages_command(uint8_t kind);
bool pages_begin_released(const pages_files *files);
const page_run_state *pages_state(void);
const run_state *pages_last_run(void);
bool pages_want_content(uint8_t content);
bool pages_want(void);
bool pages_answer(const char *point, const char *page);
bool pages_show(void);
uint32_t pages_count(uint16_t kind);
uint32_t pages_markers_in_log(void);
bool pages_status_has(const char *line);
uint32_t pages_markers_in_status(void);
bool pages_put(simfs_t *folder, const char *name, const char *text);
bool pages_until(uint8_t page_state);
size_t pages_sent(void);
bool pages_next_input(size_t *place, const char *part);
bool pages_no_more_input(size_t place);
bool pages_all_released(size_t *place);
bool pages_restart(void);

#endif
