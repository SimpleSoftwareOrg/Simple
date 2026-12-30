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

__attribute__((warn_unused_result)) bool pages_write(const pages_files *files);
__attribute__((warn_unused_result)) bool pages_open(void);
__attribute__((warn_unused_result)) bool pages_turns(uint32_t count, uint64_t step_ms);
__attribute__((warn_unused_result)) bool pages_begin_with(const pages_files *files, const char *reader_socket);
__attribute__((warn_unused_result)) bool pages_begin(const pages_files *files);
__attribute__((warn_unused_result)) bool pages_command(uint8_t kind);
__attribute__((warn_unused_result)) bool pages_begin_released(const pages_files *files);
__attribute__((warn_unused_result)) const page_run_state *pages_state(void);
__attribute__((warn_unused_result)) const run_state *pages_last_run(void);
__attribute__((warn_unused_result)) bool pages_want(void);
__attribute__((warn_unused_result)) bool pages_show(void);
__attribute__((warn_unused_result)) uint32_t pages_count(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t pages_markers_in_log(void);
__attribute__((warn_unused_result)) bool pages_status_has(const char *line);
__attribute__((warn_unused_result)) uint32_t pages_markers_in_status(void);
__attribute__((warn_unused_result)) bool pages_put(simfs_t *folder, const char *name, const char *text);
__attribute__((warn_unused_result)) bool pages_until(uint8_t page_state);
__attribute__((warn_unused_result)) size_t pages_sent(void);
__attribute__((warn_unused_result)) bool pages_next_input(size_t *place, const char *part);
__attribute__((warn_unused_result)) bool pages_no_more_input(size_t place);
__attribute__((warn_unused_result)) bool pages_all_released(size_t *place);
__attribute__((warn_unused_result)) bool pages_restart(void);

#endif
