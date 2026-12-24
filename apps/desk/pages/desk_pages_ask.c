#include <string.h>

#include "apps/desk/pages/desk_pages.h"
#include "lib/fmt/pagetree/pagetree.h"

static const uint8_t desk_pages_roles[DESKPLAN_CTRL_KIND_COUNT] = {
    [DESKPLAN_CTRL_ENTRY] = PAGETREE_ROLE_ENTRY,    [DESKPLAN_CTRL_COMBO] = PAGETREE_ROLE_COMBO,
    [DESKPLAN_CTRL_BUTTON] = PAGETREE_ROLE_BUTTON,  [DESKPLAN_CTRL_LINK] = PAGETREE_ROLE_LINK,
    [DESKPLAN_CTRL_CHECKBOX] = PAGETREE_ROLE_CHECK, [DESKPLAN_CTRL_RADIO] = PAGETREE_ROLE_RADIO,
    [DESKPLAN_CTRL_TEXT] = PAGETREE_ROLE_TEXT,
};

_Static_assert((uint32_t)PAGEREAD_ITEMS_MOST == (uint32_t)WORK_PAGE_PART_CONTROLS, "one question holds one part of a screen");
_Static_assert((uint32_t)DESKPLAN_FRAME_HOSTS_MAX <= (uint32_t)PAGEREAD_FRAMES_MOST, "every frame of a plan fits a question");

const char desk_pages_start_link[] = "Open the job page";

static uint16_t desk_pages_u16(uint32_t value) {
    uint16_t narrow = 0;
    memcpy(&narrow, &value, sizeof narrow);
    return narrow;
}

static uint32_t desk_pages_put(pageread_question *question, const void *bytes, uint32_t len) {
    memcpy(question->bytes + question->len, bytes, len);
    question->len += len;
    return len;
}

static uint32_t desk_pages_put_items(const deskplan_t *plan, const work_page_asked *asked, pageread_question *question) {
    const deskplan_screen_t *screen = &plan->screens[asked->screen];
    uint32_t first = (uint32_t)asked->part * WORK_PAGE_PART_CONTROLS;
    uint32_t bytes = 0;
    for (uint32_t idx = first; idx < first + WORK_PAGE_PART_CONTROLS && idx < screen->control_count; idx++) {
        const deskplan_control_t *control = &plan->controls[screen->controls[idx]];
        bytes += desk_pages_put(question, &desk_pages_roles[control->kind], 1u);
        bytes += desk_pages_put(question, &control->text_len, 1u);
        bytes += desk_pages_put(question, control->text, control->text_len);
    }
    return bytes;
}

static uint32_t desk_pages_put_frames(const deskplan_t *plan, pageread_question *question) {
    uint32_t bytes = 0;
    for (uint32_t idx = 0; idx < plan->frame_host_count; idx++) {
        bytes += desk_pages_put(question, &plan->frame_hosts[idx].len, 1u);
        bytes += desk_pages_put(question, plan->frame_hosts[idx].pattern, plan->frame_hosts[idx].len);
    }
    return bytes;
}

static bool desk_pages_same(const desk_pages_plan *loaded, const work_page_asked *asked) {
    return loaded->ready && memcmp(loaded->plan_hash, asked->plan_hash, WORK_HASH_BYTES) == 0 &&
           memcmp(loaded->site_hash, asked->site_hash, WORK_HASH_BYTES) == 0;
}

static bool desk_pages_asks_a_screen(const deskplan_t *plan, const work_page_asked *asked) {
    if (asked->question != PAGEREAD_KIND_SCREEN || asked->flags != 0u || asked->screen >= plan->screen_count) {
        return false;
    }
    uint32_t first = (uint32_t)asked->part * WORK_PAGE_PART_CONTROLS;
    return asked->part == 0u || first < plan->screens[asked->screen].control_count;
}

static void desk_pages_put_point(const work_page_asked *asked, pageread_wanted *wanted) {
    if ((asked->flags & WORK_PAGE_ASKED_AT) != 0u) {
        wanted->flags |= PAGEREAD_FLAG_AT;
        wanted->at_x = asked->at_x;
        wanted->at_y = asked->at_y;
    }
}

static bool desk_pages_ask_start(const deskplan_t *plan, const work_page_asked *asked, pageread_question *question) {
    pageread_wanted wanted = {.request_num = asked->request_num, .kind = asked->question, .role = PAGETREE_ROLE_LINK,
                              .flags = PAGEREAD_FLAG_START_PAGE};
    if (asked->question != PAGEREAD_KIND_LOCATE || asked->part != 0u || (asked->flags & ~(uint32_t)WORK_PAGE_ASKED_FLAGS) != 0u) {
        return false;
    }
    desk_pages_put_point(asked, &wanted);
    wanted.name_len = desk_pages_u16(desk_pages_put(question, desk_pages_start_link, sizeof desk_pages_start_link - 1u));
    wanted.link_host_len = desk_pages_u16(desk_pages_put(question, plan->start.host, plan->start.host_len));
    wanted.link_path_len = desk_pages_u16(desk_pages_put(question, plan->start.path, plan->start.path_len));
    memcpy(question->bytes, &wanted, sizeof wanted);
    return true;
}

static uint8_t desk_pages_leads_to(const deskplan_t *plan, const work_page_asked *asked) {
    uint32_t after = (uint32_t)asked->step_index + 1u;
    bool opens = after < plan->step_count && plan->steps[after].kind == DESKPLAN_STEP_OPEN;
    return opens ? plan->steps[after].target : asked->screen;
}

static bool desk_pages_asks_a_control(const deskplan_t *plan, const work_page_asked *asked) {
    return asked->question == PAGEREAD_KIND_LOCATE && asked->part == 0u && (asked->flags & ~(uint32_t)WORK_PAGE_ASKED_AT) == 0u &&
           asked->screen < plan->screen_count && asked->step_index < plan->step_count &&
           plan->steps[asked->step_index].kind == DESKPLAN_STEP_CLICK;
}

static bool desk_pages_ask_control(const deskplan_t *plan, const work_page_asked *asked, pageread_question *question) {
    pageread_wanted wanted = {.request_num = asked->request_num, .kind = asked->question};
    if (!desk_pages_asks_a_control(plan, asked)) {
        return false;
    }
    const deskplan_control_t *control = &plan->controls[plan->steps[asked->step_index].target];
    const deskplan_screen_t *screen = &plan->screens[asked->screen];
    const deskplan_screen_t *leads_to = &plan->screens[desk_pages_leads_to(plan, asked)];
    wanted.role = desk_pages_roles[control->kind];
    desk_pages_put_point(asked, &wanted);
    wanted.name_len = desk_pages_u16(desk_pages_put(question, control->text, control->text_len));
    wanted.host_len = desk_pages_u16(desk_pages_put(question, plan->start.host, plan->start.host_len));
    wanted.path_len = desk_pages_u16(desk_pages_put(question, screen->path, screen->path_len));
    if (control->kind == DESKPLAN_CTRL_LINK) {
        wanted.link_host_len = desk_pages_u16(desk_pages_put(question, plan->start.host, plan->start.host_len));
        wanted.link_path_len = desk_pages_u16(desk_pages_put(question, leads_to->path, leads_to->path_len));
    }
    wanted.frames_len = desk_pages_u16(desk_pages_put_frames(plan, question));
    memcpy(question->bytes, &wanted, sizeof wanted);
    return true;
}

static bool desk_pages_ask_screen(const deskplan_t *plan, const work_page_asked *asked, pageread_question *question) {
    pageread_wanted wanted = {.request_num = asked->request_num, .kind = asked->question};
    if (!desk_pages_asks_a_screen(plan, asked)) {
        return false;
    }
    const deskplan_screen_t *screen = &plan->screens[asked->screen];
    wanted.mark_role = desk_pages_roles[plan->signed_in.kind];
    wanted.host_len = desk_pages_u16(desk_pages_put(question, plan->start.host, plan->start.host_len));
    wanted.path_len = desk_pages_u16(desk_pages_put(question, screen->path, screen->path_len));
    wanted.mark_len = desk_pages_u16(desk_pages_put(question, plan->signed_in.text, plan->signed_in.text_len));
    wanted.items_len = desk_pages_u16(desk_pages_put_items(plan, asked, question));
    wanted.frames_len = desk_pages_u16(desk_pages_put_frames(plan, question));
    memcpy(question->bytes, &wanted, sizeof wanted);
    return true;
}

bool desk_pages_compose(const desk_pages_plan *loaded, const work_page_asked *asked, pageread_question *question) {
    question->len = PAGEREAD_WANTED_BYTES;
    if (!desk_pages_same(loaded, asked)) {
        return false;
    }
    if ((asked->flags & WORK_PAGE_ASKED_START_PAGE) != 0u) {
        return desk_pages_ask_start(&loaded->plan, asked, question);
    }
    if (asked->question == PAGEREAD_KIND_LOCATE) {
        return desk_pages_ask_control(&loaded->plan, asked, question);
    }
    return desk_pages_ask_screen(&loaded->plan, asked, question);
}
