#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_rules.h"

_Static_assert(sizeof(d1_content_texts_put) == sizeof(calendar_put_content), "content put sizes match");
_Static_assert(sizeof(d1_content_tickets_put) == sizeof(calendar_put_tickets), "tickets put sizes match");
_Static_assert(sizeof(d1_content_images_put) == sizeof(calendar_put_images), "images put sizes match");
_Static_assert(sizeof(d1_content_ticket_row) == sizeof(calendar_ticket_row), "ticket row sizes match");
_Static_assert(sizeof(d1_content_image_row) == sizeof(calendar_image_row), "image row sizes match");
_Static_assert(D1_CONTENT_TAIL_MAX == CALENDAR_CONTENT_TAIL_MAX, "content tail limits match");
_Static_assert(D1_CONTENT_TICKETS_TAIL_MAX == CALENDAR_TICKETS_TAIL_MAX, "tickets tail limits match");
_Static_assert(D1_CONTENT_IMAGES_TAIL_MAX == CALENDAR_IMAGES_TAIL_MAX, "images tail limits match");

_Static_assert(D1_SEEN_TEXTS == 0, "the texts are the first seen part");
_Static_assert(D1_PARSE_PUT_TICKETS == D1_PARSE_PUT_CONTENT + D1_SEEN_TICKETS, "the tickets put follows the order of the seen parts");
_Static_assert(D1_PARSE_PUT_IMAGES == D1_PARSE_PUT_CONTENT + D1_SEEN_IMAGES, "the images put follows the order of the seen parts");

static bool seen_before(d1_parse_walker *walker, uint8_t part, const void *fixed, core_str_t tail) {
    bool traced;
    walker->trace = d1_seen_start;
    walker->slice.tracing = true;
    traced = d1_parse_issue(walker, D1_PARSE_PUT_CONTENT + part, fixed, tail);
    walker->slice.tracing = false;
    if (!traced) return false;
    return d1_seen_content_same(walker->slice.seen.rows, &(d1_seen_content_put){walker->content.ident, walker->trace, part});
}

static bool issue_part(d1_parse_walker *walker, uint8_t part, const void *fixed, core_str_t tail) {
    bool issued;
    walker->slice.quiet = seen_before(walker, part, fixed, tail);
    issued = d1_parse_issue(walker, D1_PARSE_PUT_CONTENT + part, fixed, tail);
    walker->slice.quiet = false;
    return issued;
}

static bool issue_content_texts(d1_parse_walker *walker) {
    d1_content_texts_put src;
    calendar_put_content put;
    uint32_t bytes = d1_content_pack_texts(&walker->content, &src, walker->content_tail);
    memcpy(&put, &src, sizeof put);
    return issue_part(walker, D1_SEEN_TEXTS, &put, (core_str_t){walker->content_tail, bytes});
}

static bool issue_content_tickets(d1_parse_walker *walker) {
    d1_content_tickets_put src;
    calendar_put_tickets put;
    uint32_t bytes = d1_content_pack_tickets(&walker->content, &src, walker->content_tail);
    memcpy(&put, &src, sizeof put);
    return issue_part(walker, D1_SEEN_TICKETS, &put, (core_str_t){walker->content_tail, bytes});
}

static bool issue_content_images(d1_parse_walker *walker) {
    d1_content_images_put src;
    calendar_put_images put;
    uint32_t bytes;
    if (walker->content.has_base == 0u) return true;
    bytes = d1_content_pack_images(&walker->content, &src, walker->content_tail);
    memcpy(&put, &src, sizeof put);
    return issue_part(walker, D1_SEEN_IMAGES, &put, (core_str_t){walker->content_tail, bytes});
}

void d1_parse_content_end(d1_parse_walker *walker) {
    if (!d1_content_row_ok(&walker->content)) {
        walker->page.last_good = false;
        walker->page.skipped = d1_parse_one_more(walker->page.skipped);
        return;
    }
    walker->page.last_good = true;
    memcpy(walker->page.last_row, walker->content.ident, D1_ID_BYTES);
    d1_content_finish(&walker->content);
    if (!issue_content_texts(walker)) return;
    if (!issue_content_tickets(walker)) return;
    if (!issue_content_images(walker)) return;
    walker->page.flags |= D1_PAGE_ISSUED_ANY;
}
