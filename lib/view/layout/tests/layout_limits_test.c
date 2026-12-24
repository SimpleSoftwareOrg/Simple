#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/layout/tests/layout_kit.h"

typedef struct edge {
    const char *last_good;
    const char *one_over;
    layout_rc reason;
} edge;

static const edge edges[] = {
    {"row(500:tabs(t0,t1,t2,t3,t4,t5,t6,t7),500:tabs(u0,u1,u2,u3))",
     "row(500:tabs(t0,t1,t2,t3,t4,t5,t6,t7),500:tabs(u0,u1,u2,u3,u4))",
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
    {"tabs(abcdefghijklmnopqrstuvwx)", "tabs(abcdefghijklmnopqrstuvwxy)", LAYOUT_NAME},
};

static const char largest[] =
    "column(500:row(500:column(500:tabs(p00_xxxxxxxxxxxxxxxxxxxx,p01_xxxxxxxxxxxxxxxxxxxx*),500:tabs(p02_"
    "xxxxxxxxxxxxxxxxxxxx)),500:column(500:tabs(p03_xxxxxxxxxxxxxxxxxxxx,p04_xxxxxxxxxxxxxxxxxxxx*),500:t"
    "abs(p05_xxxxxxxxxxxxxxxxxxxx))),500:row(500:column(500:tabs(p06_xxxxxxxxxxxxxxxxxxxx,p07_xxxxxxxxxxx"
    "xxxxxxxxx*),500:tabs(p08_xxxxxxxxxxxxxxxxxxxx)),500:column(500:tabs(p09_xxxxxxxxxxxxxxxxxxxx,p10_xxx"
    "xxxxxxxxxxxxxxxxx*),500:tabs(p11_xxxxxxxxxxxxxxxxxxxx))))";

static void t_each_limit_holds_at_its_edge(ctest_t *test) {
    static layout tree;
    for (size_t index = 0; index < sizeof edges / sizeof edges[0]; index++) {
        CHECK_EQ_I64(test, kit_read(&tree, edges[index].last_good), LAYOUT_OK);
        CHECK_EQ_STR(test, kit_write(&tree), edges[index].last_good);
        CHECK_EQ_I64(test, kit_read(&tree, edges[index].one_over), edges[index].reason);
    }
}

static void t_the_largest_layout_fits(ctest_t *test) {
    static layout tree;
    CHECK_EQ_I64(test, kit_read(&tree, largest), LAYOUT_OK);
    CHECK_EQ_U64(test, tree.node_count, LAYOUT_NODES_MAX);
    CHECK_EQ_U64(test, tree.panel_count, LAYOUT_PANELS_MAX);
    CHECK_EQ_STR(test, kit_write(&tree), largest);
    CHECK_EQ_U64(test, strlen(kit_write(&tree)), 457);
}

static void t_a_text_has_512_bytes_at_most(ctest_t *test) {
    static char bytes[LAYOUT_TEXT_MAX + 2];
    static layout tree;
    memset(bytes, ')', LAYOUT_TEXT_MAX);
    memcpy(bytes, "tabs(runs)", strlen("tabs(runs)"));
    CHECK_EQ_I64(test, kit_read(&tree, bytes), LAYOUT_END);
    bytes[LAYOUT_TEXT_MAX] = ')';
    CHECK_EQ_I64(test, kit_read(&tree, bytes), LAYOUT_LONG);
}

CTEST_SUITE("layout_limits",
            {"each_limit_holds_at_its_edge", t_each_limit_holds_at_its_edge},
            {"the_largest_layout_fits", t_the_largest_layout_fits},
            {"a_text_has_512_bytes_at_most", t_a_text_has_512_bytes_at_most})
