#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "tools/nodelab/nodewire.h"
#include "tools/nodelab/tests/wirekit.h"

typedef struct program {
    pid_t child;
    int32_t output;
    int32_t errors;
    char line[128];
} program;

static program wire;

static void run_child(char **words, int32_t count, const int out[2], const int bad[2]) {
    (void)dup2(out[1], STDOUT_FILENO);
    (void)dup2(bad[1], STDERR_FILENO);
    _exit(nodewire_main(count, words));
}

static void start(ctest_t *test, char **words, int32_t count) {
    int out[2];
    int bad[2];
    CHECK(test, pipe(out) == 0 && pipe(bad) == 0);
    wire.child = fork();
    if (wire.child == 0) {
        run_child(words, count, out, bad);
    }
    (void)close(out[1]);
    (void)close(bad[1]);
    wire.output = out[0];
    wire.errors = bad[0];
}

static bool read_line(int32_t from) {
    size_t len = 0;
    while (len < sizeof wire.line - 1 && read(from, wire.line + len, 1) == 1) {
        len++;
        if (wire.line[len - 1] == '\n') {
            break;
        }
    }
    wire.line[len] = '\0';
    return len > 0;
}

static void check_end(ctest_t *test, int32_t code, const char *words) {
    int32_t status = 0;
    CHECK(test, read_line(wire.errors));
    CHECK_EQ_STR(test, wire.line, words);
    CHECK_EQ_I64(test, waitpid(wire.child, &status, 0), wire.child);
    CHECK(test, WIFEXITED(status) && WEXITSTATUS(status) == code);
}

static void check_line(ctest_t *test, const char *words) {
    CHECK(test, read_line(wire.output));
    CHECK_EQ_STR(test, wire.line, words);
}

static void write_rules(ctest_t *test, const char *text) {
    FILE *file = fopen("new", "w");
    CHECK(test, file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
    CHECK_EQ_I64(test, rename("new", "rules"), 0);
}

static uint16_t port_of_program(ctest_t *test) {
    CHECK(test, read_line(wire.output));
    CHECK(test, strncmp(wire.line, "listening ", 10) == 0);
    return (uint16_t)strtoul(wire.line + 10, NULL, 10);
}

static void t_a_bad_rule_is_named_with_its_line(ctest_t *test) {
    char *words[] = {"nodewire", "127.0.0.1", "0", "head", "rules"};
    kit_enter(test);
    kit_listen(test, 4);
    start(test, words, 5);
    int32_t node = kit_dial(test, 2, port_of_program(test));
    check_line(test, "open 2 1\n");
    write_rules(test, "2 from break 3\n");
    check_line(test, "rule 2 from break 3\n");
    CHECK_EQ_U64(test, kit_give(node, "four", 4), 4);
    check_line(test, "closed 2 1 break dropped=1\n");
    CHECK_EQ_I64(test, unlink("rules"), 0);
    check_line(test, "rule 2 from none 0\n");
    write_rules(test, "2 into hold\n3 into rest\n");
    check_end(test, 1, "nodewire: line 2 of the rules cannot be read\n");
    CHECK(test, unlink("rules") == 0 && unlink("head") == 0);
    kit_leave(test);
}

static void t_odd_words_are_refused(ctest_t *test) {
    char *few[] = {"nodewire", "127.0.0.1", "0", "head"};
    char *port[] = {"nodewire", "127.0.0.1", "65536", "head", "rules"};
    char *address[] = {"nodewire", "localhost", "0", "head", "rules"};
    char *folder[] = {"nodewire", "127.0.0.1", "0", "head", "/"};
    start(test, few, 4);
    check_end(test, 2, "nodewire: ADDRESS PORT SOCKET RULES\n");
    start(test, port, 5);
    check_end(test, 2, "nodewire: ADDRESS PORT SOCKET RULES\n");
    start(test, address, 5);
    check_end(test, 2, "nodewire: cannot listen there\n");
    start(test, folder, 5);
    check_end(test, 1, "nodewire: the rules cannot be read, or are too long\n");
}

CTEST_SUITE("nodewire",
            {"a_bad_rule_is_named_with_its_line", t_a_bad_rule_is_named_with_its_line},
            {"odd_words_are_refused", t_odd_words_are_refused})
