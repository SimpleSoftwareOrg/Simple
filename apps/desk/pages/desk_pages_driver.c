#include <string.h>

#include "apps/desk/pages/desk_pages.h"

void desk_pages_fill(void *context, const evhost_delivery *event, pageread_question *question) {
    const desk_pages *pages = context;
    work_page_asked asked = {0};
    if (event->payload != NULL && event->head.len == sizeof asked) {
        memcpy(&asked, event->payload, sizeof asked);
    }
    memcpy(question->bytes, &asked.request_num, sizeof asked.request_num);
    question->len = sizeof asked.request_num;
    if (!desk_pages_compose(&pages->loaded, &asked, question)) {
        question->len = sizeof asked.request_num;
    }
}

static const pageread_fill_ops desk_pages_fill_ops = {desk_pages_fill};

bool desk_pages_init(desk_pages *pages, const desk_pages_port *port) {
    pageread_config config = {
        .host = port->host, .mono = port->mono, .sys = port->sys, .sys_context = port->sys_context, .socket_path = port->socket_path,
        .kinds = {.system = port->system, .wanted_kind = WORK_PAGE_ASKED, .cancel_kind = WORK_PAGE_STOPPED, .done_kind = WORK_PAGE_ANSWERED},
        .fill = &desk_pages_fill_ops, .fill_context = pages,
    };
    memset(pages, 0, sizeof *pages);
    pages->ready = pageread_init(&pages->reader, &config);
    return pages->ready;
}
