#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenfile/tests/screenfile_kit.h"

enum { FILE_CALM_BYTES = 512, FILE_LETTERS = 192, FILE_PARTS_MOST = 160, FILE_PART_BYTES = 96, FILE_COLUMN = 20, FILE_TIGHT_BYTES = 2048 };

typedef struct file_case {
    const char *from;
    const char *into;
    const char *says;
} file_case;

static void file_all(ctest_t *test, bool page, const file_case *cases, size_t count) {
    const char *whole = page ? file_kit_page : file_kit_block;
    for (size_t index = 0; index < count; index++) {
        core_str_t text = file_kit_changed(whole, cases[index].from, cases[index].into);
        CHECK_EQ_STR(test, text.len > 0 ? "" : cases[index].from, "");
        const char *said = page ? file_kit_page_check("shelf", text) : file_kit_check("loans", text);
        if (cases[index].says[0] == '\0') CHECK_EQ_STR(test, said, "");
        CHECK_EQ_STR(test, strstr(said, cases[index].says) != NULL ? cases[index].says : said, cases[index].says);
    }
}

static void t_a_block_is_read_whole(ctest_t *test) {
    const screenfile_desk *desk = file_kit_begin(FILE_KIT_ROOM_BYTES);
    const screenfile_ask ask = {.name = core_str_from_cstr("loans"), .text = core_str_from_cstr(file_kit_block), .number = 7};
    const screenfile_block *block = screenfile_block_read(desk, &ask);
    CHECK_EQ_STR(test, file_kit_said(), "");
    CHECK(test, block != NULL);
    if (block == NULL) return;
    CHECK_EQ_STR(test, block->row.name, "loans");
    CHECK_EQ_STR(test, block->row.title, "Loans");
    CHECK_EQ_STR(test, block->row.says, "Which books are out.");
    CHECK_EQ_U64(test, block->row.number, 7);
    CHECK_EQ_U64(test, block->row.setting_count, 1);
    CHECK_EQ_STR(test, block->row.settings[0].key, "many");
    CHECK(test, block->row.card && !block->row.quiet && block->has_narrow && !block->has_pressed);
    CHECK_EQ_U64(test, block->drawn.source_count, 1);
    CHECK_EQ_STR(test, block->drawn.sources[0].look->read, "library.loans");
    CHECK_EQ_STR(test, block->drawn.sources[0].also[0], "id");
    CHECK(test, strstr(block->drawn.document, "\"day\"") != NULL);
    CHECK_EQ_STR(test, block->words[0].name, "Loans");
    CHECK_EQ_STR(test, block->words[0].many, "lines");
}

static void t_a_narrow_form_draws_only_the_parts_it_needs(ctest_t *test) {
    const screenfile_desk *desk = file_kit_begin(FILE_KIT_ROOM_BYTES);
    const screenfile_ask ask = {.name = core_str_from_cstr("loans"), .text = core_str_from_cstr(file_kit_block), .form = SCREENFILE_NARROW};
    const screenfile_block *block = screenfile_block_read(desk, &ask);
    CHECK(test, block != NULL && strstr(block->drawn.document, "\"day\"") == NULL && strstr(block->drawn.document, "\"title\"") != NULL);
}

static void t_what_a_block_may_say(ctest_t *test) {
    static const file_case cases[] = {
        {"\"icon\":\"home\",", "", ""},
        {"\"need\":[\"basic\"]", "\"need\":[\"own\"]", ""},
        {"\"need\":[\"basic\"]", "\"need\":[\"owner\"]", ""},
        {"\"need\":[\"basic\"]", "\"need\":[\"money 1\"]", ""},
        {"\"also\":[\"id\"]", "\"rows\":3", ""},
        {"\"also\":[\"id\"]", "\"arguments\":{\"brand\":2}", ""},
        {"\"also\":[\"id\"]", "\"words\":{\"calm\":\"No book is out.\",\"one\":\"book\",\"many\":\"books\"}", ""},
        {"\"also\":[\"id\"]", "\"rows\":1,\"words\":{\"calm\":\"None.\",\"one\":\"book\",\"many\":\"books\",\"more\":\"Later\"}", ""},
        {"\"card\":true", "\"card\":true,\"leads\":[\"book is out\",\"books are out\"]", ""},
    };
    file_all(test, false, cases, sizeof cases / sizeof cases[0]);
}

static core_str_t file_words(const char *whole, const char *from, const char *calm) {
    static char words[FILE_CALM_BYTES];
    (void)snprintf(words, sizeof words, "\"words\":{\"calm\":%s}", calm);
    return file_kit_changed(whole, from, words);
}

static void t_which_words_an_empty_block_may_have(ctest_t *test) {
    static const struct { const char *calm; const char *says; } cases[] = {
        {"\"No book in ${many} days.\"", ""},
        {"[{\"text\":\"No book.\"}]", ""},
        {"[{\"when\":\"viewer\",\"text\":\"a\"},{\"when\":\"closed\",\"text\":\"b\"},{\"when\":\"tonight\",\"text\":\"c\"},"
         "{\"setting\":\"many\",\"is\":\"3\",\"text\":\"d\"},{\"text\":\"e\"}]",
         ""},
        {"[]", "words.calm: is a text or a list of 1 to 6 cases."},
        {"7", "calm: is needed here as text."},
        {"\"No book in ${days} days.\"", "words.calm: between ${ and } stands the key of a setting of this block."},
        {"\"No book in ${many days.\"", "words.calm: between ${ and } stands the key"},
        {"[{\"when\":\"rain\",\"text\":\"a\"},{\"text\":\"b\"}]", "sources[0].words.calm[0].when: is viewer, closed or tonight."},
        {"[{\"when\":\"viewer\",\"text\":\"a\"}]", "sources[0].words.calm[0].when: stands in every case but the last one."},
        {"[{\"text\":\"a\"},{\"text\":\"b\"}]", "sources[0].words.calm[0].when: stands in every case but the last one."},
        {"[{\"setting\":\"few\",\"is\":\"3\",\"text\":\"a\"},{\"text\":\"b\"}]", "sources[0].words.calm[0].setting: is no setting of this block."},
        {"[{\"setting\":\"many\",\"is\":\"12\",\"text\":\"a\"},{\"text\":\"b\"}]", "sources[0].words.calm[0].is: is no value of this setting."},
        {"[{\"setting\":\"many\",\"when\":\"viewer\",\"is\":\"3\",\"text\":\"a\"},{\"text\":\"b\"}]", "when: is not known here."},
        {"[{\"when\":\"viewer\"},{\"text\":\"b\"}]", "sources[0].words.calm[0].text: is needed here as text."},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const char *said = file_kit_check("loans", file_words(file_kit_block, "\"also\":[\"id\"]", cases[index].calm));
        CHECK_EQ_STR(test, cases[index].says[0] == '\0' || strstr(said, cases[index].says) == NULL ? said : cases[index].says, cases[index].says);
    }
}

static void t_a_calm_text_is_measured_with_the_longest_value(ctest_t *test) {
    static const char tight[] = "{\"name\":\"loans\",\"title\":\"Loans\",\"says\":\"Which books are out.\",\"need\":[\"basic\"],"
                                "\"settings\":[{\"key\":\"shelf\",\"title\":\"Where\",\"first\":\"in\",\"choices\":[\"in\",\"from the shelf\"]}],"
                                "\"sources\":[{\"name\":\"loans\",\"read\":\"library.loans\",HERE}],"
                                "\"document\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Out\"}]}";
    static char calm[FILE_CALM_BYTES];
    calm[0] = '"';
    memset(calm + 1, 'x', FILE_LETTERS);
    memcpy(calm + 1 + FILE_LETTERS, "${shelf}\"", sizeof "${shelf}\"");
    const char *said = file_kit_check("loans", file_words(tight, "HERE", calm));
    CHECK(test, strstr(said, "sources[0].words.calm: is too long with the longest value of its settings.") != NULL);
    memmove(calm + 1, calm + 1 + FILE_LETTERS / 2, strlen(calm) - FILE_LETTERS / 2);
    CHECK(test, strstr(file_kit_check("loans", file_words(tight, "HERE", calm)), "words.calm") == NULL);
}

static const char *file_calm_now(const screenfile_block *block, const screenfile_now *now, core_arena_t *room) {
    return screenfile_words_now(block, now, room)[0].calm;
}

static void t_an_empty_block_says_the_first_case_that_fits(ctest_t *test) {
    const screenfile_desk *desk = file_kit_begin(FILE_KIT_ROOM_BYTES);
    static const char calm[] = "[{\"when\":\"viewer\",\"text\":\"Nobody.\"},{\"when\":\"closed\",\"text\":\"Closed.\"},{\"when\":\"tonight\","
                               "\"text\":\"No other in ${many}.\"},{\"setting\":\"many\",\"is\":\"1\",\"text\":\"None.\"},"
                               "{\"text\":\"${many} and ${many}\"}]";
    const screenfile_ask ask = {.name = core_str_from_cstr("loans"), .text = file_words(file_kit_block, "\"also\":[\"id\"]", calm)};
    const screenfile_block *block = screenfile_block_read(desk, &ask);
    pageblocks_value many = {.name = core_str_from_cstr("many"), .value = core_str_from_cstr("7")};
    screenfile_now now = {.values = &many, .value_count = 1};
    CHECK(test, block != NULL);
    if (block == NULL) return;
    CHECK_EQ_STR(test, block->words[0].calm, "${many} and ${many}");
    CHECK_EQ_STR(test, file_calm_now(block, &now, desk->room), "7 and 7");
    many.value = core_str_from_cstr("1");
    CHECK_EQ_STR(test, file_calm_now(block, &now, desk->room), "None.");
    now.tonight = true;
    CHECK_EQ_STR(test, file_calm_now(block, &now, desk->room), "No other in 1.");
    now.closed = true;
    CHECK_EQ_STR(test, file_calm_now(block, &now, desk->room), "Closed.");
    now.viewer = true;
    CHECK_EQ_STR(test, file_calm_now(block, &now, desk->room), "Nobody.");
}

static void t_what_a_block_may_not_say(ctest_t *test) {
    static const file_case cases[] = {
        {"{\"name\":\"loans\"", "[\"loans\"", "document: is no JSON object."},
        {"\"name\":\"loans\"", "\"name\":\"days\"", "name: must be the name it is stored under."},
        {"\"title\":\"Loans\"", "\"title\":\"\"", "title: is needed here as text."},
        {"\"title\":\"Loans\"", "\"title\":\"Loans that are out of the library this week\"", "title: is too long."},
        {"\"title\":\"Loans\"", "\"title\":\"Lo\\u0000ans\"", "holds a zero byte"},
        {"\"card\":true", "\"card\":1", "card: is true or false."},
        {"\"card\":true", "\"beside\":true,\"aside\":true", "beside: and 'aside' cannot both be true."},
        {"\"card\":true", "\"hidden\":true", "hidden: is not known here."},
        {"\"card\":true", "\"card\":true,\"leads\":[\"book. Out\",\"books\"]", "leads: are texts"},
        {"\"card\":true", "\"leads\":[\"book is out\",\"books are out\"]", "leads: needs 'card'"},
        {"\"need\":[\"basic\"]", "\"need\":[]", "need: is"},
        {"\"need\":[\"basic\"]", "\"need\":[\"money 3\"]", "need: is"},
        {"\"need\":[\"basic\"]", "\"need\":[\"money 1\",\"money 1\"]", "need: is"},
        {"\"need\":[\"basic\"]", "\"need\":\"basic\"", "need: is"},
    };
    file_all(test, false, cases, sizeof cases / sizeof cases[0]);
}

static void t_what_a_block_may_not_ask_and_draw(ctest_t *test) {
    static const file_case cases[] = {
        {"\"first\":\"5\"", "\"first\":\"12\"", "settings[0].first"},
        {"\"counts\":\"books\"", "\"count\":\"books\"", "settings[0].count: is not known here."},
        {"library.loans", "library.secrets", "sources[0].read: is no read of this program."},
        {"\"name\":\"loans\",\"read\"", "\"name\":\"page\",\"read\"", "sources[0].name"},
        {"\"also\":[\"id\"]", "\"also\":[\"no_such\"]", "sources: 'from' or 'also' names"},
        {"\"also\":[\"id\"]", "\"extra\":true", "extra"},
        {"\"also\":[\"id\"]", "\"rows\":0", "sources[0].rows"},
        {"\"also\":[\"id\"]", "\"given\":[[\"night\",\"night\"]]", "sources[0].given"},
        {"\"also\":[\"id\"]", "\"from\":[[\"night\",\"loans\"]]", "sources[0].from"},
        {"\"settings\":", "\"join\":{\"name\":\"both\",\"read\":\"library.none\"},\"settings\":", "join.read: is no join of this program."},
        {"{\"@path\":\"day\"}", "{\"@path\":\"price\"}", "price"},
        {"\"id\":\"book\"", "\"id\":\"day\"", "stands twice in this list."},
        {"\"component\":\"Row\"", "\"component\":\"Window\"", "Window"},
        {"\"narrow\":[{\"id\":\"loan\"", "\"narrow\":[{\"id\":\"lost\"", "narrow: a part is missing"},
        {"\"narrow\":[", "\"narrow\":[],\"pressed\":[", "narrow: is a list of parts."},
    };
    file_all(test, false, cases, sizeof cases / sizeof cases[0]);
}

static void t_money_is_not_for_everybody(ctest_t *test) {
    static const file_case open[] = {{"{\"@path\":\"day\"}", "{\"@path\":\"fee\"}", "need: asks for less"},
                                     {"library.loans", "library.case", "need: asks for less"}};
    file_all(test, false, open, sizeof open / sizeof open[0]);
    core_str_t text = file_kit_changed(file_kit_block, "\"need\":[\"basic\"]", "\"need\":[\"money 1\"]");
    CHECK_EQ_STR(test, file_kit_check("loans", text), "");
}

static void t_several_faults_are_all_named(ctest_t *test) {
    core_str_t text = file_kit_changed(file_kit_block, "\"title\":\"Loans\",\"says\":\"Which books are out.\"", "\"title\":7,\"says\":8,\"more\":9");
    const char *said = file_kit_check("loans", text);
    CHECK(test, strstr(said, "title: ") != NULL && strstr(said, "says: ") != NULL && strstr(said, "more: ") != NULL);
}

static void file_column(core_buf_t *out, const char *name, char letter, uint32_t count) {
    char part[FILE_PART_BYTES];
    (void)snprintf(part, sizeof part, "{\"id\":\"%s\",\"component\":\"Column\",\"children\":[", name);
    core_buf_put_str(out, core_str_from_cstr(part));
    for (uint32_t index = 0; index < count; index++) {
        (void)snprintf(part, sizeof part, "%s\"%c%u\"", index > 0 ? "," : "", letter, (unsigned)index);
        core_buf_put_str(out, core_str_from_cstr(part));
    }
    core_buf_put_str(out, core_str_from_cstr("]}"));
}

static uint32_t file_few(uint32_t count) {
    return count < FILE_COLUMN ? count : FILE_COLUMN;
}

static core_str_t file_parts(uint32_t parts) {
    static char text[SCREENFILE_TEXT_BYTES * 2];
    core_buf_t out;
    const uint32_t columns = (parts + FILE_COLUMN - 2) / FILE_COLUMN;
    if (!core_buf_init(&out, text, sizeof text)) return (core_str_t){0};
    core_buf_put_str(&out, core_str_from_cstr("{\"name\":\"many\",\"title\":\"Many\",\"need\":[\"basic\"],\"sources\":[],\"document\":["));
    file_column(&out, "root", 'a', columns);
    uint32_t left = parts - 1;
    for (uint32_t column = 0; column < columns; column++) {
        char part[FILE_PART_BYTES];
        const char letter = (char)('b' + (char)column);
        (void)snprintf(part, sizeof part, "a%u", (unsigned)column);
        core_buf_put_char(&out, ',');
        file_column(&out, part, letter, file_few(left) - 1);
        for (uint32_t index = 0; index + 1 < file_few(left); index++) {
            (void)snprintf(part, sizeof part, ",{\"id\":\"%c%u\",\"component\":\"Text\",\"text\":\"Line\"}", letter, (unsigned)index);
            core_buf_put_str(&out, core_str_from_cstr(part));
        }
        left -= file_few(left);
    }
    core_buf_put_str(&out, core_str_from_cstr("]}"));
    return core_buf_overflow(&out) ? (core_str_t){0} : core_buf_str(&out);
}

static void t_a_block_has_160_parts_and_not_one_more(ctest_t *test) {
    CHECK_EQ_STR(test, file_kit_check("many", file_parts(FILE_PARTS_MOST)), "");
    CHECK(test, file_kit_check("many", file_parts(FILE_PARTS_MOST + 1))[0] != '\0');
}

static void t_without_room_a_block_is_no_block(ctest_t *test) {
    const screenfile_ask ask = {.name = core_str_from_cstr("loans"), .text = core_str_from_cstr(file_kit_block)};
    for (size_t room = 64; room < FILE_TIGHT_BYTES; room *= 2) {
        const screenfile_desk *desk = file_kit_begin(room);
        CHECK(test, screenfile_block_read(desk, &ask) == NULL && core_arena_mark(desk->room) == 0);
        CHECK(test, strstr(file_kit_said(), "no room left") != NULL);
    }
}

static void t_a_page_is_read_whole(ctest_t *test) {
    const screenfile_desk *desk = file_kit_begin(FILE_KIT_ROOM_BYTES);
    const screenfile_page *page =
        screenfile_page_read(desk, &(screenfile_ask){.name = core_str_from_cstr("shelf"), .text = core_str_from_cstr(file_kit_page)});
    CHECK_EQ_STR(test, file_kit_said(), "");
    CHECK(test, page != NULL);
    if (page == NULL) return;
    CHECK_EQ_STR(test, page->address.pattern, "/shelf");
    CHECK_EQ_STR(test, page->address.title, "The shelf");
    CHECK_EQ_STR(test, page->short_title, "Shelf");
    CHECK_EQ_STR(test, page->icon, "home");
    CHECK_EQ_U64(test, page->menu_place, 3);
    CHECK_EQ_STR(test, page->menu_with, "");
    CHECK_EQ_U64(test, page->menu_with_place, 0);
    CHECK_EQ_U64(test, page->entry_count, 2);
    CHECK_EQ_STR(test, page->entries[0].block, "loans");
    CHECK_EQ_U64(test, page->entries[0].width, SCREENFILE_HALF);
    CHECK_EQ_U64(test, page->entries[0].value_count, 1);
    CHECK_EQ_STR(test, page->entries[0].values[0].key, "many");
    CHECK_EQ_STR(test, page->entries[0].values[0].value, "7");
    CHECK_EQ_STR(test, page->entries[1].title, "This week");
    CHECK(test, page->entries[1].self_titled && page->entries[1].counts && page->entries[1].width == SCREENFILE_OWN);
}

static void t_what_a_page_may_not_say(ctest_t *test) {
    static const file_case cases[] = {
        {"\"address\":\"/shelf\",", "", "address: is needed here as text."},
        {"\"place\":3", "\"place\":0", "menu.place: is a whole number from 1."},
        {"\"place\":3", "\"place\":1001", "place: is a whole number inside its limits."},
        {"\"place\":3", "\"place\":3,\"order\":1", "order: is not known here."},
        {"\"place\":3", "\"place\":3,\"with\":{\"place\":4}", "menu.with.page: is missing."},
        {"\"place\":3", "\"place\":3,\"with\":{\"page\":\"desk\"}", "menu.with.place: is a whole number from 1."},
        {"\"place\":3", "\"place\":3,\"with\":{\"page\":\"desk\",\"place\":1001}", "place: is a whole number inside its limits."},
        {"\"place\":3", "\"place\":3,\"with\":{\"page\":\"desk\",\"place\":4,\"icon\":\"home\"}", "icon: is not known here."},
        {"\"place\":3", "\"place\":3,\"with\":\"desk\"", "menu.with.page: is missing."},
        {"\"address\":\"/shelf\"", "\"address\":\"/shelf/{line}\"", "menu: leads only"},
        {"\"width\":\"half\"", "\"width\":\"wide\"", "blocks[0].width: is full, half, third or broad."},
        {"\"width\":\"half\"", "\"weight\":2", "blocks[0].weight: is not known here."},
        {"{\"many\":\"7\"}", "{\"many\":7}", "blocks[0].settings: holds texts of 1 to 64 bytes."},
        {"{\"many\":\"7\"}", "[\"many\"]", "blocks[0].settings: is an object of at most 8 texts."},
        {"\"block\":\"days\"", "\"block\":\"\"", "blocks[1].block: is needed here as text."},
        {"\"need\":[\"basic\"]", "\"need\":[\"all\"]", "need: is"},
        {"\"blocks\":[", "\"blocks\":7,\"more\":[", "blocks: is a list"},
        {"\"blocks\":[", "\"blocks\":[],\"more\":[", "blocks: names no block, so the page would be empty."},
        {"{\"block\":\"days\"",
         "{\"block\":\"loans\"},{\"block\":\"loans\"},{\"block\":\"loans\"},"
         "{\"block\":\"loans\"},{\"block\":\"loans\"},{\"block\":\"loans\"},"
         "{\"block\":\"loans\"},{\"block\":\"loans\"},{\"block\":\"loans\"},"
         "{\"block\":\"loans\"},{\"block\":\"loans\"},{\"block\":\"days\"",
         "blocks: is a list of at most 12 blocks."},
    };
    file_all(test, true, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_glance_says_what_a_block_reads(ctest_t *test) {
    const screenfile_desk *desk = file_kit_begin(FILE_KIT_ROOM_BYTES);
    screenfile_glance glance;
    CHECK(test, screenfile_glance_at(desk, &(screenfile_ask){.name = core_str_from_cstr("loans"), .text = core_str_from_cstr(file_kit_block)}, &glance));
    CHECK_EQ_U64(test, glance.look_count, 1);
    CHECK_EQ_STR(test, glance.looks[0]->read, "library.loans");
    CHECK(test, glance.need.kind == SCREENBLOCK_BASIC && !glance.beside && !glance.aside && !glance.broad);
    CHECK(test, core_arena_mark(desk->room) == 0 && core_arena_mark(desk->scratch) == 0);
    CHECK(test, !screenfile_glance_at(desk, &(screenfile_ask){.name = core_str_from_cstr("days"), .text = core_str_from_cstr(file_kit_block)}, &glance));
}

static void t_a_block_number_above_limits_is_refused(ctest_t *test) {
    const screenfile_desk *desk = file_kit_begin(FILE_KIT_ROOM_BYTES);
    const screenfile_ask ask = {.name = core_str_from_cstr("loans"), .text = core_str_from_cstr(file_kit_block), .number = (uint32_t)UINT16_MAX + 1u};
    CHECK(test, screenfile_block_read(desk, &ask) == NULL);
    CHECK(test, strstr(file_kit_said(), "number: is a whole number inside its limits.") != NULL);
}

static void t_page_when_accepts_broad_and_refuses_unknown(ctest_t *test) {
    static const char *const valid[] = {"\"when\":\"wide\"", "\"when\":\"narrow\"", "\"when\":\"broad\"", "\"when\":\"not_broad\""};
    for (size_t index = 0; index < sizeof valid / sizeof valid[0]; index++) {
        char part[64];
        (void)snprintf(part, sizeof part, "\"block\":\"days\",%s", valid[index]);
        core_str_t text = file_kit_changed(file_kit_page, "\"block\":\"days\"", part);
        CHECK_EQ_STR(test, file_kit_page_check("shelf", text), "");
    }
    core_str_t bad = file_kit_changed(file_kit_page, "\"block\":\"days\"", "\"block\":\"days\",\"when\":\"huge\"");
    CHECK(test, strstr(file_kit_page_check("shelf", bad), "blocks[1].when: is wide, narrow, broad or not_broad.") != NULL);
}

CTEST_SUITE("screenfile", {"a_block_is_read_whole", t_a_block_is_read_whole},
            {"a_narrow_form_draws_only_the_parts_it_needs", t_a_narrow_form_draws_only_the_parts_it_needs},
            {"what_a_block_may_say", t_what_a_block_may_say},
            {"which_words_an_empty_block_may_have", t_which_words_an_empty_block_may_have},
            {"a_calm_text_is_measured_with_the_longest_value", t_a_calm_text_is_measured_with_the_longest_value},
            {"an_empty_block_says_the_first_case_that_fits", t_an_empty_block_says_the_first_case_that_fits},
            {"what_a_block_may_not_say", t_what_a_block_may_not_say},
            {"what_a_block_may_not_ask_and_draw", t_what_a_block_may_not_ask_and_draw},
            {"money_is_not_for_everybody", t_money_is_not_for_everybody},
            {"several_faults_are_all_named", t_several_faults_are_all_named},
            {"a_block_has_160_parts_and_not_one_more", t_a_block_has_160_parts_and_not_one_more},
            {"without_room_a_block_is_no_block", t_without_room_a_block_is_no_block},
            {"a_page_is_read_whole", t_a_page_is_read_whole},
            {"what_a_page_may_not_say", t_what_a_page_may_not_say},
            {"page_when_accepts_broad_and_refuses_unknown", t_page_when_accepts_broad_and_refuses_unknown},
            {"a_glance_says_what_a_block_reads", t_a_glance_says_what_a_block_reads},
            {"a_block_number_above_limits_is_refused", t_a_block_number_above_limits_is_refused})
