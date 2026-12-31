#include "tools/quietpush/tests/qp_kit.h"

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "lib/io/posix_listen/posix_listen.h"
#include "tools/quietpush/tests/standin.h"

qp_state qp_kit_state;
static plis_t kit_listener;
static char kit_req[QP_KIT_BUF];
static char kit_reply[QP_KIT_SMALL];
static uint32_t kit_seq;

static void kit_record(const qp_kit_room *room, const char *path, size_t len) {
    FILE *stream = fopen(room->rec, "ab");
    if (stream == NULL) return;
    (void)fprintf(stream, "REQ %s\n", path);
    (void)fwrite(kit_req, 1, len, stream);
    (void)fprintf(stream, "\nEND\n");
    (void)fclose(stream);
}

static uint32_t kit_read_code(const qp_kit_room *room, const char *path) {
    char buf[32];
    int64_t val = 201;
    if (strcmp(path, "/gone") == 0) return 410;
    if (strcmp(path, "/redir") == 0) return 307;
    size_t got = qp_kit_read(room->code_file, buf, sizeof buf - 1);
    if (got > 0 && qp_parse_number((core_str_t){buf, got}, &val) && val >= 100) return (uint32_t)val;
    return 201;
}

static void kit_extract_path(const char *head, char out[QP_KIT_SMALL]) {
    const char *first = strchr(head, ' ');
    const char *second = first != NULL ? strchr(first + 1, ' ') : NULL;
    out[0] = '\0';
    if (first == NULL || second == NULL || second <= first + 1) return;
    size_t len = (size_t)(second - (first + 1));
    if (len >= QP_KIT_SMALL) len = QP_KIT_SMALL - 1;
    memcpy(out, first + 1, len);
    out[len] = '\0';
}

static void kit_serve_conn(const qp_kit_room *room, uint32_t conn) {
    size_t used = 0, got = 0, sent = 0;
    static char path[QP_KIT_SMALL];
    while (used + 1 < sizeof kit_req) {
        if (plis_wait_conn(&kit_listener, conn, PLIS_READABLE, 2000) != PLIS_OK) break;
        if (plis_recv(&kit_listener, conn, (plis_room_t){kit_req + used, sizeof kit_req - used - 1}, &got) != PLIS_OK || got == 0) break;
        used += got;
        kit_req[used] = '\0';
        if (strstr(kit_req, "\r\n\r\n") != NULL) break;
    }
    if (used == 0) return;
    kit_extract_path(kit_req, path);
    kit_record(room, path, used);
    uint32_t code = kit_read_code(room, path);
    int32_t rlen = code == 307
        ? snprintf(kit_reply, sizeof kit_reply, "HTTP/1.1 307 Temp\r\nLocation: http://127.0.0.1:%u/after\r\nContent-Length: 0\r\n\r\n", room->port)
        : snprintf(kit_reply, sizeof kit_reply, "HTTP/1.1 %u OK\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", code);
    if (rlen > 0) (void)plis_send(&kit_listener, conn, (plis_bytes_t){kit_reply, (size_t)rlen}, &sent);
}

_Noreturn void qp_kit_serve(qp_kit_room *room, int32_t write_fd) {
    uint16_t port = 0;
    if (!plis_init_real(&kit_listener) || plis_listen(&kit_listener, &port) != PLIS_OK) _exit(1);
    room->port = port;
    (void)write(write_fd, &port, sizeof port);
    (void)close(write_fd);
    for (;;) {
        uint32_t conn = 0;
        if (plis_wait(&kit_listener, 30000) != PLIS_OK) break;
        if (plis_accept(&kit_listener, &conn) != PLIS_OK) continue;
        kit_serve_conn(room, conn);
        (void)plis_close_conn(&kit_listener, conn);
    }
    (void)plis_close(&kit_listener);
    _exit(0);
}

void qp_kit_write(const char *path, const char *text, size_t len) {
    FILE *stream = fopen(path, "wb");
    if (stream == NULL) return;
    if (len > 0) (void)fwrite(text, 1, len, stream);
    (void)fclose(stream);
}

void qp_kit_append(const char *path, const char *text, size_t len) {
    FILE *stream = fopen(path, "ab");
    if (stream == NULL) return;
    if (len > 0) (void)fwrite(text, 1, len, stream);
    (void)fclose(stream);
}

size_t qp_kit_read(const char *path, char *out, size_t cap) {
    FILE *stream = fopen(path, "rb");
    if (stream == NULL) { if (cap > 0) out[0] = '\0'; return 0; }
    size_t got = fread(out, 1, cap > 0 ? cap - 1 : 0, stream);
    (void)fclose(stream);
    if (cap > 0) out[got] = '\0';
    return got;
}

static void kit_start_server(qp_kit_room *room) {
    int32_t pipe_fds[2] = {-1, -1};
    if (pipe(pipe_fds) != 0) return;
    pid_t child = fork();
    if (child == 0) { (void)close(pipe_fds[0]); qp_kit_serve(room, pipe_fds[1]); }
    (void)close(pipe_fds[1]);
    if (child > 0) { (void)read(pipe_fds[0], &room->port, sizeof room->port); room->server_pid = child; }
    (void)close(pipe_fds[0]);
}

static void kit_lay_standin(qp_kit_room *room) {
    static const char names[2][8] = {"openssl", "curl"};
    char path[QP_PATH_BYTES];
    size_t index;
    for (index = 0; index < 2; index += 1) {
        FILE *stream;
        (void)snprintf(path, sizeof path, "%s/%s", room->root, names[index]);
        stream = fopen(path, "wb");
        if (stream == NULL) continue;
        (void)fwrite(qp_standin_script, 1, qp_standin_script_len, stream);
        (void)fclose(stream);
        (void)chmod(path, 0755);
    }
    (void)snprintf(room->openssl_bin, sizeof room->openssl_bin, "%s/openssl", room->root);
    (void)snprintf(room->curl_bin, sizeof room->curl_bin, "%s/curl", room->root);
}

void qp_kit_init(qp_kit_room *room, const char *label) {
    const char *base = getenv("TMPDIR");
    if (base == NULL || base[0] == '\0') base = "/tmp";
    kit_seq += 1;
    memset(room, 0, sizeof *room);
    (void)snprintf(room->root, sizeof room->root, "%s/qp-ctest-%u-%u-%s", base, (uint32_t)getpid(), kit_seq, label);
    (void)snprintf(room->home, sizeof room->home, "%s/home", room->root);
    (void)snprintf(room->phones, sizeof room->phones, "%s/phones", room->home);
    (void)snprintf(room->log, sizeof room->log, "%s/lines", room->root);
    (void)snprintf(room->settings, sizeof room->settings, "%s/settings", room->root);
    (void)snprintf(room->rec, sizeof room->rec, "%s/rec", room->root);
    (void)snprintf(room->code_file, sizeof room->code_file, "%s/code", room->root);
    (void)snprintf(room->key_path, sizeof room->key_path, "%s/key.pem", room->home);
    (void)mkdir(room->root, 0700); (void)mkdir(room->home, 0700); (void)mkdir(room->phones, 0700);
    qp_kit_write(room->log, "old alarm\n", 10);
    qp_kit_write(room->rec, "", 0);
    qp_kit_set_code(room, 201);
    kit_lay_standin(room);
    kit_start_server(room);
}

void qp_kit_stop(qp_kit_room *room) {
    int32_t status = 0;
    if (room->server_pid > 0) {
        (void)pproc_sys_libc.kill(NULL, room->server_pid, SIGTERM);
        (void)waitpid(room->server_pid, &status, 0);
        room->server_pid = 0;
    }
}

void qp_kit_set_code(const qp_kit_room *room, uint32_t code) {
    char buf[16];
    int32_t len = snprintf(buf, sizeof buf, "%u\n", code);
    if (len > 0) qp_kit_write(room->code_file, buf, (size_t)len);
}

void qp_kit_phone(const qp_kit_room *room, const char *name, const char *endpoint) {
    static char buf[QP_URL_BYTES];
    static char fallback[QP_URL_BYTES];
    const char *url = endpoint;
    if (url == NULL) { (void)snprintf(fallback, sizeof fallback, "http://127.0.0.1:%u/box/%s", room->port, name); url = fallback; }
    int32_t len = snprintf(buf, sizeof buf, "{\"endpoint\":\"%s\"}", url);
    if (len > 0) qp_kit_phone_raw(room, name, buf);
}

void qp_kit_phone_raw(const qp_kit_room *room, const char *name, const char *raw) {
    static char path[QP_PATH_BYTES];
    (void)snprintf(path, sizeof path, "%s/%s.json", room->phones, name);
    qp_kit_write(path, raw, strlen(raw));
}

void qp_kit_make_key(const qp_kit_room *room) {
    const char *const items[] = {room->openssl_bin, "genpkey", "-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:P-256",
                                 "-out", room->key_path, NULL};
    uint8_t sink[256];
    if (!qp_words_fill(&qp_kit_state.words, items)) return;
    qp_child_req req = {room->openssl_bin, qp_kit_state.words.list, NULL, 0, sizeof sink, 0, sink, 10, -1, false};
    (void)qp_run_child(&qp_kit_state.proc, &req);
}

void qp_kit_write_settings(const qp_kit_room *room, const char *rules) {
    static char buf[QP_WORK_BYTES];
    int32_t len = snprintf(buf, sizeof buf, "home %s\nfile %s\ncontact https://example.org\n%s", room->home, room->log, rules);
    if (len > 0) qp_kit_write(room->settings, buf, (size_t)len);
}

int32_t qp_kit_run(const qp_kit_room *room, bool send_only, double now_s) {
    qp_run_cfg cfg = {room->openssl_bin, room->curl_bin, room->settings, room->root, now_s, send_only};
    return qp_run(&qp_kit_state, &cfg);
}

uint32_t qp_kit_heard(const qp_kit_room *room) {
    static char buf[QP_KIT_BUF];
    size_t got = qp_kit_read(room->rec, buf, sizeof buf);
    uint32_t count = 0;
    const char *scan = buf;
    while (got > 0 && (scan = strstr(scan, "REQ ")) != NULL) {
        if (scan == buf || scan[-1] == '\n') count += 1;
        scan += 4;
    }
    return count;
}

void qp_kit_status(const qp_kit_room *room, char *out, size_t cap) {
    static char path[QP_PATH_BYTES];
    (void)snprintf(path, sizeof path, "%s/STATUS", room->home);
    (void)qp_kit_read(path, out, cap);
}

void qp_kit_clean(qp_kit_room *room) {
    qp_kit_stop(room);
    (void)chmod(room->home, 0700);
    (void)chmod(room->phones, 0700);
}
