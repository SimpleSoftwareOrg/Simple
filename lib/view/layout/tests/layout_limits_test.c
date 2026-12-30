#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/layout/tests/layout_kit.h"

typedef struct edge {
    const char *last_good;
    const char *one_over;
    layout_rc reason;
} edge;

static const edge edges[] = {
    {"row(500:tabs(t0,t1,t2,t3,t4,t5,t6,t7),500:tabs(u0,u1,u2,u3,u4,u5,u6,u7))",
     "row(500:tabs(t0,t1,t2,t3,t4,t5,t6,t7),500:column(500:tabs(u0,u1,u2,u3,u4,u5,u6,u7),500:tabs(v0)))",
     LAYOUT_PANELS},
    {"tabs(a,b,c,d,e,f,g,h)",
     "tabs(a,b,c,d,e,f,g,h,i)",
     LAYOUT_TABS},
    {"row(125:tabs(p0),125:tabs(p1),125:tabs(p2),125:tabs(p3),125:tabs(p4),125:tabs(p5),125:tabs(p6),125:t"
     "abs(p7))",
     "row(111:tabs(p0),111:tabs(p1),111:tabs(p2),111:tabs(p3),111:tabs(p4),111:tabs(p5),111:tabs(p6),111:t"
     "abs(p7),112:tabs(p8))",
     LAYOUT_GROUPS},
    {"row(500:column(500:row(500:column(500:tabs(a),500:tabs(b)),500:column(500:tabs(c),500:tabs(d))),500:"
     "row(500:column(500:tabs(e),500:tabs(f)),500:tabs(g))),500:tabs(h))",
     "row(500:column(500:row(500:column(500:tabs(a),500:tabs(b)),500:column(500:tabs(c),500:tabs(d))),500:"
     "row(500:column(500:tabs(e),500:tabs(f)),500:column(500:tabs(g),500:tabs(h)))),500:tabs(i))",
     LAYOUT_SPLITS},
    {"row(500:column(500:row(500:column(500:tabs(a),500:tabs(b)),500:tabs(c)),500:tabs(d)),500:tabs(e))",
     "row(500:column(500:row(500:column(500:row(500:tabs(a),500:tabs(b)),500:tabs(c)),500:tabs(d)),500:tab"
     "s(e)),500:tabs(f))",
     LAYOUT_DEPTH},
    {"tiles(1:a,1:b,1:c,1:d,1:e,1:f,1:g,1:h)", "tiles(1:a,1:b,1:c,1:d,1:e,1:f,1:g,1:h,1:i)", LAYOUT_TABS},
    {"tiles(4:a)", "tiles(5:a)", LAYOUT_COLUMNS},
    {"tiles(1:a)", "tiles(0:a)", LAYOUT_COLUMNS},
    {"left(160:tabs(a));tabs(b)", "left(159:tabs(a));tabs(b)", LAYOUT_SIZE},
    {"right(-960:tabs(a));tabs(b)", "right(-961:tabs(a));tabs(b)", LAYOUT_SIZE},
    {"left(280:tabs(a));right(280:tabs(b));bottom(220:tabs(c));row(200:tabs(d),200:tabs(e),200:tabs(f),200:tabs(g),200:tabs(h))",
     "left(280:tabs(a));right(280:tabs(b));bottom(220:row(500:tabs(c),500:tabs(i)));row(200:tabs(d),200:tabs(e),200:tabs(f),200:tabs(g"
     "),200:tabs(h))",
     LAYOUT_GROUPS},
    {"tabs(abcdefghijklmnopqrstuvwx)", "tabs(abcdefghijklmnopqrstuvwxy)", LAYOUT_NAME},
};

static const char longest_without_phone[] =
    "column(500:row(500:column(500:tiles(1:p00_xxxxxxxxxxxxxxxxxxxx,1:p01_xxxxxxxxxxxxxxxxxxxx),500:tiles"
    "(1:p02_xxxxxxxxxxxxxxxxxxxx,1:p03_xxxxxxxxxxxxxxxxxxxx)),500:column(500:tiles(1:p04_xxxxxxxxxxxxxxxx"
    "xxxx,1:p05_xxxxxxxxxxxxxxxxxxxx),500:tiles(1:p06_xxxxxxxxxxxxxxxxxxxx,1:p07_xxxxxxxxxxxxxxxxxxxx))),"
    "500:row(500:column(500:tiles(1:p08_xxxxxxxxxxxxxxxxxxxx,1:p09_xxxxxxxxxxxxxxxxxxxx),500:tiles(1:p10_"
    "xxxxxxxxxxxxxxxxxxxx,1:p11_xxxxxxxxxxxxxxxxxxxx)),500:column(500:tiles(1:p12_xxxxxxxxxxxxxxxxxxxx,1:"
    "p13_xxxxxxxxxxxxxxxxxxxx),500:tiles(1:p14_xxxxxxxxxxxxxxxxxxxx,1:p15_xxxxxxxxxxxxxxxxxxxx))))";

static const char bytes_640[] =
    "column(500:row(500:column(500:tiles(1:p00_xxxxxxxxxxxxxxxxxxxx,1:p01_xxxxxxxxxxxxxxx),500:tiles(1:p0"
    "2_xxxxxxxxxxxxxxxxxxxx,1:p03_xxxxxxxxxxxxxxxxxxxx)),500:column(500:tiles(1:p04_xxxxxxxxxxxxxxxxxxxx,"
    "1:p05_xxxxxxxxxxxxxxxxxxxx),500:tiles(1:p06_xxxxxxxxxxxxxxxxxxxx,1:p07_xxxxxxxxxxxxxxxxxxxx))),500:r"
    "ow(500:column(500:tiles(1:p08_xxxxxxxxxxxxxxxxxxxx,1:p09_xxxxxxxxxxxxxxxxxxxx),500:tiles(1:p10_xxxxx"
    "xxxxxxxxxxxxxxx,1:p11_xxxxxxxxxxxxxxxxxxxx)),500:column(500:tiles(1:p12_xxxxxxxxxxxxxxxxxxxx,1:p13_x"
    "xxxxxxxxxxxxxxxxxxx),500:tiles(1:p14_xxxxxxxxxxxxxxxxxxxx,1:p15_xxxxxxxxxxxxxxxxxxxx))));phone(p00_x"
    "xxxxxxxxxxxxxxxxxxx,p01_xxxxxxxxxxxxxxx)";

static const char bytes_641[] =
    "column(500:row(500:column(500:tiles(1:p00_xxxxxxxxxxxxxxxxxxxx,1:p01_xxxxxxxxxxxxxxxx),500:tiles(1:p"
    "02_xxxxxxxxxxxxxxxxxxx,1:p03_xxxxxxxxxxxxxxxxxxxx)),500:column(500:tiles(1:p04_xxxxxxxxxxxxxxxxxxxx,"
    "1:p05_xxxxxxxxxxxxxxxxxxxx),500:tiles(1:p06_xxxxxxxxxxxxxxxxxxxx,1:p07_xxxxxxxxxxxxxxxxxxxx))),500:r"
    "ow(500:column(500:tiles(1:p08_xxxxxxxxxxxxxxxxxxxx,1:p09_xxxxxxxxxxxxxxxxxxxx),500:tiles(1:p10_xxxxx"
    "xxxxxxxxxxxxxxx,1:p11_xxxxxxxxxxxxxxxxxxxx)),500:column(500:tiles(1:p12_xxxxxxxxxxxxxxxxxxxx,1:p13_x"
    "xxxxxxxxxxxxxxxxxxx),500:tiles(1:p14_xxxxxxxxxxxxxxxxxxxx,1:p15_xxxxxxxxxxxxxxxxxxxx))));phone(p00_x"
    "xxxxxxxxxxxxxxxxxxx,p01_xxxxxxxxxxxxxxxx)";

static void t_each_limit_holds_at_its_edge(ctest_t *test) {
    static layout tree;
    for (size_t index = 0; index < sizeof edges / sizeof edges[0]; index++) {
        CHECK_EQ_I64(test, kit_read(&tree, edges[index].last_good), LAYOUT_OK);
        CHECK_EQ_STR(test, layout_kit_write(&tree), edges[index].last_good);
        CHECK_EQ_I64(test, kit_read(&tree, edges[index].one_over), edges[index].reason);
    }
}

static void t_the_longest_layout_without_phone_has_593_bytes(ctest_t *test) {
    static layout tree;
    CHECK_EQ_I64(test, kit_read(&tree, longest_without_phone), LAYOUT_OK);
    CHECK_EQ_U64(test, tree.node_count, LAYOUT_NODES_MAX);
    CHECK_EQ_U64(test, tree.panel_count, LAYOUT_PANELS_MAX);
    CHECK_EQ_STR(test, layout_kit_write(&tree), longest_without_phone);
    CHECK_EQ_U64(test, strlen(layout_kit_write(&tree)), 593);
}

static void t_a_text_has_640_bytes_at_most(ctest_t *test) {
    static layout tree;
    CHECK_EQ_U64(test, strlen(bytes_640), LAYOUT_TEXT_MAX);
    CHECK_EQ_I64(test, kit_read(&tree, bytes_640), LAYOUT_OK);
    CHECK_EQ_STR(test, layout_kit_write(&tree), bytes_640);
    CHECK_EQ_U64(test, strlen(bytes_641), LAYOUT_TEXT_MAX + 1);
    CHECK_EQ_I64(test, kit_read(&tree, bytes_641), LAYOUT_LONG);
}

static size_t write_long(layout *tree, size_t name_length, uint8_t phone_count, core_buf_t *text) {
    static char bytes[2 * LAYOUT_TEXT_MAX];
    if (kit_read(tree, longest_without_phone) != LAYOUT_OK) return 0;
    for (uint32_t panel = 0; panel < tree->panel_count; panel++) {
        memset(tree->panels[panel].name + name_length, 0, LAYOUT_NAME_MAX - name_length);
    }
    for (uint8_t place = 1; place <= phone_count; place++) tree->panels[place - 1].phone = place;
    return core_buf_init(text, bytes, sizeof bytes) && layout_write(tree, text) ? strlen(core_buf_cstr(text)) : 0;
}

static void t_names_of_12_letters_fit_with_all_in_phone(ctest_t *test) {
    static layout tree;
    core_buf_t text;
    CHECK_EQ_U64(test, write_long(&tree, 12, LAYOUT_PANELS_MAX, &text), 616);
    CHECK_EQ_I64(test, kit_read(&tree, core_buf_cstr(&text)), LAYOUT_OK);
    CHECK_EQ_STR(test, layout_kit_write(&tree), core_buf_cstr(&text));
}

static void t_names_of_24_letters_can_be_too_long_with_phone(ctest_t *test) {
    static layout tree;
    core_buf_t text;
    CHECK_EQ_U64(test, write_long(&tree, LAYOUT_NAME_MAX, 5, &text), 725);
    CHECK_EQ_I64(test, kit_read(&tree, core_buf_cstr(&text)), LAYOUT_LONG);
    CHECK_EQ_U64(test, write_long(&tree, LAYOUT_NAME_MAX, LAYOUT_PANELS_MAX, &text), 1000);
    CHECK_EQ_I64(test, kit_read(&tree, core_buf_cstr(&text)), LAYOUT_LONG);
}

CTEST_SUITE("layout_limits",
            {"each_limit_holds_at_its_edge", t_each_limit_holds_at_its_edge},
            {"the_longest_layout_without_phone_has_593_bytes", t_the_longest_layout_without_phone_has_593_bytes},
            {"a_text_has_640_bytes_at_most", t_a_text_has_640_bytes_at_most},
            {"names_of_12_letters_fit_with_all_in_phone", t_names_of_12_letters_fit_with_all_in_phone},
            {"names_of_24_letters_can_be_too_long_with_phone", t_names_of_24_letters_can_be_too_long_with_phone})
