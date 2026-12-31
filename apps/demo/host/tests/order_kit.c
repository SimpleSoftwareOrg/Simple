#include "apps/demo/host/tests/order_kit.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/fmt/sha256/sha256.h"

enum { PATH_ROOM = 700, SHARED_MOST = 4096 };

char order_kit_folder[PATH_ROOM];
char order_kit_hex[ROOTORDER_HEX_BYTES + 1];

bool order_kit_put(const char *name, const void *bytes, size_t size) {
    static char path[PATH_ROOM * 2];
    FILE *file;
    (void)snprintf(path, sizeof path, "%s/%s", order_kit_folder, name);
    file = fopen(path, "wb");
    if (file == NULL) return false;
    bool whole = fwrite(bytes, 1, size, file) == size;
    return fclose(file) == 0 && whole;
}

void *order_kit_shared(const char *name, size_t size) {
    static const unsigned char nothing[SHARED_MOST];
    static char path[PATH_ROOM * 2];
    int32_t file;
    void *shared;
    (void)snprintf(path, sizeof path, "%s/%s", order_kit_folder, name);
    if (size > sizeof nothing || !order_kit_put(name, nothing, size)) return NULL;
    file = open(path, O_RDWR);
    if (file < 0) return NULL;
    errno = 0;
    shared = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
    return close(file) == 0 && errno == 0 ? shared : NULL;
}

static void choose_folder(void) {
    const char *base = getenv("TMPDIR");
    if (order_kit_folder[0] != '\0') return;
    (void)snprintf(order_kit_folder, PATH_ROOM, "%s/loaded-%ld", base == NULL ? "." : base, (long)getpid());
}

bool order_kit_give(order_kit_file wanted) {
    static char text[ROOTORDER_TEXT_BYTES * 2];
    static char name[ROOTORDER_NAME_BYTES * 2];
    static char path[PATH_ROOM * 2];
    static char whole[PATH_ROOM * 2];
    uint8_t digest[SHA256_BYTES];
    choose_folder();
    (void)mkdir(order_kit_folder, 0700);
    if (!sha256_of(wanted.bytes, wanted.size, digest)) return false;
    for (size_t index = 0; index < sizeof digest; index++) (void)snprintf(order_kit_hex + index * 2u, 3, "%02x", digest[index]);
    (void)snprintf(name, sizeof name, "%s.so", order_kit_hex);
    (void)snprintf(text, sizeof text, "order 1\nnumber %u\ndigest %s\n", wanted.number, order_kit_hex);
    (void)snprintf(path, sizeof path, "%s/order.new", order_kit_folder);
    (void)snprintf(whole, sizeof whole, "%s/order", order_kit_folder);
    if (!order_kit_put(name, wanted.bytes, wanted.size) || !order_kit_put("order.new", text, strlen(text))) return false;
    return rename(path, whole) == 0;
}

bool order_kit_give_without_file(order_kit_file wanted) {
    static char path[PATH_ROOM * 2];
    if (!order_kit_give(wanted)) return false;
    (void)snprintf(path, sizeof path, "%s/%s.so", order_kit_folder, order_kit_hex);
    return unlink(path) == 0;
}
