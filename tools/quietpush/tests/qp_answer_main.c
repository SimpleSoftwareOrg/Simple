#define _GNU_SOURCE

#include <fcntl.h>
#include <stdio.h>
#include <string.h>

#include "tools/quietpush/tests/qp_kit.h"

static qp_kit_room answer_room;

int main(int argc, char **argv) {
    if (argc != 4 || strlen(argv[2]) >= sizeof answer_room.rec || strlen(argv[3]) >= sizeof answer_room.code_file) return 2;
    int32_t port_fd = open(argv[1], O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (port_fd < 0) return 1;
    (void)snprintf(answer_room.rec, sizeof answer_room.rec, "%s", argv[2]);
    (void)snprintf(answer_room.code_file, sizeof answer_room.code_file, "%s", argv[3]);
    qp_kit_serve(&answer_room, port_fd);
}
