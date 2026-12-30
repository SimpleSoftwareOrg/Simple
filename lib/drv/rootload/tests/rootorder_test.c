#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootload/rootorder.h"

static const char GOOD[] = "order 1\nnumber 17\ndigest 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";

static bool taken(const char *text) {
    rootorder order;
    return rootorder_read(core_str_from_cstr(text), &order);
}

static void t_a_whole_order_gives_its_number_and_the_name_of_the_file(ctest_t *test) {
    static const uint8_t start[] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef};
    rootorder order;
    CHECK(test, rootorder_read(core_str_from_cstr(GOOD), &order));
    CHECK_EQ_U64(test, order.number, 17);
    CHECK_EQ_MEM(test, order.digest, sizeof start, start, sizeof start);
    CHECK_EQ_STR(test, order.name, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef.so");
}

static void t_a_cut_order_is_refused_at_every_length(ctest_t *test) {
    rootorder order;
    for (size_t length = 0; length < sizeof GOOD - 1u; length++) {
        CHECK(test, !rootorder_read((core_str_t){GOOD, length}, &order));
    }
}

static void t_another_form_is_refused(ctest_t *test) {
    static const char *const bad[] = {
        "order 2\nnumber 17\ndigest 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n",
        "order 1\nnumber 0\ndigest 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n",
        "order 1\nnumber 017\ndigest 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n",
        "order 1\nnumber -1\ndigest 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n",
        "order 1\nnumber 18446744073709551616\ndigest 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n",
        "order 1\nnumber 17\ndigest 0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF\n",
        "order 1\nnumber 17\ndigest 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0\n",
        "order 1\nnumber 17\ndigest 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcde/\n",
        "order 1\nnumber 17\ndigest 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n\n",
    };
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, !taken(bad[index]));
}

CTEST_SUITE("rootorder",
            {"a_whole_order_gives_its_number_and_the_name_of_the_file", t_a_whole_order_gives_its_number_and_the_name_of_the_file},
            {"a_cut_order_is_refused_at_every_length", t_a_cut_order_is_refused_at_every_length},
            {"another_form_is_refused", t_another_form_is_refused})
