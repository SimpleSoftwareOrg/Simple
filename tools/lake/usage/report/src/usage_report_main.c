#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/lake/usage/report/usage_report.h"

enum { USAGE_REPORT_TEXT_BYTES = USAGE_GROUPS * USAGE_GROUP_LINE_BYTES + 1, USAGE_REPORT_STATE_MODE = 0700 };

static usage_prices report_prices;
static usage_owners report_owners;
static slotindex report_index;
static usage_group report_groups[USAGE_GROUPS];
static char report_text[USAGE_REPORT_TEXT_BYTES];
static usage_report report_now;
static posix_fs_t report_state;

static usage_report_rc read_prices(const char *path) {
    FILE *stream = fopen(path, "rb");
    core_str_t text = {report_text, 0};
    usage_prices_rc result;
    int failed;
    if (stream == NULL) return USAGE_REPORT_TABLE;
    text.len = fread(report_text, 1, sizeof report_text, stream);
    failed = ferror(stream);
    if (fclose(stream) != 0 || failed != 0) return USAGE_REPORT_TABLE;
    result = usage_prices_read(&report_prices, text);
    if (result == USAGE_PRICES_OK) return USAGE_REPORT_OK;
    return result == USAGE_PRICES_FULL ? USAGE_REPORT_FULL : USAGE_REPORT_TABLE;
}

static usage_report_rc report_on(const char *directory) {
    usage_report_rc result;
    if (posix_fs_open(&report_state, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){directory, USAGE_REPORT_STATE_MODE}) != PORTS_KFS_OK) {
        return USAGE_REPORT_OUTPUT;
    }
    report_now.state = posix_fs_port(&report_state);
    report_now.prices = &report_prices;
    report_now.owners = &report_owners;
    report_now.index = &report_index;
    report_now.groups = report_groups;
    report_now.capacity = USAGE_GROUPS;
    report_now.text = report_text;
    report_now.text_bytes = sizeof report_text;
    result = usage_report_run(&report_now);
    posix_fs_close(&report_state);
    return result;
}

int main(int count, char **arguments) {
    static const char *const reasons[] = {
        "done", "bad arguments", "the prices or owners.tsv cannot be read, are not valid or not in order",
        "answers.tsv is damaged or cannot be read", "", "a limit is full or a sum is too large", "tokens.tsv cannot be written"};
    usage_report_rc result;
    if (count != 3) {
        (void)fputs("usage: usage-report STATE_DIRECTORY PRICES\n", stderr);
        return USAGE_REPORT_USAGE;
    }
    result = read_prices(arguments[2]);
    if (result == USAGE_REPORT_OK) result = report_on(arguments[1]);
    if (result == USAGE_REPORT_OK) return 0;
    (void)fprintf(stderr, "usage-report: %s; tokens.tsv is as before\n", reasons[result]);
    if (result == USAGE_REPORT_TABLE) (void)fprintf(stderr, "usage-report: prices line %" PRIu32 ", owners line %" PRIu32 "\n",
                                                    report_prices.line, report_owners.line);
    return (int)result;
}
