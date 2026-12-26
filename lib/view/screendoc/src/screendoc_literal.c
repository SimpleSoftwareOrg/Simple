#include "lib/view/screendoc/src/screendoc_internal.h"
#include "lib/view/screentext/screentext.h"

void screendoc_literal(screendoc_judge *judge, screendoc_where where, core_str_t text) {
    core_str_t folded = screentext_folded(judge->doc->folded, sizeof judge->doc->folded, text);
    judge->words += text.len;
    if (screentext_has_address(folded)) {
        screendoc_say(judge, where, "holds a web or e-mail address. A screen shows no addresses; a button can start an action instead.");
    }
    if (screentext_has_telephone(folded)) {
        screendoc_say(judge, where,
                      "holds digits that look like a telephone number. A date is written 2026-12-31; prices go on lines of their own.");
    }
    if (screentext_has_hidden(text)) screendoc_say(judge, where, "holds hidden marks. Write plain letters.");
    if (screentext_has_gap(text)) {
        screendoc_say(judge, where,
                      "holds more than two empty lines in a row, or more than 12 lines. Leave them out; a list or a card makes room by itself.");
    }
}
