#include <errno.h>
#include <stdio.h>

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

const hwread_ops hwsys_reading = {hwsys_read_text};
