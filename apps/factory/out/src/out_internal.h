#ifndef APPS_FACTORY_OUT_SRC_OUT_INTERNAL_H
#define APPS_FACTORY_OUT_SRC_OUT_INTERNAL_H

#include "apps/factory/out/factory_out.h"

int64_t fout_child_exec(const fout_world_t *world, int64_t parent_pid, const char *program, char *const *argv);
int64_t fout_proxy_exec(const fout_state_t *state, int32_t conn);
int64_t fout_write_all(const fout_world_t *world, int32_t desc, const char *buf, size_t len);
int64_t fout_write_reply(const punix_sys_t *unix_sys, void *unix_ctx, int32_t conn, const char *reply);

#endif
