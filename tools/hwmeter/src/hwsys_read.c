#include <errno.h>
#include <stdio.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/hwmeter/hwsys.h"

static int64_t hwsys_read_text(void *ctx, const char *path, char *into, size_t capacity) {
    FILE *stream = fopen(path, "rb");
    int64_t length;
    (void)ctx;
    if (stream == NULL) {
        return -(int64_t)errno;
    }
    (void)setvbuf(stream, NULL, _IONBF, 0);
    length = (int64_t)fread(into, 1, capacity, stream);
    if (ferror(stream) != 0) {
        length = -(int64_t)errno;
    }
    (void)fclose(stream);
    return length;
}

const hwread_ops hwsys_reading = {hwsys_read_text, hwsys_space};

bool hwsys_open_folder(void *ctx, const char *path, ports_kfs_t *folder) {
    char byte;
    *folder = posix_fs_port(ctx);
    return hwsys_read_text(NULL, path, &byte, sizeof byte) == -EISDIR &&
           posix_fs_open(ctx, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){path, 0}) == PORTS_KFS_OK;
}
