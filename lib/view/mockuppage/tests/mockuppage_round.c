#include "lib/view/mockuppage/round_about.h"
#include "lib/view/mockuppage/round_cart_1.h"
#include "lib/view/mockuppage/round_cart_2.h"
#include "lib/view/mockuppage/round_pay_1.h"
#include "lib/view/mockuppage/round_pay_2.h"
#include "lib/view/mockuppage/round_thanks_1.h"
#include "lib/view/mockuppage/round_thanks_2.h"
#include "lib/view/mockuppage/tests/mockuppage_kit.h"

static const char round_alone[] = "{\"title\":\"Pay at the bar\",\"why\":{\"1\":\"One button\"},\"start\":\"cart\","
                                  "\"taps\":[{\"page\":\"cart\",\"part\":\"pay\",\"next\":\"pay\"}]}";

static void round_file(const char *name, const unsigned char *text) {
    mockuppage_kit_file(name, (const char *)text);
}

bool mockuppage_kit_round(uint32_t variants) {
    mockuppage_kit *kit = mockuppage_kit_new();
    if (variants == 1) mockuppage_kit_file("about.json", round_alone);
    else round_file("about.json", round_about);
    round_file("1/cart.jsonl", round_cart_1);
    round_file("1/pay.jsonl", round_pay_1);
    round_file("1/thanks.jsonl", round_thanks_1);
    if (variants > 1) {
        round_file("2/cart.jsonl", round_cart_2);
        round_file("2/pay.jsonl", round_pay_2);
        round_file("2/thanks.jsonl", round_thanks_2);
    }
    mockuppage_kit_ask(17);
    return mockuppage_kit_begin() && kit->state.screen == 0;
}
