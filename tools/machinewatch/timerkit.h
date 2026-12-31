#ifndef TOOLS_MACHINEWATCH_TIMERKIT_H
#define TOOLS_MACHINEWATCH_TIMERKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { TK_PATH_ROOM = 1024, TK_CHUNK = 65536 };

bool tk_is_ws(char byte);
bool tk_is_digits(const char *text);
bool tk_join_path(const char *dir, const char *name, char *out, size_t cap);
bool tk_mkdir_p(const char *path, uint32_t mode);
bool tk_file_size(const char *path, uint64_t *size_out);
bool tk_read_text(const char *path, char *buf, size_t cap, size_t *len_out);
bool tk_write_all(int32_t desc, const void *data, size_t len);
bool tk_read_exact(int32_t desc, void *data, size_t len);
bool tk_copy_fd(int32_t src, int32_t dst, uint64_t count, bool has_count);
bool tk_replace_file(const char *path, const void *data, size_t len, bool do_sync);

#endif
