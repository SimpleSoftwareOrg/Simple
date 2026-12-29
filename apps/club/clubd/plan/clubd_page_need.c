#include "apps/club/clubd/plan/clubd_page_need.h"

uint8_t clubd_page_need_of(core_str_t name) {
    if (core_str_eq(name, core_str_from_cstr("everyone"))) return CLUBD_NEED_EVERYONE;
    return core_str_eq(name, core_str_from_cstr("owner")) ? CLUBD_NEED_OWNER : ROOT_PAGE_NEED_NONE;
}

static uint8_t need_without_a_word(core_str_t link) {
    return core_str_eq(link, core_str_from_cstr("keys")) ? CLUBD_NEED_OWNER : CLUBD_NEED_EVERYONE;
}

bool clubd_page_link_met(const root_page_link *link, bool owner) {
    if (core_str_eq(link->name, core_str_from_cstr("store"))) return owner;
    uint8_t need = link->need == ROOT_PAGE_NEED_NONE ? need_without_a_word(link->name) : link->need;
    return owner || need == CLUBD_NEED_EVERYONE;
}
