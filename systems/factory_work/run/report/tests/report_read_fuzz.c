#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_work/run/report/report.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_rows(const report *got) {
    for (size_t index = 0; index < REPORT_CHECKS; index++) {
        const report_check *row = &got->rows[index];
        require(row->len <= REPORT_COMMAND && row->result <= REPORT_OTHER);
        for (size_t spot = 0; spot < row->len; spot++) {
            require(row->command[spot] >= 0x20 && row->command[spot] <= 0x7e && strchr("`~@#", row->command[spot]) == NULL);
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static report_reader reader;
    static report got;
    static report again;
    char text[REPORT_LINE];
    bool read = report_read(&reader, data, size, &got);
    require(report_read(&reader, data, size, &again) == read && memcmp(&got, &again, sizeof got) == 0);
    require(got.passed + got.failed <= got.checks);
    require(got.reserved == 0u && got.met + got.not_met + got.not_checked <= size);
    check_rows(&got);
    require(report_line(&got, text, sizeof text) > 0u);
    return 0;
}
