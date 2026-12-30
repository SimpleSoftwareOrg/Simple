#include "apps/demo/host/tests/life.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/ptrace.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/demo/host/demo_rooms.h"
#include "apps/demo/host/tests/order_kit.h"
#include "lib/drv/rootload/rootload.h"

extern int32_t usleep(uint32_t micros);
extern int32_t kill(pid_t process, int32_t signal_number);

enum { LIFE_PATH = 1500, LIFE_SAID = 65536, LIFE_WORDS = 12, LIFE_REQUEST = 4096, LIFE_PAUSE_US = 10000, DESCRIPTORS = 64 };
enum { LIFE_FILE = 4194304, LIFE_STATUS = 512, LIFE_IDLE_LOOKS = 400, LIFE_IDLE_ANSWER_LOOKS = 800 };

typedef struct patience {
    uint64_t worked;
    uint32_t idle;
    uint32_t most;
} patience;


static const char TOKEN[] = "made-up-credential-for-tests-0001";
const char life_hello[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-03-26\","
                          "\"capabilities\":{},\"clientInfo\":{\"name\":\"sample\",\"version\":\"1.0\"}}}";

static const char LOCAL[] = "ACCESS_MODE=local\nACCESS_LOCAL_TOKEN=made-up-credential-for-tests-0001\n";
const char *life_access = LOCAL;

static char said[LIFE_SAID];
static char said_path[LIFE_PATH];
static bool over;
static int32_t ended_with;
static char data_path[LIFE_PATH];
static char credentials[LIFE_PATH];
static char port_text[16];
static char request[LIFE_REQUEST];
static char rest[LIFE_REQUEST];
static size_t half;
static uint16_t port;
static pid_t process;
static uint32_t rest_ms;

static struct sockaddr here(uint16_t wanted) {
    struct sockaddr_in place;
    struct sockaddr plain;
    memset(&place, 0, sizeof place);
    place.sin_family = AF_INET;
    place.sin_port = htons(wanted);
    place.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    memcpy(&plain, &place, sizeof plain);
    return plain;
}

uint16_t life_free_port(void) {
    struct sockaddr plain = here(0);
    struct sockaddr_in place;
    socklen_t size = sizeof plain;
    int descriptor = socket(AF_INET, SOCK_STREAM, 0);
    bool found = descriptor >= 0 && bind(descriptor, &plain, sizeof plain) == 0 && getsockname(descriptor, &plain, &size) == 0;
    if (descriptor >= 0) (void)close(descriptor);
    memcpy(&place, &plain, sizeof place);
    return found ? ntohs(place.sin_port) : 0;
}

static bool take_port(void) {
    port = life_free_port();
    (void)snprintf(port_text, sizeof port_text, "%u", port);
    return port != 0;
}

int32_t life_hold_port(void) {
    const struct sockaddr place = here(port);
    const int32_t held = socket(AF_INET, SOCK_STREAM, 0);
    const int32_t again = 1;
    if (held < 0 || setsockopt(held, SOL_SOCKET, SO_REUSEADDR, &again, sizeof again) != 0) return -1;
    return bind(held, &place, sizeof place) == 0 && listen(held, 1) == 0 ? held : -1;
}

void life_rests(uint32_t milliseconds) {
    rest_ms = milliseconds;
}

static bool lay(void) {
    FILE *file;
    (void)snprintf(said_path, sizeof said_path, "%s/said", order_kit_folder);
    (void)snprintf(data_path, sizeof data_path, "%s/data", order_kit_folder);
    (void)snprintf(credentials, sizeof credentials, "%s/credentials", order_kit_folder);
    (void)mkdir(data_path, 0700);
    if (access(credentials, F_OK) == 0) return true;
    file = fopen(credentials, "wb");
    if (file == NULL) return false;
    bool whole = fputs(life_access, file) >= 0;
    return fclose(file) == 0 && whole && chmod(credentials, 0600) == 0;
}

static void leave_what_the_test_holds(void) {
    for (int descriptor = STDERR_FILENO + 1; descriptor < DESCRIPTORS; descriptor++) {
        if (close(descriptor) != 0) continue;
    }
}

static void serve(void) {
    static char program[] = "demo_host";
    static char serve_word[] = "serve";
    static char folder_flag[] = "--app-dir";
    static char dir_flag[] = "--dir";
    static char port_flag[] = "--port";
    static char credentials_flag[] = "--credentials";
    const rootload_host host = {.program = program, .rest_ms = rest_ms, .rooms = demo_rooms, .pages = demo_room_pages, .page_rooms = demo_page_rooms,
                                .own_folder_allowed = true, .local_allowed = true};
    char *words[LIFE_WORDS] = {program, serve_word, folder_flag, order_kit_folder, dir_flag, data_path,
                               port_flag, port_text, credentials_flag, credentials};
    leave_what_the_test_holds();
    int descriptor = open(said_path, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (descriptor < 0 || dup2(descriptor, STDOUT_FILENO) < 0 || dup2(descriptor, STDERR_FILENO) < 0) _exit(99);
    _exit(rootload_main(&host, 10, words));
}

static bool ready_to_start(void) {
    if (!lay() || (port == 0 && !take_port())) return false;
    (void)unlink(said_path);
    over = false;
    return true;
}

bool life_start(void) {
    if (!ready_to_start()) return false;
    process = fork();
    if (process == 0) serve();
    return process > 0;
}

int32_t life_start_traced(void) {
    if (!ready_to_start()) return -1;
    process = fork();
    if (process == 0) {
        if (ptrace(PTRACE_TRACEME, 0, NULL, NULL) != 0 || kill(getpid(), SIGSTOP) != 0) _exit(98);
        serve();
    }
    return process;
}

static bool copy_file(const char *from, const char *into) {
    static char bytes[LIFE_FILE];
    static char paths[2][LIFE_PATH * 2];
    size_t length = 0;
    FILE *file;
    (void)snprintf(paths[0], sizeof paths[0], "%s/%s", order_kit_folder, from);
    (void)snprintf(paths[1], sizeof paths[1], "%s/%s", order_kit_folder, into);
    file = fopen(paths[0], "rb");
    if (file == NULL) return false;
    length = fread(bytes, 1, sizeof bytes, file);
    (void)fclose(file);
    (void)unlink(paths[1]);
    file = fopen(paths[1], "wb");
    if (file == NULL) return false;
    bool whole = fwrite(bytes, 1, length, file) == length;
    return fclose(file) == 0 && whole && length < sizeof bytes;
}

bool life_save(void) {
    return copy_file("data/events.raw", "events.kept") && copy_file("data/application", "application.kept");
}

bool life_restore(void) {
    static const char *const left[] = {"data/events.raw.cut", "data/application.try"};
    static char path[LIFE_PATH * 2];
    for (size_t index = 0; index < sizeof left / sizeof left[0]; index++) {
        (void)snprintf(path, sizeof path, "%s/%s", order_kit_folder, left[index]);
        (void)unlink(path);
    }
    return copy_file("events.kept", "data/events.raw") && copy_file("application.kept", "data/application");
}

const char *life_counter(const char *action, uint32_t counter) {
    static char body[LIFE_REQUEST];
    const char *amount = strcmp(action, "add") == 0 ? ",\"amount\":1" : "";
    (void)snprintf(body, sizeof body,
                   "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"counter\",\"arguments\":"
                   "{\"action\":\"%s\",\"counter\":%u%s}}}", action, counter, amount);
    return body;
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

void life_pause(uint32_t micros) {
    if (usleep(micros) != 0) return;
}

static const char *status_after_the_name(void) {
    static char path[LIFE_STATUS];
    static char text[LIFE_STATUS];
    size_t length;
    FILE *file;
    (void)snprintf(path, sizeof path, "/proc/%d/stat", process);
    file = fopen(path, "rb");
    if (file == NULL) return NULL;
    length = fread(text, 1, sizeof text - 1u, file);
    (void)fclose(file);
    text[length] = '\0';
    return strrchr(text, ')');
}

static bool at_work(uint64_t *worked) {
    unsigned long long user = 0;
    unsigned long long system = 0;
    char state = 'X';
    const char *rest_of_it = status_after_the_name();
    if (rest_of_it == NULL) return false;
    if (sscanf(rest_of_it, ") %c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %llu %llu", &state, &user, &system) != 3) return false;
    *worked = user + system;
    return state != 'S' && state != 'Z' && state != 'X';
}

static bool still_waits(patience *waited) {
    uint64_t worked = waited->worked;
    const bool works = at_work(&worked) || worked != waited->worked;
    waited->worked = worked;
    waited->idle = works ? 0 : waited->idle + 1u;
    return waited->idle < waited->most;
}

bool life_said(const char *text) {
    patience waited = {.most = LIFE_IDLE_LOOKS};
    while (strstr(life_words(), text) == NULL) {
        if (!still_waits(&waited)) return false;
        life_pause(LIFE_PAUSE_US);
    }
    return true;
}

static bool has_ended(void) {
    int status = 0;
    if (!over && waitpid(process, &status, WNOHANG) == process) {
        over = true;
        ended_with = WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
    }
    return over;
}

bool life_serves(void) {
    patience waited = {.most = LIFE_IDLE_LOOKS};
    while (still_waits(&waited)) {
        const bool ended = has_ended();
        if (strstr(life_words(), "\nready\n") != NULL) return true;
        if (ended) return false;
        life_pause(LIFE_PAUSE_US);
    }
    return false;
}

static int32_t write_request(const char *body) {
    return snprintf(request, sizeof request,
                    "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\n"
                    "Accept: application/json, text/event-stream\r\nCf-Access-Jwt-Assertion: %s\r\n"
                    "Content-Length: %zu\r\n\r\n%s", TOKEN, strlen(body), body);
}

int32_t life_connect(uint16_t wanted) {
    struct sockaddr place = here(wanted);
    struct timeval limit = {.tv_usec = LIFE_PAUSE_US};
    int32_t client = socket(AF_INET, SOCK_STREAM, 0);
    if (client < 0) return -1;
    (void)setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof limit);
    if (connect(client, &place, sizeof place) == 0) return client;
    (void)close(client);
    return -1;
}

static bool sent(int32_t client, const char *bytes, size_t size) {
    return client >= 0 && send(client, bytes, size, 0) == (ssize_t)size;
}

int32_t life_send(const char *body) {
    int32_t client = life_connect(port);
    int32_t size = write_request(body);
    if (size > 0 && sent(client, request, (size_t)size)) return client;
    if (client >= 0) (void)close(client);
    return -1;
}

int32_t life_send_half(const char *body) {
    int32_t client = life_connect(port);
    size_t size = write_request(body) > 0 ? strlen(request) : 0;
    half = size / 2u;
    memcpy(rest, request + half, size - half + 1u);
    return sent(client, request, half) ? client : -1;
}

bool life_send_rest(int32_t client) {
    return sent(client, rest, strlen(rest));
}

static ssize_t received(int32_t client, char *into, size_t room) {
    patience waited = {.most = LIFE_IDLE_ANSWER_LOOKS};
    ssize_t taken;
    do {
        errno = 0;
        taken = recv(client, into, room, 0);
    } while (taken < 0 && (errno == EAGAIN || errno == EINTR) && still_waits(&waited));
    return taken;
}

bool life_answer_of(int32_t client, life_answer *answer) {
    ssize_t taken = 1;
    memset(answer, 0, sizeof *answer);
    if (client < 0) return false;
    while (taken > 0 && answer->length + 1u < sizeof answer->text) {
        taken = received(client, answer->text + answer->length, sizeof answer->text - 1u - answer->length);
        if (taken > 0) answer->length += (size_t)taken;
    }
    (void)close(client);
    return taken == 0 && answer->length > 0;
}

bool life_ask(const char *body, life_answer *answer) {
    return life_answer_of(life_send(body), answer);
}

static void wait_for_the_end(void) {
    patience waited = {.most = LIFE_IDLE_LOOKS};
    while (!has_ended() && still_waits(&waited)) life_pause(LIFE_PAUSE_US);
}

int32_t life_ended(void) {
    wait_for_the_end();
    return over ? ended_with : LIFE_NOT_ENDED;
}

bool life_runs(void) {
    return !has_ended();
}

int32_t life_stop(void) {
    if (kill(process, SIGTERM) != 0) return LIFE_NOT_ENDED;
    return life_ended();
}

uint16_t life_port(void) {
    return port;
}

void life_kill(void) {
    if (kill(process, SIGKILL) == 0) wait_for_the_end();
}
