#include "lib/fmt/appwire/tests/appwire_kit.h"

const appwire_kit_example appwire_kit_examples[APPWIRE_KIT_EXAMPLES] = {
    {.line = "open 7\n", .kind = APPWIRE_OPEN, .number = 7},
    {.line = "load /w/a.log\n", .kind = APPWIRE_LOAD, .text = "/w/a.log"},
    {.line = "start\n", .kind = APPWIRE_START},
    {.line = "user 2\n", .kind = APPWIRE_USER, .user = 2},
    {.line = "leave 2\n", .kind = APPWIRE_LEAVE, .user = 2},
    {.line = "say 2 {\"a\": 1}\n", .kind = APPWIRE_SAY, .user = 2, .text = "{\"a\": 1}"},
    {.line = "wait 1000\n", .kind = APPWIRE_WAIT, .number = 1000},
    {.line = "outside late 3 8000\n", .kind = APPWIRE_OUTSIDE, .word = "late", .count = 3, .number = 8000},
    {.line = "again\n", .kind = APPWIRE_AGAIN},
    {.line = "crash\n", .kind = APPWIRE_CRASH},
    {.line = "crash 12\n", .kind = APPWIRE_CRASH, .number = 12},
    {.line = "wall 1800000000\n", .kind = APPWIRE_WALL, .number = 1800000000},
    {.line = "judge\n", .kind = APPWIRE_JUDGE},
    {.line = "end\n", .kind = APPWIRE_END},
    {.line = "out 2 {\"a\": 1}\n", .side = APPWIRE_FROM_APP, .kind = APPWIRE_OUT, .user = 2, .text = "{\"a\": 1}"},
    {.line = "seen order.placed 1\n", .side = APPWIRE_FROM_APP, .kind = APPWIRE_SEEN, .word = "order.placed", .number = 1},
    {.line = "found shop.payments.r1 record.4711 It broke.\n",
     .side = APPWIRE_FROM_APP,
     .kind = APPWIRE_FOUND,
     .word = "shop.payments.r1",
     .place = "record.4711",
     .text = "It broke."},
    {.line = "judged never_quiet 0\n", .side = APPWIRE_FROM_APP, .kind = APPWIRE_JUDGED, .word = "never_quiet"},
    {.line = "judged shop.payments.r2 unchecked\n",
     .side = APPWIRE_FROM_APP,
     .kind = APPWIRE_JUDGED,
     .word = "shop.payments.r2",
     .unchecked = true},
    {.line = "stopped no fake for GET /prices\n", .side = APPWIRE_FROM_APP, .kind = APPWIRE_STOPPED, .text = "no fake for GET /prices"},
    {.line = "done 10\n", .side = APPWIRE_FROM_APP, .kind = APPWIRE_DONE, .number = 10},
};

appwire_line appwire_kit_record(const appwire_kit_example *example) {
    return (appwire_line){
        .word = core_str_from_cstr(example->word),
        .place = core_str_from_cstr(example->place),
        .text = core_str_from_cstr(example->text),
        .number = example->number,
        .user = example->user,
        .count = example->count,
        .kind = example->kind,
        .unchecked = example->unchecked,
    };
}

bool appwire_kit_same(const appwire_line *left, const appwire_line *right) {
    bool numbers = left->number == right->number && left->user == right->user && left->count == right->count;
    bool marks = left->kind == right->kind && left->unchecked == right->unchecked;
    bool texts = core_str_eq(left->word, right->word) && core_str_eq(left->place, right->place) && core_str_eq(left->text, right->text);
    return numbers && marks && texts;
}
