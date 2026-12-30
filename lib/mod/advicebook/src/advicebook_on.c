#include <string.h>

#include "lib/mod/advicebook/src/advicebook_glue.h"

void advicebook_on_found(const ev_view *view, const ev_head *head, const advicebook_found *event, ev_out *out) {
    const advicebook_book *book = advicebook_read_book(view);
    ev_bytes tail = {.bytes = NULL};
    advicebook_made made;
    unsigned char *text;
    tail.bytes = ev_view_tail(view, &tail.len);
    if (book == NULL || advicebook_may_ask(book, event, tail, head->time_us) != ADVICEBOOK_IS_NEW) return;
    made = advicebook_made_of(event, tail, head->seq);
    text = advicebook_emit_made(out, &made, tail.len);
    if (text == NULL) return;
    memcpy(text, tail.bytes, tail.len);
    ev_commit(out);
}
