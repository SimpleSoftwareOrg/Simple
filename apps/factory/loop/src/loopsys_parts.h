#ifndef APPS_FACTORY_LOOP_SRC_LOOPSYS_PARTS_H
#define APPS_FACTORY_LOOP_SRC_LOOPSYS_PARTS_H

#include "apps/factory/loop/loopsys.h"

__attribute__((warn_unused_result)) int64_t loopsys_now_ms(void *context);
__attribute__((warn_unused_result)) int32_t loopsys_narrow(int64_t number);
__attribute__((warn_unused_result)) bool loopsys_read(void *context, core_str_t path, core_buf_t *into);
__attribute__((warn_unused_result)) bool loopsys_lay(void *context, core_str_t path, core_str_t bytes);
__attribute__((warn_unused_result)) bool loopsys_make(void *context, core_str_t path);
__attribute__((warn_unused_result)) bool loopsys_open_folder(void *context, core_str_t path, ports_kfs_t *files);
__attribute__((warn_unused_result)) bool loopsys_move(void *context, const char *from, const char *into);
__attribute__((warn_unused_result)) bool loopsys_real(void *context, core_str_t path, core_buf_t *into);
__attribute__((warn_unused_result)) loopworld_tree loopsys_look(void *context, const loopworld_output *output);
__attribute__((warn_unused_result)) loopworld_tree loopsys_clear(void *context, const loopworld_output *output, uint64_t *bytes);
void loopsys_leave(void *context);
__attribute__((warn_unused_result)) int64_t loopsys_steady_ms(loopsys *system);
__attribute__((warn_unused_result)) bool loopsys_started(pproc_t *process);
__attribute__((warn_unused_result)) bool loopsys_say(void *context, core_str_t text);
__attribute__((warn_unused_result)) bool loopsys_room(void *context, core_str_t disk, loopworld_room *room);

#endif
