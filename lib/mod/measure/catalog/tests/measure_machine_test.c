#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/hwline/hwline.h"
#include "lib/mod/measure/catalog/measure_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct full_record {
    measure_machine fixed;
    measure_figure figures[HWLINE_VALUES + 1];
} full_record;

static hwline line;
static full_record record;

static uint32_t bytes_of(uint32_t figures) {
    return (uint32_t)(sizeof record.fixed + figures * sizeof record.figures[0]);
}

static evcat_validity verdict(uint32_t length) {
    const unsigned char *payload = (const unsigned char *)&record;
    evcat_validity layout = evcat_layout(&measure_machine_entry, payload, length);
    return layout != EVCAT_VALID ? layout : evcat_values(&measure_machine_entry, payload, length);
}

static void fill(void) {
    memset(&record, 0, sizeof record);
    line.span_ms = 1000;
    line.seen = 1;
    line.fold = HWLINE_FOLD_ONE;
    record.fixed = (measure_machine){.source = 1, .span_ms = line.span_ms, .seen = line.seen, .fold = (uint8_t)line.fold};
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        line.value[column] = INT64_MAX - column;
        record.fixed.known |= UINT64_C(1) << column;
        record.figures[column].figure = line.value[column];
    }
    record.fixed.count = HWLINE_VALUES;
}

static void t_all_53_columns_of_an_hwline_fit(ctest_t *test) {
    fill();
    CHECK_EQ_U64(test, HWLINE_VALUES, MEASURE_FIGURES_MOST);
    CHECK_EQ_U64(test, record.fixed.known, 9007199254740991);
    CHECK_EQ_I64(test, verdict(bytes_of(HWLINE_VALUES)), EVCAT_VALID);
    CHECK_EQ_I64(test, record.figures[HWLINE_DISK1_HEAT].figure, INT64_MAX - 52);
    CHECK_EQ_I64(test, verdict(bytes_of(HWLINE_VALUES + 1)), EVCAT_LONG);
}

static void t_a_mask_with_a_bit_above_52_is_refused(ctest_t *test) {
    for (uint32_t bit = 0; bit < 64; bit++) {
        fill();
        record.fixed.known = UINT64_C(1) << bit;
        record.fixed.count = 1;
        CHECK_EQ_I64(test, verdict(bytes_of(1)), bit <= 52 ? EVCAT_VALID : EVCAT_OUT_OF_RANGE);
    }
}

static void t_an_unknown_figure_cannot_be_written_as_a_number(ctest_t *test) {
    fill();
    record.figures[HWLINE_CPU_HEAT].figure = HWLINE_UNKNOWN;
    CHECK_EQ_I64(test, verdict(bytes_of(HWLINE_VALUES)), EVCAT_OUT_OF_RANGE);
}

static void t_the_count_is_the_number_of_figures(ctest_t *test) {
    fill();
    CHECK_EQ_I64(test, verdict(bytes_of(HWLINE_VALUES - 1)), EVCAT_TAIL_MISMATCH);
    record.fixed.count = HWLINE_VALUES + 1;
    CHECK_EQ_I64(test, verdict(bytes_of(HWLINE_VALUES)), EVCAT_TAIL_MISMATCH);
    record.fixed.count = 0;
    record.fixed.known = 0;
    CHECK_EQ_I64(test, verdict(bytes_of(0)), EVCAT_VALID);
}

static void t_the_folds_are_those_of_hwline(ctest_t *test) {
    CHECK_EQ_I64(test, MEASURE_FOLD_ONE, HWLINE_FOLD_ONE);
    CHECK_EQ_I64(test, MEASURE_FOLD_MEAN, HWLINE_FOLD_MEAN);
    CHECK_EQ_I64(test, MEASURE_FOLD_MIN, HWLINE_FOLD_MIN);
    CHECK_EQ_I64(test, MEASURE_FOLD_MAX, HWLINE_FOLD_MAX);
}

CTEST_SUITE("measure_machine",
            {"all_53_columns_of_an_hwline_fit", t_all_53_columns_of_an_hwline_fit},
            {"a_mask_with_a_bit_above_52_is_refused", t_a_mask_with_a_bit_above_52_is_refused},
            {"an_unknown_figure_cannot_be_written_as_a_number", t_an_unknown_figure_cannot_be_written_as_a_number},
            {"the_count_is_the_number_of_figures", t_the_count_is_the_number_of_figures},
            {"the_folds_are_those_of_hwline", t_the_folds_are_those_of_hwline})
