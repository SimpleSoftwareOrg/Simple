#ifndef LIB_SIM_UILINE_SRC_UILINE_INTERNAL_H
#define LIB_SIM_UILINE_SRC_UILINE_INTERNAL_H

#include "lib/sim/uiline/uiline.h"

enum { UILINE_DEAD_SOCK = UILINE_SOCKS };

void uiline_ring_put(uiline_ring *ring, const void *bytes, uint32_t len);
void uiline_ring_take(uiline_ring *ring, void *bytes, uint32_t len);
void uiline_ring_skip(uiline_ring *ring, uint32_t len);
__attribute__((warn_unused_result)) uint32_t uiline_ring_line(const uiline_ring *ring);

__attribute__((warn_unused_result)) uiline_sock *uiline_sock_at(uiline *line, int32_t handle, uint32_t *place);
__attribute__((warn_unused_result)) uiline_conn *uiline_conn_at(uiline *line, int32_t handle);
__attribute__((warn_unused_result)) uiline_conn *uiline_waiting(uiline *line, uint32_t sock);
void uiline_settle(uiline_conn *conn);
void uiline_drop_sock(uiline *line, uint32_t sock);
__attribute__((warn_unused_result)) bool uiline_listens(const uiline *line, const uiline_file *file);

__attribute__((warn_unused_result)) int64_t uiline_sys_bind(void *context, int32_t handle, const char *path);
__attribute__((warn_unused_result)) int64_t uiline_sys_connect(void *context, int32_t handle, const char *path);
__attribute__((warn_unused_result)) int64_t uiline_sys_lstat(void *context, const char *path);
__attribute__((warn_unused_result)) int64_t uiline_sys_mkdir(void *context, const char *path);
__attribute__((warn_unused_result)) int64_t uiline_sys_chmod(void *context, const char *path, uint32_t mode);
__attribute__((warn_unused_result)) int64_t uiline_sys_rename(void *context, const char *old_path, const char *new_path);
__attribute__((warn_unused_result)) int64_t uiline_sys_move(void *context, const char *old_path, const char *new_path);
__attribute__((warn_unused_result)) int64_t uiline_sys_unlink(void *context, const char *path);
__attribute__((warn_unused_result)) int64_t uiline_sys_rmdir(void *context, const char *path);
__attribute__((warn_unused_result)) int64_t uiline_sys_wait(void *context, const int32_t *handles, size_t count, uint32_t timeout_ms);
__attribute__((warn_unused_result)) int64_t uiline_sys_wait_one(void *context, int32_t handle, bool want_write, uint32_t timeout_ms);

#endif
