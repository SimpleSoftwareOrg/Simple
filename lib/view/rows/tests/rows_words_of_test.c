#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"

enum {
    PAIR_OUTER = 1,
    PAIR_INNER = 2
};

static rows_field words_of_field(const char *name, uint16_t shape, uint8_t key, uint8_t kind) {
    return (rows_field){
        .name = name,
        .shape = shape,
        .key = key,
        .kind = kind,
        .rank = ROWS_RANK_ALWAYS,
        .class = ROWS_CLASS_MONEY,
        .label = "Price",
    };
}

static bool words_of_table_sound(const rows_field *fields, uint16_t count, bool with_list) {
    static const rows_list inner_list = {.name = "items", .shape = PAIR_INNER, .parent = PAIR_OUTER};
    rows_table table = {
        .columns = fields,
        .lists = with_list ? &inner_list : NULL,
        .shape = PAIR_OUTER,
        .column_count = count,
        .list_count = with_list ? 1 : 0,
    };
    return rows_table_sound(&table);
}

static void t_words_of_sound_pair_and_zero(ctest_t *test) {
    static const uint8_t valid_targets[] = {
        ROWS_COLUMN_NUMBER, ROWS_COLUMN_MONEY, ROWS_COLUMN_DAY,
        ROWS_COLUMN_MOMENT, ROWS_COLUMN_CLOCK, ROWS_COLUMN_STATE,
    };
    for (size_t index = 0; index < sizeof valid_targets / sizeof valid_targets[0]; index++) {
        rows_field fields[2] = {
            words_of_field("price", PAIR_OUTER, 7, valid_targets[index]),
            words_of_field("price_words", PAIR_OUTER, 8, ROWS_COLUMN_WORDS),
        };
        CHECK(test, words_of_table_sound(fields, 2, false));
        fields[1].words_of = 7;
        CHECK(test, words_of_table_sound(fields, 2, false));
    }
}

static void t_words_of_requires_words_column(ctest_t *test) {
    for (uint8_t kind = ROWS_COLUMN_WORDS; kind <= ROWS_COLUMN_LINK; kind++) {
        rows_field fields[2] = {
            words_of_field("price", PAIR_OUTER, 7, ROWS_COLUMN_MONEY),
            words_of_field("price_other", PAIR_OUTER, 8, kind),
        };
        fields[1].words_of = 7;
        CHECK_EQ_U64(test, words_of_table_sound(fields, 2, false), kind == ROWS_COLUMN_WORDS);
    }
}

static void t_words_of_target_must_exist_and_differ(ctest_t *test) {
    rows_field missing[2] = {
        words_of_field("price", PAIR_OUTER, 7, ROWS_COLUMN_MONEY),
        words_of_field("price_words", PAIR_OUTER, 8, ROWS_COLUMN_WORDS),
    };
    missing[1].words_of = 9;
    CHECK(test, !words_of_table_sound(missing, 2, false));
    rows_field self_ref[1] = {
        words_of_field("price_words", PAIR_OUTER, 8, ROWS_COLUMN_WORDS),
    };
    self_ref[0].words_of = 8;
    CHECK(test, !words_of_table_sound(self_ref, 1, false));
}

static void t_words_of_rejects_non_value_targets(ctest_t *test) {
    static const uint8_t bad_targets[] = {
        ROWS_COLUMN_WORDS, ROWS_COLUMN_IDENTITY, ROWS_COLUMN_LINK,
        ROWS_COLUMN_SWITCH, ROWS_COLUMN_PICTURE,
    };
    for (size_t index = 0; index < sizeof bad_targets / sizeof bad_targets[0]; index++) {
        rows_field fields[2] = {
            words_of_field("target", PAIR_OUTER, 7, bad_targets[index]),
            words_of_field("target_words", PAIR_OUTER, 8, ROWS_COLUMN_WORDS),
        };
        fields[1].words_of = 7;
        CHECK(test, !words_of_table_sound(fields, 2, false));
    }
}

static void t_words_of_rejects_chain(ctest_t *test) {
    rows_field fields[3] = {
        words_of_field("price", PAIR_OUTER, 7, ROWS_COLUMN_MONEY),
        words_of_field("price_words", PAIR_OUTER, 8, ROWS_COLUMN_WORDS),
        words_of_field("price_more", PAIR_OUTER, 9, ROWS_COLUMN_WORDS),
    };
    fields[1].words_of = 7;
    fields[2].words_of = 8;
    CHECK(test, !words_of_table_sound(fields, 3, false));
}

static void t_words_of_requires_same_label_and_class(ctest_t *test) {
    rows_field diff_label[2] = {
        words_of_field("price", PAIR_OUTER, 7, ROWS_COLUMN_MONEY),
        words_of_field("price_words", PAIR_OUTER, 8, ROWS_COLUMN_WORDS),
    };
    diff_label[1].words_of = 7;
    diff_label[1].label = "Cost";
    CHECK(test, !words_of_table_sound(diff_label, 2, false));
    rows_field diff_class[2] = {
        words_of_field("price", PAIR_OUTER, 7, ROWS_COLUMN_MONEY),
        words_of_field("price_words", PAIR_OUTER, 8, ROWS_COLUMN_WORDS),
    };
    diff_class[1].words_of = 7;
    diff_class[1].class = ROWS_CLASS_OPEN;
    CHECK(test, !words_of_table_sound(diff_class, 2, false));
    rows_field untold[2] = {
        words_of_field("price", PAIR_OUTER, 7, ROWS_COLUMN_MONEY),
        {.name = "price_words", .shape = PAIR_OUTER, .key = 8, .kind = ROWS_COLUMN_WORDS, .words_of = 7},
    };
    CHECK(test, !words_of_table_sound(untold, 2, false));
}

static void t_words_of_unique_per_shape(ctest_t *test) {
    rows_field duplicate[3] = {
        words_of_field("price", PAIR_OUTER, 7, ROWS_COLUMN_MONEY),
        words_of_field("price_words", PAIR_OUTER, 8, ROWS_COLUMN_WORDS),
        words_of_field("price_text", PAIR_OUTER, 9, ROWS_COLUMN_WORDS),
    };
    duplicate[1].words_of = 7;
    duplicate[2].words_of = 7;
    CHECK(test, !words_of_table_sound(duplicate, 3, false));
}

static void t_words_of_inner_list_and_separate_shapes(ctest_t *test) {
    rows_field fields[4] = {
        words_of_field("outer_price", PAIR_OUTER, 7, ROWS_COLUMN_MONEY),
        words_of_field("outer_words", PAIR_OUTER, 8, ROWS_COLUMN_WORDS),
        words_of_field("inner_price", PAIR_INNER, 7, ROWS_COLUMN_MONEY),
        words_of_field("inner_words", PAIR_INNER, 8, ROWS_COLUMN_WORDS),
    };
    fields[1].words_of = 7;
    fields[3].words_of = 7;
    CHECK(test, words_of_table_sound(fields, 4, true));
    rows_field cross_shape[2] = {
        words_of_field("outer_price", PAIR_OUTER, 7, ROWS_COLUMN_MONEY),
        words_of_field("inner_words", PAIR_INNER, 8, ROWS_COLUMN_WORDS),
    };
    cross_shape[1].words_of = 7;
    CHECK(test, !words_of_table_sound(cross_shape, 2, true));
}

CTEST_SUITE("rows_words_of",
            {"sound_pair_and_zero", t_words_of_sound_pair_and_zero},
            {"requires_words_column", t_words_of_requires_words_column},
            {"target_must_exist_and_differ", t_words_of_target_must_exist_and_differ},
            {"rejects_non_value_targets", t_words_of_rejects_non_value_targets},
            {"rejects_chain", t_words_of_rejects_chain},
            {"requires_same_label_and_class", t_words_of_requires_same_label_and_class},
            {"unique_per_shape", t_words_of_unique_per_shape},
            {"inner_list_and_separate_shapes", t_words_of_inner_list_and_separate_shapes})
