#include <string.h>

#include "lib/drv/pageread/src/pageread_internal.h"
#include "lib/drv/pageread/src/pageread_narrow.h"
#include "lib/rt/evhost/evhost.h"

enum { PAGEREAD_HALF = 2 };

static pageread_verdict pageread_says(uint8_t outcome) {
    return (pageread_verdict){.outcome = outcome};
}

static pageread_verdict pageread_yes_if(bool holds) {
    return pageread_says(holds ? PAGEREAD_YES : PAGEREAD_NO);
}

static uint8_t pageread_outside(const pagetree_box *box, pagetree_outside outside) {
    if (outside == PAGETREE_OUTSIDE_ABOVE) {
        return PAGEREAD_ABOVE;
    }
    if (outside == PAGETREE_OUTSIDE_BELOW) {
        return PAGEREAD_BELOW;
    }
    if (outside == PAGETREE_OUTSIDE_SIDE || box->height <= 0) {
        return PAGEREAD_UNUSABLE;
    }
    if (box->top < 0) {
        return PAGEREAD_ABOVE;
    }
    return (int64_t)box->top + box->height > PAGETREE_SCREEN_HEIGHT ? PAGEREAD_BELOW : PAGEREAD_UNUSABLE;
}

static uint8_t pageread_absent(pagetree_find_status status) {
    switch (status) {
    case PAGETREE_FIND_NONE: return PAGEREAD_NONE;
    case PAGETREE_FIND_SEVERAL: return PAGEREAD_SEVERAL;
    case PAGETREE_FIND_UNUSABLE: return PAGEREAD_UNUSABLE;
    default: return 0u;
    }
}

static bool pageread_link_fits(const pagetree_doc *doc, const pageread_request *request, uint32_t item) {
    if (pageread_on_start_page(request)) {
        return pagetree_link_is(doc, item, request->link_host, request->link_path);
    }
    pagetree_host_list hosts = {.count = 1u, .hosts = {request->link_host}};
    return request->link_host.len == 0u ||
           pagetree_link_leads(doc, item, &hosts, request->link_path) == PAGETREE_LINK_YES;
}

static pageread_verdict pageread_point(const pagetree_doc *doc, const pageread_request *request,
                                       pagetree_find_result found, const pagetree_box *box) {
    uint32_t centre_x = (uint32_t)(box->left + box->width / PAGEREAD_HALF);
    uint32_t centre_y = (uint32_t)(box->top + box->height / PAGEREAD_HALF);
    bool asked = (request->fixed.flags & PAGEREAD_FLAG_AT) != 0u;
    bool holds = asked ? centre_x == request->fixed.at_x && centre_y == request->fixed.at_y &&
                             pagetree_reaches(doc, found.item, centre_x, centre_y) == PAGETREE_REACH_YES
                       : found.status == PAGETREE_FIND_FOUND;
    pageread_verdict verdict = pageread_yes_if(holds);
    if (!pageread_narrow_u16(centre_x, &verdict.point_x) || !pageread_narrow_u16(centre_y, &verdict.point_y)) {
        return pageread_says(PAGEREAD_UNUSABLE);
    }
    return verdict;
}

static pageread_verdict pageread_locate(const pagetree_doc *doc, const pageread_request *request,
                                        pagetree_find_result found, const pagetree_box *box) {
    if (found.status == PAGETREE_FIND_DISABLED) {
        return pageread_says(PAGEREAD_NO);
    }
    if (found.status == PAGETREE_FIND_OUTSIDE || found.status == PAGETREE_FIND_PARTLY_VISIBLE) {
        return pageread_says(pageread_outside(box, found.outside));
    }
    if (!pageread_link_fits(doc, request, found.item)) {
        return pageread_says(PAGEREAD_WRONG_ADDRESS);
    }
    return pageread_point(doc, request, found, box);
}

static pageread_verdict pageread_ready(const pagetree_doc *doc, pagetree_find_result found,
                                       const pagetree_item_info *info) {
    uint32_t wanted = PAGETREE_FLAG_FOCUSED | PAGETREE_FLAG_EDITABLE | PAGETREE_FLAG_ENABLED;
    if (!info->has_text) {
        return pageread_says(PAGEREAD_UNUSABLE);
    }
    bool empty = pagetree_text_equal(doc, found.item, (core_str_t){"", 0u}).status == PAGETREE_TEXT_EQUAL;
    return pageread_yes_if(empty && (info->flags & wanted) == wanted);
}

static uint8_t pageread_unfocused(const pageread_wanted *fixed, const pagetree_item_info *info) {
    if ((fixed->flags & PAGEREAD_FLAG_FOCUSED) == 0u) {
        return 0u;
    }
    if ((info->present_flags & PAGETREE_FLAG_FOCUSED) == 0u) {
        return PAGEREAD_UNUSABLE;
    }
    return (info->flags & PAGETREE_FLAG_FOCUSED) != 0u ? 0u : PAGEREAD_UNFOCUSED;
}

static pageread_verdict pageread_equal(pageread *driver, const pageread_wanted *fixed, uint32_t item,
                                       const pagetree_item_info *info) {
    uint32_t bytes = 0u;
    const unsigned char *blob = evhost_blob(driver->config.host, fixed->text_hash, &bytes);
    if (blob == NULL || fixed->text_offset > bytes || fixed->text_len > bytes - fixed->text_offset) {
        return pageread_says(PAGEREAD_BAD_REQUEST);
    }
    if (pageread_unfocused(fixed, info) != 0u) {
        return pageread_says(pageread_unfocused(fixed, info));
    }
    core_str_t approved = {(const char *)blob + fixed->text_offset, fixed->text_len};
    pagetree_text_result text = pagetree_text_equal(&driver->doc, item, approved);
    if (text.status != PAGETREE_TEXT_DIFF) {
        return pageread_says(text.status == PAGETREE_TEXT_EQUAL ? PAGEREAD_YES : PAGEREAD_UNUSABLE);
    }
    pageread_verdict verdict = pageread_says(PAGEREAD_NO);
    return pageread_narrow_u32(text.first_diff, &verdict.first_diff) ? verdict : pageread_says(PAGEREAD_UNUSABLE);
}

static pageread_verdict pageread_chosen(const pageread_request *request, const pagetree_item_info *info) {
    uint32_t flag = request->fixed.role == PAGETREE_ROLE_OPTION ? PAGETREE_FLAG_SELECTED : PAGETREE_FLAG_CHECKED;
    if ((info->present_flags & flag) == 0u) {
        return pageread_says(PAGEREAD_UNUSABLE);
    }
    return pageread_yes_if((info->flags & flag) != 0u);
}

static bool pageread_shows_box(uint8_t outcome) {
    return outcome == PAGEREAD_YES || outcome == PAGEREAD_NO || outcome == PAGEREAD_ABOVE ||
           outcome == PAGEREAD_BELOW || outcome == PAGEREAD_UNFOCUSED;
}

static pageread_verdict pageread_of_kind(pageread *driver, const pageread_request *request,
                                         pagetree_find_result found, const pagetree_item_info *info) {
    const pagetree_doc *doc = &driver->doc;
    switch (request->fixed.kind) {
    case PAGEREAD_KIND_LOCATE: return pageread_locate(doc, request, found, &info->box);
    case PAGEREAD_KIND_READY: return pageread_ready(doc, found, info);
    case PAGEREAD_KIND_EQUAL: return pageread_equal(driver, &request->fixed, found.item, info);
    default: return pageread_chosen(request, info);
    }
}

static pageread_verdict pageread_control(pageread *driver, const pageread_request *request) {
    const pagetree_doc *doc = &driver->doc;
    pagetree_role role;
    if (!pageread_role_of(request->fixed.role, &role)) return pageread_says(PAGEREAD_UNUSABLE);
    pagetree_find_result found = pagetree_find(doc, role, request->name);
    pagetree_item_info info;
    if (pageread_absent(found.status) != 0u) {
        return pageread_says(pageread_absent(found.status));
    }
    if (!pagetree_item_info_get(doc, found.item, &info) ||
        pagetree_blocker(doc, &request->frames, &info.box).status != PAGETREE_BLOCKER_NONE) {
        return pageread_says(PAGEREAD_UNUSABLE);
    }
    pageread_verdict verdict = pageread_of_kind(driver, request, found, &info);
    if (pageread_shows_box(verdict.outcome)) {
        verdict.box = info.box;
    }
    return verdict;
}

static uint8_t pageread_present(const pagetree_doc *doc, const pageread_request *request, pageread_item item,
                                uint8_t missing) {
    pagetree_find_result found = pagetree_find(doc, item.role, item.name);
    pagetree_item_info info;
    uint8_t absent = pageread_absent(found.status);
    if (absent != 0u) {
        return absent == PAGEREAD_NONE ? missing : absent;
    }
    if (!pagetree_item_info_get(doc, found.item, &info) ||
        pagetree_blocker(doc, &request->frames, &info.box).status != PAGETREE_BLOCKER_NONE) {
        return PAGEREAD_UNUSABLE;
    }
    return 0u;
}

static pageread_verdict pageread_screen(const pagetree_doc *doc, const pageread_request *request) {
    pageread_item mark = {PAGETREE_ROLE_OTHER, request->mark};
    if (!pageread_role_of(request->fixed.mark_role, &mark.role)) {
        return pageread_says(PAGEREAD_UNUSABLE);
    }
    uint8_t wrong = pageread_present(doc, request, mark, PAGEREAD_UNMARKED);
    for (uint32_t index = 0u; wrong == 0u && index < request->item_count; index++) {
        wrong = pageread_present(doc, request, request->items[index], PAGEREAD_NONE);
    }
    return pageread_says(wrong == 0u ? PAGEREAD_YES : wrong);
}

static bool pageread_address_holds(const pagetree_doc *doc, const pageread_request *request) {
    if (pageread_on_start_page(request)) {
        return pagetree_is_start_page(doc);
    }
    return pagetree_host_is(doc, request->host) && pagetree_path_starts(doc, request->path);
}

static uint8_t pageread_barred(const pagetree_doc *doc, const pageread_request *request) {
    pagetree_blocker_status blocker = pagetree_blocker(doc, &request->frames, NULL).status;
    if (blocker == PAGETREE_BLOCKER_SIGN_IN) {
        return PAGEREAD_SIGN_IN;
    }
    if (blocker == PAGETREE_BLOCKER_CHALLENGE) {
        return PAGEREAD_CHALLENGE;
    }
    if (!pageread_address_holds(doc, request)) {
        return PAGEREAD_WRONG_ADDRESS;
    }
    if (blocker == PAGETREE_BLOCKER_UNUSABLE || blocker == PAGETREE_BLOCK_DIALOG) {
        return PAGEREAD_UNUSABLE;
    }
    return 0u;
}

pageread_verdict pageread_judge(pageread *driver, const pageread_request *request) {
    uint8_t barred = pageread_barred(&driver->doc, request);
    if (barred != 0u) {
        return pageread_says(barred);
    }
    if (request->fixed.kind == PAGEREAD_KIND_SCREEN) {
        return pageread_screen(&driver->doc, request);
    }
    return pageread_control(driver, request);
}
