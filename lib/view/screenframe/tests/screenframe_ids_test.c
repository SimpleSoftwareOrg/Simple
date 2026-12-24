#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"
#include "lib/view/screenframe/tests/screenframe_page_kit.h"

enum { IDS_LONGEST = 255, IDS_ROWS = 9 };

static const char ids_sources[] = "\"alerts\":{\"read\":\"desk.alerts\"},\"alerts_t\":{\"read\":\"desk.alerts\"},"
                                  "\"waiting\":{\"read\":\"desk.waiting\",\"rows\":2},\"t_waiting\":{\"read\":\"desk.waiting\",\"rows\":2}";
static const char ids_parts[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"alerts_list\",\"t_alerts_list\",\"waiting_list\",\"t_waiting_list\"]},"
    "{\"id\":\"alerts_list\",\"component\":\"Column\",\"children\":{\"path\":\"/alerts/rows\",\"componentId\":\"alert\"}},"
    "{\"id\":\"t_alerts_list\",\"component\":\"Column\",\"children\":{\"path\":\"/alerts_t/rows\",\"componentId\":\"alert_t\"}},"
    "{\"id\":\"waiting_list\",\"component\":\"Column\",\"children\":{\"path\":\"/waiting/rows\",\"componentId\":\"post\"}},"
    "{\"id\":\"t_waiting_list\",\"component\":\"Column\",\"children\":{\"path\":\"/t_waiting/rows\",\"componentId\":\"post_t\"}},"
    "{\"id\":\"alert\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}},"
    "{\"id\":\"alert_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}},"
    "{\"id\":\"post\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},"
    "{\"id\":\"post_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}";

static page_kit *ids_page(void) {
    page_kit *kit = page_kit_begin(screendoc_kit_small(ids_sources, ids_parts));
    if (kit == NULL) return NULL;
    for (uint32_t index = 0; index < 2; index++) kit->sources[index].state = SCREENFRAME_FAILED;
    for (uint32_t index = 2; index < PAGE_KIT_SOURCES; index++) {
        kit->sources[index].rows = page_kit_rows(page_kit_post, 0, IDS_ROWS);
        kit->sources[index].state = SCREENFRAME_ROWS;
        kit->sources[index].before = 3;
    }
    return kit;
}

static bool ids_letter(char letter, bool first) {
    if ((letter >= 'a' && letter <= 'z') || letter == '_') return true;
    return !first && letter >= '0' && letter <= '9';
}

static bool ids_sound(const page_kit *kit) {
    for (size_t index = 0; index < json_len(kit->parts); index++) {
        core_str_t name = {0};
        if (!json_get_str(json_obj_get(json_at(kit->parts, index), core_str_from_cstr("id")), &name)) return false;
        if (name.len == 0 || name.len > IDS_LONGEST) return false;
        for (size_t place = 0; place < name.len; place++) {
            if (!ids_letter(name.ptr[place], place == 0)) return false;
        }
    }
    return json_len(kit->parts) > 0;
}

static void t_names_that_look_alike_give_every_id_once(ctest_t *test) {
    static const char *const names[] = {"_state__alerts", "_state__alerts__text", "_state__alerts_t", "_state__alerts_t__text", "waiting_list__more",
                                        "waiting_list__more_text", "waiting_list__head", "waiting_list__first", "waiting_list__next", "waiting_list__rows",
                                        "t_waiting_list__more", "t_waiting_list__more_text", "t_waiting_list__head", "t_waiting_list__first",
                                        "t_waiting_list__next", "t_waiting_list__rows"};
    page_kit *kit = ids_page();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    CHECK(test, page_kit_write(kit));
    for (size_t index = 0; index < sizeof names / sizeof *names; index++) CHECK(test, page_kit_part(kit, names[index]) != NULL);
    CHECK_EQ_STR(test, page_kit_word(kit, "state__alerts"), "The alerts could not be read just now. Load the page again.");
    CHECK_EQ_STR(test, page_kit_word(kit, "state__alerts_t"), "The posts could not be read just now. Load the page again.");
}

static void t_every_id_is_one_the_renderer_takes(ctest_t *test) {
    const screenframe_tab tabs[] = {
        {.screen = {"today", 5}, .title = {"Today", 5}, .icon = {"home", 4}},
        {.screen = core_str_from_cstr("not-a \"name\""), .title = {"Week", 4}, .icon = {"info", 4}},
    };
    static const char *const names[] = {"_unsure", "_go__1", "_note__unseen__text", "_try", "_made"};
    page_kit *kit = ids_page();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->page.tabs = tabs;
    kit->page.tab_count = 2;
    kit->page.notes = &page_kit_unseen;
    kit->page.note_count = 1;
    kit->page.said = kit->page.maker = core_str_from_cstr("Ash");
    kit->page.trying = true;
    kit->page.alerts.state = SCREENFRAME_FAILED;
    CHECK(test, page_kit_write(kit) && ids_sound(kit));
    for (size_t index = 0; index < sizeof names / sizeof *names; index++) CHECK(test, page_kit_part(kit, names[index]) != NULL);
    kit->page.alerts.state = SCREENFRAME_ROWS;
    kit->page.alerts.open = 1;
    CHECK(test, page_kit_write(kit) && ids_sound(kit) && page_kit_part(kit, "_alerts__button") != NULL);
}

static void t_a_list_that_is_the_whole_screen_has_ids_of_its_own(ctest_t *test) {
    static const char part[] = "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/waiting/rows\",\"componentId\":\"post\"}},"
                               "{\"id\":\"post\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}";
    page_kit *kit = page_kit_begin(screendoc_kit_small("\"waiting\":{\"read\":\"desk.waiting\",\"rows\":2}", part));
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->page.source_count = 1;
    kit->sources[0].rows = page_kit_rows(page_kit_post, 0, IDS_ROWS);
    kit->sources[0].state = SCREENFRAME_ROWS;
    CHECK(test, page_kit_write(kit) && ids_sound(kit));
    CHECK(test, page_kit_part(kit, "_page") != NULL && page_kit_part(kit, "root__rows") != NULL && page_kit_part(kit, "root__more") != NULL);
}

CTEST_SUITE("screenframe_ids", {"names_that_look_alike_give_every_id_once", t_names_that_look_alike_give_every_id_once},
            {"every_id_is_one_the_renderer_takes", t_every_id_is_one_the_renderer_takes},
            {"a_list_that_is_the_whole_screen_has_ids_of_its_own", t_a_list_that_is_the_whole_screen_has_ids_of_its_own})
