#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/fmt/pagetree/pagetree.h"

enum {
    PAGETREE_RFUZZ_CAP = 131072
};

static pagetree_reader pagetree_rfuzz_reader;
static pagetree_doc pagetree_rfuzz_doc;
static char pagetree_rfuzz_buf[PAGETREE_RFUZZ_CAP];

static void pagetree_rfuzz_check_box(pagetree_box box) {
    int64_t right = (int64_t)box.left + (int64_t)box.width;
    int64_t bottom = (int64_t)box.top + (int64_t)box.height;
    bool size_bad = box.width <= 0 || box.height <= 0;
    bool origin_bad = box.left < 0 || box.top < 0;
    bool far_bad = right > (int64_t)PAGETREE_SCREEN_WIDTH || bottom > (int64_t)PAGETREE_SCREEN_HEIGHT;
    if (size_bad || origin_bad || far_bad) {
        abort();
    }
}

static void pagetree_rfuzz_check_center(pagetree_box box, uint32_t center_x, uint32_t center_y) {
    int64_t right = (int64_t)box.left + (int64_t)box.width;
    int64_t bottom = (int64_t)box.top + (int64_t)box.height;
    if (center_x >= (uint32_t)PAGETREE_SCREEN_WIDTH || center_y >= (uint32_t)PAGETREE_SCREEN_HEIGHT) {
        abort();
    }
    if ((int64_t)center_x < (int64_t)box.left || (int64_t)center_x >= right) {
        abort();
    }
    if ((int64_t)center_y < (int64_t)box.top || (int64_t)center_y >= bottom) {
        abort();
    }
}

static void pagetree_rfuzz_check_find(const pagetree_doc *doc, const pagetree_item_info *info, core_str_t query) {
    pagetree_find_result res = pagetree_find(doc, info->role, query);
    if (res.status != PAGETREE_FIND_FOUND) {
        return;
    }
    pagetree_item_info target;
    if (!pagetree_item_info_get(doc, res.item, &target)) {
        abort();
    }
    if ((target.present_flags & (uint32_t)PAGETREE_FLAG_ENABLED) == 0u ||
        (target.flags & (uint32_t)PAGETREE_FLAG_ENABLED) == 0u) {
        abort();
    }
    pagetree_rfuzz_check_box(target.box);
    pagetree_rfuzz_check_center(target.box, res.center_x, res.center_y);
}

static void pagetree_rfuzz_check_first_item(const pagetree_doc *doc) {
    pagetree_item_info info;
    if (!pagetree_item_info_get(doc, 0u, &info)) {
        abort();
    }
    pagetree_rfuzz_check_find(doc, &info, core_str_from_cstr("Publish"));
    pagetree_text_result text_res = pagetree_text_equal(doc, 0u, core_str_from_cstr("hello"));
    if (text_res.status == PAGETREE_TEXT_UNUSABLE) {
        abort();
    }
}

static void pagetree_rfuzz_check_usable(const pagetree_doc *doc) {
    uint32_t ask_val = 0u;
    uint32_t count_val = 0u;
    if (!pagetree_ask(doc, &ask_val) || !pagetree_item_count(doc, &count_val)) {
        abort();
    }
    if (count_val > (uint32_t)PAGETREE_ITEMS_MAX) {
        abort();
    }
    pagetree_host_list hosts = {1u, {core_str_from_cstr("widget.test.example")}};
    pagetree_box target = {10, 10, 20, 20};
    if (pagetree_blocker(doc, NULL, NULL).status == PAGETREE_BLOCKER_UNUSABLE) {
        abort();
    }
    if (pagetree_blocker(doc, &hosts, &target).status == PAGETREE_BLOCKER_UNUSABLE) {
        abort();
    }
    if (count_val > 0u) {
        pagetree_rfuzz_check_first_item(doc);
    }
}

static const char pagetree_rfuzz_link_seed[] =
    "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2,\"at\":[2,4]}\n"
    "{\"role\":\"link\",\"name\":\"Clubs\",\"box\":[1,2,3,4],\"to\":\"https://a.test.example/biz/\",\"hit\":true}\n"
    "{\"role\":\"link\",\"name\":\"Clubs\",\"box\":[9,2,3,4],\"to\":\"http://b.test.example\"}\n"
    "{\"end\":2}\n";

static void pagetree_rfuzz_check_links(const pagetree_doc *doc) {
    pagetree_host_list hosts = {1u, {core_str_from_cstr("a.test.example")}};
    for (uint32_t index = 0u; index <= doc->item_count; index++) {
        pagetree_item_info info = {0};
        bool known = pagetree_item_info_get(doc, index, &info);
        pagetree_link_status leads = pagetree_link_leads(doc, index, &hosts, core_str_from_cstr("/biz/"));
        if ((known && info.has_to && info.role != PAGETREE_ROLE_LINK) ||
            (leads != PAGETREE_LINK_NO_ADDRESS && !info.has_to)) {
            abort();
        }
    }
}

static void pagetree_rfuzz_check_reach(const pagetree_doc *doc) {
    for (uint32_t index = 0u; index <= doc->item_count; index++) {
        pagetree_item_info info = {0};
        bool known = pagetree_item_info_get(doc, index, &info);
        int64_t centre_x = (int64_t)info.box.left + info.box.width / 2;
        int64_t centre_y = (int64_t)info.box.top + info.box.height / 2;
        pagetree_reach_status reach = pagetree_reaches(doc, index, doc->at_x, doc->at_y);
        if (reach != PAGETREE_REACH_NOT_KNOWN &&
            (!known || !doc->has_at || centre_x != (int64_t)doc->at_x || centre_y != (int64_t)doc->at_y)) {
            abort();
        }
    }
}

static void pagetree_rfuzz_seed(void) {
    core_str_t seed = core_str_from_cstr(pagetree_rfuzz_link_seed);
    if (pagetree_parse(&pagetree_rfuzz_reader, &pagetree_rfuzz_doc, seed) != PAGETREE_OK) {
        abort();
    }
    pagetree_rfuzz_check_links(&pagetree_rfuzz_doc);
    pagetree_rfuzz_check_reach(&pagetree_rfuzz_doc);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static bool seeded;
    if (!seeded) {
        pagetree_rfuzz_seed();
        seeded = true;
    }
    size_t copy_len = size < (size_t)PAGETREE_RFUZZ_CAP ? size : (size_t)PAGETREE_RFUZZ_CAP;
    for (size_t index = 0u; index < copy_len; index++) {
        pagetree_rfuzz_buf[index] = (char)data[index];
    }
    core_str_t input = {pagetree_rfuzz_buf, copy_len};
    pagetree_code code = pagetree_parse(&pagetree_rfuzz_reader, &pagetree_rfuzz_doc, input);
    if ((uint32_t)code > (uint32_t)PAGETREE_E_BAD_HIT) {
        abort();
    }
    if (code == PAGETREE_OK) {
        pagetree_rfuzz_check_usable(&pagetree_rfuzz_doc);
        pagetree_rfuzz_check_links(&pagetree_rfuzz_doc);
        pagetree_rfuzz_check_reach(&pagetree_rfuzz_doc);
    } else if (pagetree_blocker(&pagetree_rfuzz_doc, NULL, NULL).status != PAGETREE_BLOCKER_UNUSABLE) {
        abort();
    }
    return 0;
}
