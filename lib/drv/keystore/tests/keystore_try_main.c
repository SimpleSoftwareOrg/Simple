#include <poll.h>
#include <stdio.h>
#include <string.h>

#include "lib/drv/keystore/tests/kit.h"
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

static posix_clock_t try_clock;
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
    for (char *at = line; *at != '\0' && count < WORDS;) {
        words[count] = at;
        count++;
        while (*at != ' ' && *at != '\0') at++;
        if (*at == ' ') {
            *at = '\0';
            at++;
        }
    }
    return count;
}

static uint32_t number_of(const char *text) {
    uint32_t number = 0;
    for (size_t index = 0; index < NUMBER_DIGITS && text[index] >= '0' && text[index] <= '9'; index++) {
        number = number * 10u + (uint32_t)(text[index] - '0');
    }
    return number;
}

static uint64_t now_ms(void) {
    ports_clock_t clock = posix_clock_port(&try_clock);
    return clock.ops->now_ms(clock.ctx);
}

static void fetch(const char *name, const char *host, const char *wanted) {
    keystore_rc result = kit_fetch(name, host);
    bool same = wanted != NULL && core_str_eq(kit_fetched(), core_str_from_cstr(wanted));
    kit_forget_fetched();
    (void)printf("%s%s\n", outcome_words[result], wanted == NULL ? "" : same ? ", as put in" : ", NOT as put in");
}

static void count(uint32_t rounds) {
    uint32_t good = 0;
    for (uint32_t round = 0; round < rounds; round++) {
        if (kit_fetch(try_rules[0].name, try_rules[0].hosts[0]) == KEYSTORE_OK) good++;
        kit_forget_fetched();
    }
    (void)printf("%u of %u ok\n", good, rounds);
}

static void show_picture(const kit_picture *picture) {
    (void)printf("told: %s", state_words[picture->state]);
    for (size_t row = 0; row < sizeof try_rules / sizeof try_rules[0]; row++) {
        (void)printf(" %u/%u", picture->held[row], picture->version[row]);
    }
    (void)printf("\n");
}

static void watch(uint32_t seconds) {
    uint64_t end = now_ms() + seconds * 1000u;
    drv port = keystore_driver(&kit_keystore);
    while (now_ms() < end) {
        uint32_t before = kit_folded.count;
        uint32_t idle;
        kit_turn();
        if (kit_folded.count != before) show_picture(kit_last());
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
    keystore_config config;
    if (!kit_start() || !posix_clock_init_real(&try_clock)) return false;
    config = kit_config();
    config.sys = &punix_sys_libc;
    config.sys_context = NULL;
    config.mono = posix_clock_port(&try_clock);
    config.wall = posix_wall_port(&try_clock);
    config.socket = core_str_from_cstr(socket);
    config.role = core_str_from_cstr(role_line);
    config.secret = core_str_from_cstr(secret_line);
    config.rules = try_rules;
    config.rule_count = sizeof try_rules / sizeof try_rules[0];
    return keystore_init(&kit_keystore, &config);
}

int main(int argc, char **argv) {
    if (argc != 2 || !read_line(role_line) || !read_line(secret_line) || !start(argv[1])) {
        (void)fprintf(stderr, "usage: keystore_try SOCKET; the first two lines of the input are the role and its secret\n");
        return 2;
    }
    while (read_line(order_line)) obey(order_line);
    keystore_wipe(&kit_keystore);
    return 0;
}
