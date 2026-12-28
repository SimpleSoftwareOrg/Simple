#include <poll.h>
#include <stdio.h>
#include <string.h>

#include "lib/drv/keystore/keystore.h"
#include "lib/io/posix_clock/posix_clock.h"

enum { LINE_BYTES = 256, WORDS = 4, NUMBER_DIGITS = 6 };

static const char *const outcome_words[] = {"ok", "locked", "absent", "refused", "unreachable", "bad answer"};
static const char *const state_words[] = {"not known", "open", "locked", "away", "refuses us"};

static const keybook_rule try_rules[] = {
    {.number = 1, .name = "MADE_UP_BOT", .host_count = 1, .hosts = {"one.example"}, .form = KEYBOOK_FORM_BOT_TOKEN,
     .service = "One", .title = "Key", .hint = ""},
    {.number = 2, .name = "MADE_UP_GONE", .host_count = 1, .hosts = {"one.example"}, .form = KEYBOOK_FORM_BOT_TOKEN,
     .service = "One", .title = "Key", .hint = ""},
    {.number = 3, .name = "MADE_UP_OTHER", .host_count = 1, .hosts = {"one.example"}, .form = KEYBOOK_FORM_BOT_TOKEN,
     .service = "One", .title = "Key", .hint = ""}};

static keystore try_store;
static evhost try_host;
static posix_clock_t try_clock;
static char value_bytes[KEYSTORE_VALUE_MAX + 1];
static core_buf_t value;
static char role_line[LINE_BYTES];
static char secret_line[LINE_BYTES];
static char order_line[LINE_BYTES];

static bool read_line(char line[LINE_BYTES]) {
    size_t len;
    if (fgets(line, LINE_BYTES, stdin) == NULL) return false;
    len = strlen(line);
    if (len > 0 && line[len - 1u] == '\n') line[len - 1u] = '\0';
    return true;
}

static uint32_t split(char *line, char *words[WORDS]) {
    uint32_t count = 0;
    char *next = line;
    while (*next != '\0' && count < WORDS) {
        words[count] = next;
        count++;
        next += strcspn(next, " ");
        if (*next == '\0') break;
        *next = '\0';
        next++;
    }
    return count;
}

static uint32_t number_of(const char *text) {
    uint32_t number = 0;
    for (size_t index = 0; index < NUMBER_DIGITS; index++) {
        uint32_t digit = (unsigned char)text[index];
        if (digit < '0' || digit > '9') break;
        number = number * 10u + (digit - '0');
    }
    return number;
}

static uint64_t now_ms(void) {
    ports_clock_t clock = posix_clock_port(&try_clock);
    return clock.ops->now_ms(clock.ctx);
}

static void forget_value(void) {
    memset(value_bytes, 0, sizeof value_bytes);
    (void)core_buf_init(&value, value_bytes, sizeof value_bytes);
}

static keystore_rc fetch_one(const char *name, const char *host) {
    keystore_ask ask = {.name = core_str_from_cstr(name), .host = core_str_from_cstr(host)};
    forget_value();
    return keystore_fetch(&try_store, &ask, &value);
}

static void fetch(const char *name, const char *host, const char *wanted) {
    keystore_rc result = fetch_one(name, host);
    bool same = wanted != NULL && core_str_eq(core_buf_str(&value), core_str_from_cstr(wanted));
    forget_value();
    (void)printf("%s%s\n", outcome_words[result], wanted == NULL ? "" : same ? ", as put in" : ", NOT as put in");
}

static void count(uint32_t rounds) {
    uint32_t good = 0;
    for (uint32_t round = 0; round < rounds; round++) {
        if (fetch_one(try_rules[0].name, try_rules[0].hosts[0]) == KEYSTORE_OK) good++;
        forget_value();
    }
    (void)printf("%u of %u ok\n", good, rounds);
}

static uint32_t show_picture(const keystore_news *news, unsigned char *bytes, uint32_t capacity) {
    (void)bytes;
    (void)capacity;
    (void)printf("told: %s", state_words[news->state]);
    for (size_t row = 0; row < sizeof try_rules / sizeof try_rules[0]; row++) {
        (void)printf(" %u/%u", (unsigned)news->keys[row].held, news->keys[row].version);
    }
    (void)printf("\n");
    return 0;
}

static void watch(uint32_t seconds) {
    uint64_t end = now_ms() + seconds * 1000u;
    drv port = keystore_driver(&try_store);
    while (now_ms() < end) {
        drv_turn turn = {.wait_ms = 0, .accept = true};
        uint32_t idle;
        port.turn(port.self, &turn);
        idle = port.idle_ms(port.self);
        if (idle > 0) (void)poll(NULL, 0, idle < 100u ? (int)idle : 100);
    }
}

static void obey(char *line) {
    char *words[WORDS] = {NULL};
    uint32_t given = split(line, words);
    if (given >= 3 && strcmp(words[0], "fetch") == 0) fetch(words[1], words[2], words[3]);
    else if (given == 2 && strcmp(words[0], "count") == 0) count(number_of(words[1]));
    else if (given == 2 && strcmp(words[0], "watch") == 0) watch(number_of(words[1]));
    else (void)printf("orders: fetch NAME HOST [VALUE], count NUMBER, watch SECONDS\n");
    (void)fflush(stdout);
}

static bool start(const char *socket) {
    keystore_config config = {.host = &try_host, .sys = &punix_sys_libc, .rules = try_rules};
    if (!posix_clock_init_real(&try_clock)) return false;
    config.mono = posix_clock_port(&try_clock);
    config.wall = posix_wall_port(&try_clock);
    config.socket = core_str_from_cstr(socket);
    config.folder = core_str_from_cstr("posting");
    config.role = core_str_from_cstr(role_line);
    config.secret = core_str_from_cstr(secret_line);
    config.rule_count = sizeof try_rules / sizeof try_rules[0];
    config.events.write = show_picture;
    return keystore_init(&try_store, &config);
}

int main(int argc, char **argv) {
    if (argc != 2 || !read_line(role_line) || !read_line(secret_line) || !start(argv[1])) {
        (void)fprintf(stderr, "usage: keystore_try SOCKET; the first two lines of the input are the role and its secret\n");
        return 2;
    }
    while (read_line(order_line)) obey(order_line);
    keystore_wipe(&try_store);
    return 0;
}
