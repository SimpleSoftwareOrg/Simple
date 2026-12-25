#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootpages/rootpages.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/sim/simfs/simfs.h"

enum { AROUND_FILES = 2, AROUND_DATA = 65536, AROUND_ROOM = 131072, AROUND_TEXT = 1024, AROUND_LINE = 256, AROUND_OWNER = 7 };

static const char AROUND_PAGES[] = "PAGE_PORT=18101\nPAGE_ORIGIN=https://club.example.org\n"
                                   "PAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n";
static const char AROUND_VIEWER[] = "demo: PAGE_VIEWER_CLIENT_ID is left out";
static const char AROUND_BLOCKS[] = "demo: PAGE_BLOCKS is left out";
static const char AROUND_NEED[] = "demo: no page server: PAGE_LINKS asks for a need that is not known";
static const char AROUND_PORT[] = "demo: no page server: PAGE_PORT is used by another part of this server or is no port";
static const char AROUND_ORIGIN[] = "demo: no page server: PAGE_ORIGIN must be https and an address of its own";
static const char AROUND_AUDIENCE[] = "demo: no page server: PAGE_AUDIENCE must be the audience of the page's own sign-in";

static uint8_t around_need_of(core_str_t name);

static root_memory around_memory;
static root_world around_world;
static root_club_page around_page;
static root_club_page around_other = {.viewers = true, .need_of = around_need_of};
static simfs_t around_disk;
static _Alignas(16) unsigned char around_room[AROUND_ROOM];
static char around_text[AROUND_TEXT];
static char around_said[AROUND_LINE];

static void around_say(void *context, const root_said *said) {
    (void)context;
    memset(around_said, 0, sizeof around_said);
    if (said->line.len < sizeof around_said) memcpy(around_said, said->line.ptr, said->line.len);
}

static bool around_ready(const char *more) {
    char why[AROUND_LINE];
    core_buf_t text;
    core_buf_t reason;
    ports_kfs_t files;
    memset(&around_memory, 0, sizeof around_memory);
    memset(around_said, 0, sizeof around_said);
    around_world.say = around_say;
    around_memory.args.port = 8080;
    around_memory.access.edge.issuer = core_str_from_cstr("https://team.example.com");
    around_memory.access.edge.audience = core_str_from_cstr("connector");
    if (!simfs_init(&around_disk, around_room, sizeof around_room, AROUND_FILES, AROUND_DATA)) return false;
    files = simfs_port(&around_disk);
    if (!core_buf_init(&text, around_text, sizeof around_text) || !core_buf_init(&reason, why, sizeof why)) return false;
    core_buf_put_str(&text, core_str_from_cstr(AROUND_PAGES));
    core_buf_put_str(&text, core_str_from_cstr(more));
    if (files.ops->replace(files.ctx, core_str_from_cstr("credentials"), around_text, core_buf_len(&text), 0600) != PORTS_KFS_OK) return false;
    return secrets_load(&around_memory.store, files, core_str_from_cstr("credentials"), &reason) == SECRETS_OK;
}

static const char *around_taken(void) {
    root_crew crew = {.world = &around_world, .memory = &around_memory, .program = "demo"};
    root_pages_take(&crew, &around_page);
    return around_said;
}

static void t_without_a_neighbour_in_the_way_the_pages_are_planned(ctest_t *test) {
    CHECK(test, around_ready("KEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\nKEYS_AUDIENCE=keys\n"));
    around_memory.args.media_port = 18102;
    around_memory.args.hooks_port = 18103;
    around_memory.args.media_origin = core_str_from_cstr("https://media.example.org");
    CHECK_EQ_STR(test, around_taken(), "");
    CHECK(test, around_memory.pages.planned);
    CHECK_EQ_U64(test, around_memory.pages.port, 18101);
}

static void t_the_audiences_of_the_connector_and_the_key_page_are_taken(ctest_t *test) {
    CHECK(test, around_ready("KEYS_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n"));
    CHECK_EQ_STR(test, around_taken(), AROUND_AUDIENCE);
    CHECK(test, !around_memory.pages.planned);
    CHECK(test, around_ready(""));
    around_memory.access.edge.audience = core_str_from_cstr("4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c");
    CHECK_EQ_STR(test, around_taken(), AROUND_AUDIENCE);
}

static void t_every_other_port_is_taken(ctest_t *test) {
    CHECK(test, around_ready(""));
    around_memory.args.port = 18101;
    CHECK_EQ_STR(test, around_taken(), AROUND_PORT);
    CHECK(test, around_ready(""));
    around_memory.args.media_port = 18101;
    CHECK_EQ_STR(test, around_taken(), AROUND_PORT);
    CHECK(test, around_ready(""));
    around_memory.args.hooks_port = 18101;
    CHECK_EQ_STR(test, around_taken(), AROUND_PORT);
    CHECK(test, around_ready("KEYS_PORT=18101\n"));
    CHECK_EQ_STR(test, around_taken(), AROUND_PORT);
}

static void t_every_other_origin_is_taken(ctest_t *test) {
    CHECK(test, around_ready("KEYS_ORIGIN=https://club.example.org\n"));
    CHECK_EQ_STR(test, around_taken(), AROUND_ORIGIN);
    CHECK(test, around_ready(""));
    around_memory.args.media_origin = core_str_from_cstr("https://club.example.org");
    CHECK_EQ_STR(test, around_taken(), AROUND_ORIGIN);
    for (uint8_t place = 0; place < ROOT_ORIGINS; place++) {
        CHECK(test, around_ready(""));
        for (uint8_t index = 0; index < place; index++) around_memory.args.origins[index] = core_str_from_cstr("https://other.example.org");
        around_memory.args.origins[place] = core_str_from_cstr("https://club.example.org");
        around_memory.args.origin_count = (place + 1u) & UINT8_MAX;
        CHECK_EQ_STR(test, around_taken(), AROUND_ORIGIN);
    }
}

static const char *around_viewer(const char *more, bool viewers) {
    if (!around_ready(more)) return "not ready";
    around_page.viewers = viewers;
    return around_taken();
}

static void t_the_viewer_is_taken_only_where_the_program_knows_viewers(ctest_t *test) {
    CHECK_EQ_STR(test, around_viewer("PAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n", true), "");
    CHECK(test, around_memory.pages.planned);
    CHECK(test, core_str_eq(around_memory.pages.viewer, core_str_from_cstr("0123456789abcdef0123456789abcdef.access")));
    CHECK_EQ_STR(test, around_viewer("PAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n", false), AROUND_VIEWER);
    CHECK(test, around_memory.pages.planned && around_memory.pages.viewer.len == 0);
}

static void t_a_wrong_viewer_is_left_out_and_the_pages_run(ctest_t *test) {
    CHECK_EQ_STR(test, around_viewer("PAGE_VIEWER_CLIENT_ID=*\n", true), AROUND_VIEWER);
    CHECK(test, around_memory.pages.planned && around_memory.pages.viewer.len == 0);
    CHECK_EQ_STR(test, around_viewer("PAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n"
                                     "ACCESS_READER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n", true), AROUND_VIEWER);
    CHECK(test, around_memory.pages.planned && around_memory.pages.viewer.len == 0);
    CHECK_EQ_STR(test, around_viewer("", true), "");
    CHECK(test, around_memory.pages.planned && around_memory.pages.viewer.len == 0);
}

static uint8_t around_need_of(core_str_t name) {
    return core_str_eq(name, core_str_from_cstr("owner")) ? AROUND_OWNER : ROOT_PAGE_NEED_NONE;
}

static const char *around_blocks(const char *more, const root_club_page *switched) {
    if (!around_ready(more)) return "not ready";
    around_page.viewers = true;
    around_page.need_of = around_need_of;
    around_page.switched = switched;
    return around_taken();
}

static void t_one_setting_turns_the_pages_of_several_blocks_on(ctest_t *test) {
    CHECK_EQ_STR(test, around_blocks("", &around_other), "");
    CHECK(test, around_memory.pages.planned && around_memory.pages.page == &around_page);
    CHECK_EQ_STR(test, around_blocks("PAGE_BLOCKS=off\n", &around_other), "");
    CHECK(test, around_memory.pages.planned && around_memory.pages.page == &around_page);
    CHECK_EQ_STR(test, around_blocks("PAGE_BLOCKS=on\n", &around_other), "");
    CHECK(test, around_memory.pages.planned && around_memory.pages.page == &around_other);
}

static void t_an_unclear_setting_leaves_the_first_page(ctest_t *test) {
    CHECK_EQ_STR(test, around_blocks("PAGE_BLOCKS=yes\n", &around_other), AROUND_BLOCKS);
    CHECK(test, around_memory.pages.planned && around_memory.pages.page == &around_page);
    CHECK_EQ_STR(test, around_blocks("PAGE_BLOCKS=on\n", NULL), AROUND_BLOCKS);
    CHECK(test, around_memory.pages.planned && around_memory.pages.page == &around_page);
}

static void t_a_link_keeps_its_need_and_an_unknown_one_opens_no_page(ctest_t *test) {
    CHECK_EQ_STR(test, around_blocks("PAGE_LINKS=keys:owner=https://keys.example.org;site=https://www.example.org\n", NULL), "");
    CHECK_EQ_U64(test, around_memory.pages.link_count, 2);
    CHECK_EQ_U64(test, around_memory.pages.links[0].need, AROUND_OWNER);
    CHECK_EQ_U64(test, around_memory.pages.links[1].need, ROOT_PAGE_NEED_NONE);
    CHECK_EQ_STR(test, around_blocks("PAGE_LINKS=keys:boss=https://keys.example.org\n", NULL), AROUND_NEED);
    CHECK(test, !around_memory.pages.planned && around_memory.pages.link_count == 0);
    CHECK_EQ_STR(test, around_blocks("PAGE_BLOCKS=on\nPAGE_LINKS=keys:boss=https://keys.example.org\n", &around_other), AROUND_NEED);
    CHECK(test, !around_memory.pages.planned);
}

CTEST_SUITE("rootpages_around",
            {"one_setting_turns_the_pages_of_several_blocks_on", t_one_setting_turns_the_pages_of_several_blocks_on},
            {"an_unclear_setting_leaves_the_first_page", t_an_unclear_setting_leaves_the_first_page},
            {"a_link_keeps_its_need_and_an_unknown_one_opens_no_page", t_a_link_keeps_its_need_and_an_unknown_one_opens_no_page},
            {"without_a_neighbour_in_the_way_the_pages_are_planned", t_without_a_neighbour_in_the_way_the_pages_are_planned},
            {"the_audiences_of_the_connector_and_the_key_page_are_taken", t_the_audiences_of_the_connector_and_the_key_page_are_taken},
            {"every_other_port_is_taken", t_every_other_port_is_taken},
            {"the_viewer_is_taken_only_where_the_program_knows_viewers", t_the_viewer_is_taken_only_where_the_program_knows_viewers},
            {"a_wrong_viewer_is_left_out_and_the_pages_run", t_a_wrong_viewer_is_left_out_and_the_pages_run},
            {"every_other_origin_is_taken", t_every_other_origin_is_taken})
