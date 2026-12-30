#include "apps/demo/host/tests/life.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/demo/host/demo_rooms.h"
#include "apps/demo/host/tests/order_kit.h"
#include "lib/drv/rootload/rootload.h"

extern int usleep(unsigned int micros);
extern int kill(pid_t process, int signal_number);

enum { LIFE_PATH = 1500, LIFE_SAID = 65536, LIFE_WORDS = 12, LIFE_REQUEST = 4096, LIFE_TRIES = 400, LIFE_PAUSE_US = 10000, LIFE_WAIT_S = 8 };

static const char TOKEN[] = "made-up-credential-for-tests-0001";
const char life_hello[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-03-26\","
                          "\"capabilities\":{},\"clientInfo\":{\"name\":\"sample\",\"version\":\"1.0\"}}}";

static char said[LIFE_SAID];
static char said_path[LIFE_PATH];
static char data_path[LIFE_PATH];
static char credentials[LIFE_PATH];
static char port_text[16];
static char request[LIFE_REQUEST];
static char rest[LIFE_REQUEST];
static size_t half;
static uint16_t port;
static pid_t process;

static struct sockaddr_in here(uint16_t wanted) {
    struct sockaddr_in place;
    memset(&place, 0, sizeof place);
    place.sin_family = AF_INET;
    place.sin_port = htons(wanted);
    place.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return place;
}

static bool take_port(void) {
    struct sockaddr_in place = here(0);
    socklen_t size = sizeof place;
    int descriptor = socket(AF_INET, SOCK_STREAM, 0);
    bool found = descriptor >= 0 && bind(descriptor, (struct sockaddr *)&place, sizeof place) == 0 &&
                 getsockname(descriptor, (struct sockaddr *)&place, &size) == 0;
    if (descriptor >= 0) (void)close(descriptor);
    port = ntohs(place.sin_port);
    (void)snprintf(port_text, sizeof port_text, "%u", port);
    return found;
}

static bool lay(void) {
    static char text[256];
    FILE *file;
    (void)snprintf(said_path, sizeof said_path, "%s/said", order_kit_folder);
    (void)snprintf(data_path, sizeof data_path, "%s/data", order_kit_folder);
    (void)snprintf(credentials, sizeof credentials, "%s/credentials", order_kit_folder);
    (void)snprintf(text, sizeof text, "ACCESS_MODE=local\nACCESS_LOCAL_TOKEN=%s\n", TOKEN);
    (void)mkdir(data_path, 0700);
    file = fopen(credentials, "wb");
    if (file == NULL) return false;
    bool whole = fputs(text, file) >= 0;
    return fclose(file) == 0 && whole && chmod(credentials, 0600) == 0;
}

static void serve(void) {
    static char program[] = "demo_host";
    static char serve_word[] = "serve";
    static char folder_flag[] = "--app-dir";
    static char dir_flag[] = "--dir";
    static char port_flag[] = "--port";
    static char credentials_flag[] = "--credentials";
    const rootload_host host = {.program = program, .rooms = demo_rooms, .pages = demo_room_pages, .own_folder_allowed = true, .local_allowed = true};
    char *words[LIFE_WORDS] = {program, serve_word, folder_flag, order_kit_folder, dir_flag, data_path,
                               port_flag, port_text, credentials_flag, credentials};
    int descriptor = open(said_path, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (descriptor < 0 || dup2(descriptor, STDOUT_FILENO) < 0 || dup2(descriptor, STDERR_FILENO) < 0) _exit(99);
    _exit(rootload_main(&host, 10, words));
}

bool life_start(void) {
    if (!lay() || (port == 0 && !take_port())) return false;
    (void)unlink(said_path);
    process = fork();
    if (process == 0) serve();
    return process > 0;
}

const char *life_words(void) {
    FILE *file = fopen(said_path, "rb");
    size_t length = 0;
    if (file != NULL) {
        length = fread(said, 1, sizeof said - 1u, file);
        (void)fclose(file);
    }
    said[length] = '\0';
    return said;
}

bool life_said(const char *text) {
    for (uint32_t attempt = 0; attempt < LIFE_TRIES; attempt++) {
        if (strstr(life_words(), text) != NULL) return true;
        (void)usleep(LIFE_PAUSE_US);
    }
    return false;
}

bool life_serves(void) {
    return life_said("\nready\n");
}

static int32_t write_request(const char *body) {
    return snprintf(request, sizeof request,
                    "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\n"
                    "Accept: application/json, text/event-stream\r\nCf-Access-Jwt-Assertion: %s\r\n"
                    "Content-Length: %zu\r\n\r\n%s", TOKEN, strlen(body), body);
}

static int32_t connected(void) {
    struct sockaddr_in place = here(port);
    struct timeval limit = {.tv_sec = LIFE_WAIT_S};
    int32_t client = socket(AF_INET, SOCK_STREAM, 0);
    if (client < 0) return -1;
    (void)setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof limit);
    if (connect(client, (struct sockaddr *)&place, sizeof place) == 0) return client;
    (void)close(client);
    return -1;
}

static bool sent(int32_t client, const char *bytes, size_t size) {
    return client >= 0 && send(client, bytes, size, 0) == (ssize_t)size;
}

int32_t life_send(const char *body) {
    int32_t client = connected();
    int32_t size = write_request(body);
    if (size > 0 && sent(client, request, (size_t)size)) return client;
    if (client >= 0) (void)close(client);
    return -1;
}

int32_t life_send_half(const char *body) {
    int32_t client = connected();
    size_t size = write_request(body) > 0 ? strlen(request) : 0;
    half = size / 2u;
    memcpy(rest, request + half, size - half + 1u);
    return sent(client, request, half) ? client : -1;
}

bool life_send_rest(int32_t client) {
    return sent(client, rest, strlen(rest));
}

bool life_answer_of(int32_t client, life_answer *answer) {
    ssize_t taken = 1;
    memset(answer, 0, sizeof *answer);
    if (client < 0) return false;
    while (taken > 0 && answer->length + 1u < sizeof answer->text) {
        taken = recv(client, answer->text + answer->length, sizeof answer->text - 1u - answer->length, 0);
        if (taken > 0) answer->length += (size_t)taken;
    }
    (void)close(client);
    return taken == 0 && answer->length > 0;
}

bool life_ask(const char *body, life_answer *answer) {
    return life_answer_of(life_send(body), answer);
}

int32_t life_ended(void) {
    int status = 0;
    for (uint32_t attempt = 0; attempt < LIFE_TRIES; attempt++) {
        if (waitpid(process, &status, WNOHANG) == process) return WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
        (void)usleep(LIFE_PAUSE_US);
    }
    return LIFE_NOT_ENDED;
}

int32_t life_stop(void) {
    if (kill(process, SIGTERM) != 0) return LIFE_NOT_ENDED;
    return life_ended();
}

void life_kill(void) {
    (void)kill(process, SIGKILL);
    (void)life_ended();
}
