#ifndef TOOLS_QUIETPUSH_TESTS_QP_KIT_H
#define TOOLS_QUIETPUSH_TESTS_QP_KIT_H

#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>

#include "tools/quietpush/quietpush.h"

enum {
    QP_KIT_NOW = 1800000000,
    QP_KIT_BUF = 16384,
    QP_KIT_SMALL = 512
};

typedef struct qp_kit_room {
    char root[QP_PATH_BYTES];
    char home[QP_PATH_BYTES];
    char phones[QP_PATH_BYTES];
    char log[QP_PATH_BYTES];
    char settings[QP_PATH_BYTES];
    char rec[QP_PATH_BYTES];
    char code_file[QP_PATH_BYTES];
    char key_path[QP_PATH_BYTES];
    char openssl_bin[QP_PATH_BYTES];
    char curl_bin[QP_PATH_BYTES];
    uint16_t port;
    pid_t server_pid;
} qp_kit_room;

extern qp_state qp_kit_state;

void qp_kit_init(qp_kit_room *room, const char *label);
_Noreturn void qp_kit_serve(qp_kit_room *room, int32_t write_fd);
void qp_kit_stop(qp_kit_room *room);
void qp_kit_write(const char *path, const char *text, size_t len);
void qp_kit_append(const char *path, const char *text, size_t len);
size_t qp_kit_read(const char *path, char *out, size_t cap);
void qp_kit_set_code(const qp_kit_room *room, uint32_t code);
void qp_kit_phone(const qp_kit_room *room, const char *name, const char *endpoint);
void qp_kit_phone_raw(const qp_kit_room *room, const char *name, const char *raw);
void qp_kit_make_key(const qp_kit_room *room);
void qp_kit_write_settings(const qp_kit_room *room, const char *rules);
int32_t qp_kit_run(const qp_kit_room *room, bool send_only, double now_s);
uint32_t qp_kit_heard(const qp_kit_room *room);
void qp_kit_status(const qp_kit_room *room, char *out, size_t cap);
void qp_kit_clean(qp_kit_room *room);

#endif
