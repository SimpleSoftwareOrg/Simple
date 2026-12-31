#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"
#include "lib/view/screendoc/tests/screendoc_crowd_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"
#include "lib/view/screenframe/tests/screenframe_page_kit.h"

enum { ROOM_ROWS = 40, ROOM_DRAWN_ROWS = 30, ROOM_WORDS = 5 };

static core_str_t room_str(const char *words) {
    return core_str_from_cstr(words);
}

static const char *room_words(uint32_t bytes) {
    static char unit[16384];
    core_buf_t out;
    (void)core_buf_init(&out, unit, sizeof unit);
    core_buf_put_str(&out, room_str("{\"id\":\"n#\",\"title\":\""));
    for (uint32_t index = 0; index < bytes; index++) core_buf_put_char(&out, 'a');
    core_buf_put_str(&out, room_str("\",\"position\":\"Host\",\"day_words\":\"Friday\"}"));
    return core_buf_cstr(&out);
}

static blockpage_kit *room_with(uint32_t blocks, uint32_t heavy, uint32_t bytes) {
    blockpage_kit *kit = blockpage_kit_begin(blocks);
    kit->units[heavy] = room_words(bytes);
    kit->counts[heavy] = 1;
    return kit;
}

static const char *room_four(void) {
    static const char parts[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},"
        "{\"id\":\"night\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":"
        "\"${title}${title}${title}${title}\"}}}";
    return screendoc_kit_small("\"nights\":{\"read\":\"diary.upcoming\"}", parts);
}

static void t_a_text_over_the_limit_of_the_renderer_stays_in_its_block(ctest_t *test) {
    blockpage_kit *kit = room_with(3, 2, 8192);
    CHECK(test, blockpage_kit_write(kit) && json_len(blockpage_kit_at(kit, "b3/nights/rows")) == 1);
    kit = room_with(3, 2, 8193);
    CHECK(test, blockpage_kit_write(kit) && kit->turns == 0 && kit->folds == 0);
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b3"), "_b3__rule _b3__line");
    CHECK(test, blockpage_kit_shows(kit, "Coming nights: too long for this page now."));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/rows")), 2);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b2/shifts/rows")), 2);
}

static void t_twelve_full_lists_give_a_page(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(12);
    kit->count = ROOM_ROWS;
    kit->unit = "{\"id\":\"n#\",\"title\":\"Night #\"}";
    for (uint32_t index = 0; index < 12; index++) kit->documents[index] = kit->documents[0];
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, kit->turns >= 1 && kit->turns <= 4 && kit->folds == 0);
    size_t rows = json_len(blockpage_kit_at(kit, "b1/nights/rows"));
    CHECK(test, rows >= 3 && rows < ROOM_ROWS);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b2/nights/rows")), rows);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b12/nights/rows")), rows);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b12/nights/more")), 1);
}

static void t_long_rows_are_cut_and_the_last_blocks_fold(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(12);
    kit->count = ROOM_ROWS;
    kit->unit = room_words(900);
    kit->blocks[11].open = room_str("/nights/list");
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, kit->turns <= 4 && kit->folds > 0 && kit->folds < 12);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/rows")), 3);
    CHECK(test, strcmp(blockpage_kit_words(kit, "b12/_line"), "Coming nights: too long for this page now.") == 0);
    CHECK(test, blockpage_kit_part(kit, "_b12__open") != NULL && blockpage_kit_part(kit, "_b11__open") == NULL);
}

static void t_a_block_too_heavy_folds_and_its_neighbours_stay(ctest_t *test) {
    blockpage_kit *kit = room_with(12, 1, 5700);
    kit->documents[2] = kit->documents[0];
    kit->counts[1] = 40;
    kit->units[2] = "{\"id\":\"n#\",\"title\":\"Night #\"}";
    kit->counts[2] = 20;
    CHECK(test, blockpage_kit_write(kit) && kit->turns == 0 && kit->folds == 1);
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b2"), "_b2__rule _b2__line");
    CHECK(test, blockpage_kit_part(kit, "b1__root") != NULL);
    CHECK(test, blockpage_kit_part(kit, "b12__root") != NULL);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b3/nights/rows")), 20);
}

static void t_a_first_block_too_heavy_leaves_the_others(ctest_t *test) {
    blockpage_kit *kit = room_with(2, 0, 7000);
    kit->documents[0] = room_four();
    CHECK(test, blockpage_kit_write(kit) && kit->folds == 1);
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b1"), "_b1__line");
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b2/nights/rows")), 2);
}

static void t_a_page_of_one_heavy_block_keeps_its_head_and_menu(ctest_t *test) {
    static const blockpage_entry entries[] = {{.address = {"/", 1}, .title = {"Tonight", 7}}, {.address = {"/nights", 7}, .title = {"Nights", 6}}};
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->page.entries = entries;
    kit->page.entry_count = 2;
    kit->count = ROOM_ROWS;
    kit->unit = room_words(8100);
    CHECK(test, blockpage_kit_write(kit) && kit->folds == 1);
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b1"), "_b1__line");
    CHECK(test, blockpage_kit_part(kit, "_title") != NULL && blockpage_kit_part(kit, "_menu") != NULL);
    kit->unit = room_words(6000);
    CHECK(test, blockpage_kit_write(kit) && json_len(blockpage_kit_at(kit, "b1/nights/rows")) == 3);
}

static core_str_t room_long(const char *begin, size_t bytes) {
    static char words[ROOM_WORDS][BLOCKPAGE_WORDS_BYTES];
    static uint32_t turn;
    turn = (turn + 1) % ROOM_WORDS;
    memset(words[turn], 'a', sizeof words[turn]);
    memcpy(words[turn], begin, strlen(begin));
    return (core_str_t){.ptr = words[turn], .len = bytes};
}

static void room_fill(blockpage_kit *kit, size_t address, size_t title) {
    static char names[BLOCKPAGE_NOTES][BLOCKPAGE_NAME_BYTES];
    const blockpage_way way = {.address = room_long("/", address), .says = room_long("", title)};
    const blockpage_button button = {.words = way.says, .action = room_long("", 64)};
    const core_str_t words = room_long("", 512);
    kit->page.title = kit->page.person = way.says;
    kit->page.owners = words;
    kit->page.route = way.address;
    kit->page.as_of = room_long("", 32);
    kit->page.back = kit->page.earlier = kit->page.later = way;
    for (uint32_t index = 0; index < BLOCKPAGE_ENTRIES; index++) {
        kit->entries[index] = (blockpage_entry){.address = way.address, .title = way.says, .icon = room_str("notificationsOff"), .counts = true, .badge = 100};
    }
    for (uint32_t index = 0; index < BLOCKPAGE_NOTES; index++) {
        memset(names[index], 'a' + (int)index, sizeof names[index]);
        kit->notes[index] = (blockpage_note){.name = {.ptr = names[index], .len = 32}, .words = words, .buttons = {button, button}, .warns = true};
    }
    for (uint32_t index = 0; index < BLOCKPAGE_BLOCKS; index++) {
        kit->blocks[index] = (blockpage_block){.key = kit->blocks[index].key, .title = way.says, .line = words, .open = way.address, .folded = true};
    }
    kit->page.entry_count = BLOCKPAGE_ENTRIES;
    kit->page.note_count = BLOCKPAGE_NOTES;
    kit->page.wide = 1280;
}

static void t_a_full_menu_stands_around_twelve_lines(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(12);
    room_fill(kit, 30, 30);
    CHECK(test, blockpage_kit_write(kit) && kit->folds == 0);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "_/notes")), 6);
    CHECK_EQ_U64(test, blockpage_kit_build()->count, 12);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "_/quiet")), 0);
    CHECK(test, blockpage_kit_part(kit, "_b11__open") != NULL);
}

static void t_the_fullest_frame_of_all_stands_with_twelve_lines(ctest_t *test) {
    for (uint32_t folded = 0; folded < 2; folded++) {
        blockpage_kit *kit = blockpage_kit_begin(12);
        room_fill(kit, 200, 160);
        for (uint32_t index = 0; index < 12; index++) kit->blocks[index].folded = folded == 1;
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_U64(test, blockpage_kit_build()->count, 12);
        CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "_/quiet")), 0);
        CHECK(test, blockpage_kit_part(kit, folded == 1 ? "_b12__line" : "b12__root") != NULL);
        CHECK(test, blockpage_kit_part(kit, "_go__15") != NULL && blockpage_kit_part(kit, "_later") != NULL);
    }
}

static void t_a_heavy_screen_in_the_fullest_frame_becomes_a_line(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(12);
    room_fill(kit, 200, 160);
    kit->blocks[0].folded = kit->blocks[1].folded = false;
    kit->blocks[0].line = kit->blocks[1].line = (core_str_t){0};
    kit->documents[0] = kit->documents[1] = screendoc_kit_heavy(21);
    CHECK(test, blockpage_kit_write(kit) && kit->folds == 1);
    CHECK(test, blockpage_kit_part(kit, "b1__root") != NULL && blockpage_kit_part(kit, "b2__root") == NULL);
    CHECK(test, blockpage_kit_part(kit, "_b12__line") != NULL);
}

static uint32_t room_menu_folds(const char *document) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    room_fill(kit, 30, 30);
    kit->page.note_count = 2;
    kit->blocks[0] = (blockpage_block){.key = room_str("b123"), .title = room_str("Nights"), .foot = room_str("A foot."), .open = room_str("/nights"),
                                       .quiet = BLOCKPAGE_QUIET_NAMED, .mark = BLOCKPAGE_NEW, .counts = true, .card = true};
    kit->documents[0] = document;
    kit->count = 3;
    kit->rows.before = 5;
    return blockpage_kit_write(kit) && blockpage_kit_part(kit, "b123__root") != NULL ? kit->folds : ROOM_ROWS;
}

static const char *room_brim(uint32_t letters) {
    static char document[SCREENDOC_BYTES_MAX];
    const char *heavy = screendoc_kit_heavy(21);
    const char *text = screendoc_kit_joined("\"component\":\"Text\",\"text\":\"", screendoc_kit_repeated("w", letters), "\"");
    const char *made = screendoc_kit_edited(heavy, (screendoc_kit_edit){"\"component\":\"Divider\"", text});
    size_t bytes = strlen(made) + 1;
    if (bytes > sizeof document) return "";
    memcpy(document, made, bytes);
    return document;
}

static void t_the_heaviest_screen_stands_on_a_page_with_a_full_menu(ctest_t *test) {
    uint32_t most = 0;
    for (uint32_t step = 2048; step > 0; step /= 2) most += screendoc_kit_reasons(room_brim(most + step), "today")[0] == '\0' ? step : 0;
    CHECK(test, most > 0 && most < 2700);
    CHECK_EQ_U64(test, room_menu_folds(room_brim(most)), 0);
}

static void t_the_most_crowded_screen_stands_on_a_page_with_a_full_menu(ctest_t *test) {
    static char document[SCREENDOC_BYTES_MAX];
    const screendoc_kit_crowded one = {.source = "\"nights\":{\"read\":\"diary.upcoming\"}", .setting = "", .beside = 1};
    const char *made = screendoc_kit_crowd(&one);
    memcpy(document, made, strlen(made) + 1);
    CHECK_EQ_STR(test, screendoc_kit_reasons(document, "today"), "");
    CHECK_EQ_U64(test, room_menu_folds(document), 0);
}

static blockpage_kit *room_last_kit;

static void room_copy_heavy(char *into, uint32_t texts) {
    const char *made = screendoc_kit_heavy(texts);
    memcpy(into, made, strlen(made) + 1);
}

static uint32_t room_settings_folds(size_t more) {
    static char doc0[SCREENDOC_BYTES_MAX], doc1[SCREENDOC_BYTES_MAX];
    blockpage_kit *kit = blockpage_kit_begin(12);
    size_t left = more;
    room_fill(kit, 64, 24);
    kit->blocks[0] = (blockpage_block){.key = kit->blocks[0].key, .title = room_str("Nights")};
    kit->blocks[1] = (blockpage_block){.key = kit->blocks[1].key, .title = room_str("Shifts")};
    room_copy_heavy(doc0, 16);
    room_copy_heavy(doc1, 16);
    kit->documents[0] = doc0;
    kit->documents[1] = doc1;
    kit->blocks[10].open = kit->blocks[11].open = (core_str_t){0};
    for (uint32_t index = 2; index < 10; index++) {
        size_t taken = left < 160 ? left : 160;
        kit->blocks[index].open = room_long("/", 40 + taken);
        left -= taken;
    }
    room_last_kit = kit;
    return left == 0 && blockpage_kit_write(kit) ? kit->folds : ROOM_ROWS;
}

static void t_a_page_keeps_room_kept_bytes_and_not_4_more(ctest_t *test) {
    size_t most = 0;
    for (size_t step = 1024; step > 0; step /= 2) most += room_settings_folds(most + step) == 0 ? step : 0;
    CHECK(test, most > 0 && most < 1280);
    CHECK_EQ_U64(test, room_settings_folds(most), 0);
    CHECK(test, blockpage_kit_build()->room.kept > 46080 && blockpage_kit_build()->room.kept <= SCREENFRAME_ROOM_KEPT);
    CHECK(test, blockpage_kit_build()->room.kept + 4 > SCREENFRAME_ROOM_KEPT);
    CHECK_EQ_U64(test, room_settings_folds(most + 1), 1);
    CHECK(test, blockpage_kit_build()->room.kept < SCREENFRAME_ROOM_KEPT);
    CHECK(test, blockpage_kit_shows(room_last_kit, "too long for this page now."));
}

static void room_group_ids(core_buf_t *out, const char *prefix, uint32_t from, uint32_t end) {
    for (uint32_t index = from; index < end; index++) {
        core_buf_put_str(out, room_str(index == from ? "\"" : ",\""));
        core_buf_put_str(out, room_str(prefix));
        core_buf_put_u64(out, index);
        core_buf_put_str(out, room_str("\""));
    }
}

static void room_group_defs(core_buf_t *out, uint32_t count) {
    uint32_t groups = (count + 23u) / 24u;
    core_buf_put_str(out, room_str("{\"id\":\"root\",\"component\":\"Column\",\"children\":["));
    room_group_ids(out, "g", 0, groups);
    core_buf_put_str(out, room_str("]}"));
    for (uint32_t group = 0; group < groups; group++) {
        uint32_t end = (group + 1u) * 24u < count ? (group + 1u) * 24u : count;
        core_buf_put_str(out, room_str(",{\"id\":\"g"));
        core_buf_put_u64(out, group);
        core_buf_put_str(out, room_str("\",\"component\":\"Column\",\"children\":["));
        room_group_ids(out, "t", group * 24u, end);
        core_buf_put_str(out, room_str("]}"));
    }
}

static const char *room_grouped_texts(uint32_t count) {
    static char parts[32768];
    core_buf_t out;
    if (!core_buf_init(&out, parts, sizeof parts)) return "";
    room_group_defs(&out, count);
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_str(&out, room_str(",{\"id\":\"t"));
        core_buf_put_u64(&out, index);
        core_buf_put_str(&out, room_str("\",\"component\":\"Text\",\"variant\":\"caption\",\"weight\":1,\"juiTone\":\"quiet\","
                                        "\"juiStrong\":true,\"juiSize\":\"title\",\"@accessibility\":{\"label\":\"a\","
                                        "\"description\":\"b\"},\"text\":\"w\"}"));
    }
    return screendoc_kit_small("", core_buf_cstr(&out));
}

static const char *room_esc_row(uint32_t count) {
    static char unit[24576];
    core_buf_t out;
    if (!core_buf_init(&out, unit, sizeof unit)) return "";
    core_buf_put_str(&out, room_str("{\"id\":\"n#\",\"title\":\""));
    for (uint32_t index = 0; index < count; index++) core_buf_put_str(&out, room_str("\\u0001"));
    core_buf_put_str(&out, room_str("\"}"));
    return core_buf_cstr(&out);
}

static void room_title_row(char *into, size_t size, uint32_t bytes) {
    core_buf_t out;
    if (!core_buf_init(&out, into, size)) return;
    core_buf_put_str(&out, room_str("{\"id\":\"n#\",\"title\":\""));
    for (uint32_t index = 0; index < bytes; index++) core_buf_put_char(&out, 'a');
    core_buf_put_str(&out, room_str("\"}"));
}

static uint32_t room_sent_folds(uint32_t count) {
    static char doc48[32768];
    static char doc_last[32768];
    const char *made = room_grouped_texts(48);
    memcpy(doc48, made, strlen(made) + 1);
    made = room_grouped_texts(count);
    memcpy(doc_last, made, strlen(made) + 1);
    blockpage_kit *kit = blockpage_kit_begin(5);
    for (uint32_t index = 0; index < 4; index++) kit->documents[index] = doc48;
    kit->documents[4] = doc_last;
    room_last_kit = kit;
    return blockpage_kit_write(kit) ? kit->folds : ROOM_ROWS;
}

static void t_a_page_sends_room_sent_and_folds_over(ctest_t *test) {
    uint32_t most = 1;
    while (most < 48 && room_sent_folds(most + 1) == 0) most++;
    CHECK(test, most > 1 && most < 48);
    CHECK_EQ_U64(test, room_sent_folds(most), 0);
    CHECK(test, room_last_kit->room.weight.sent > 110592 && room_last_kit->room.weight.sent <= SCREENFRAME_ROOM_SENT);
    CHECK(test, room_last_kit->room.weight.kept < SCREENFRAME_ROOM_KEPT);
    CHECK_EQ_U64(test, room_sent_folds(most + 1), 1);
    CHECK_EQ_STR(test, blockpage_kit_words(room_last_kit, "b5/_line"), "Coming nights: too long for this page now.");
}

static uint32_t room_msg_folds(uint32_t bytes) {
    static char doc48[32768], doc12[32768], fixed[8192], last[4096];
    const char *made = room_grouped_texts(48);
    memcpy(doc48, made, strlen(made) + 1);
    made = room_grouped_texts(6);
    memcpy(doc12, made, strlen(made) + 1);
    room_title_row(fixed, sizeof fixed, 7000);
    room_title_row(last, sizeof last, bytes);
    blockpage_kit *kit = blockpage_kit_begin(9);
    const char *list_doc = kit->documents[0];
    for (uint32_t index = 0; index < 4; index++) kit->documents[index] = doc48;
    kit->documents[4] = doc12;
    for (uint32_t index = 5; index < 9; index++) {
        kit->documents[index] = list_doc;
        kit->units[index] = index < 8 ? fixed : last;
        kit->counts[index] = 1;
    }
    room_last_kit = kit;
    return blockpage_kit_write(kit) ? kit->folds : ROOM_ROWS;
}

static void t_a_page_holds_room_message_and_folds_over(ctest_t *test) {
    uint32_t most = 1;
    for (uint32_t step = 1024; step > 0; step /= 2) most += room_msg_folds(most + step) == 0 ? step : 0;
    CHECK(test, most > 1 && most < 2048);
    CHECK_EQ_U64(test, room_msg_folds(most), 0);
    CHECK(test, room_last_kit->room.message > 126976 && room_last_kit->room.message <= SCREENFRAME_ROOM_MESSAGE);
    CHECK(test, room_last_kit->room.weight.sent < SCREENFRAME_ROOM_SENT);
    CHECK_EQ_U64(test, room_msg_folds(most + 1), 1);
    CHECK_EQ_STR(test, blockpage_kit_words(room_last_kit, "b9/_line"), "Coming nights: too long for this page now.");
}

static uint32_t room_text_folds(uint32_t count) {
    static char row[24576];
    static char last[24576];
    blockpage_kit *kit = blockpage_kit_begin(5);
    memcpy(row, room_esc_row(3000), strlen(room_esc_row(3000)) + 1);
    memcpy(last, room_esc_row(count), strlen(room_esc_row(count)) + 1);
    for (uint32_t index = 0; index < 4; index++) {
        kit->documents[index] = kit->documents[0];
        kit->units[index] = row;
        kit->counts[index] = 1;
    }
    kit->documents[4] = kit->documents[0];
    kit->units[4] = last;
    kit->counts[4] = 1;
    room_last_kit = kit;
    return blockpage_kit_write(kit) ? kit->folds : ROOM_ROWS;
}

static void t_a_page_writes_blockpage_text_and_folds_over(ctest_t *test) {
    uint32_t most = 1;
    for (uint32_t step = 2048; step > 0; step /= 2) most += room_text_folds(most + step) == 0 ? step : 0;
    CHECK(test, most > 1 && most < 4096);
    CHECK_EQ_U64(test, room_text_folds(most), 0);
    CHECK(test, strlen(room_last_kit->lines) > 64512 && strlen(room_last_kit->lines) <= BLOCKPAGE_TEXT_BYTES);
    CHECK_EQ_U64(test, room_text_folds(most + 1), 1);
    CHECK_EQ_STR(test, blockpage_kit_words(room_last_kit, "b5/_line"), "Coming nights: too long for this page now.");
}

static void t_the_first_block_folds_last(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(3);
    kit->unit = room_words(5000);
    kit->documents[1] = kit->documents[0];
    kit->count = 3;
    CHECK(test, blockpage_kit_write(kit) && kit->folds == 2);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/rows")), 3);
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b2"), "_b2__rule _b2__line");
}

static void t_large_documents_fold_from_the_end(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(12);
    for (uint32_t index = 0; index < 12; index++) kit->documents[index] = page_kit_today();
    kit->count = 1;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, kit->turns, 0);
    CHECK(test, kit->folds > 0);
    CHECK(test, blockpage_kit_part(kit, "b1__root") != NULL);
    CHECK(test, blockpage_kit_part(kit, "_b12__line") != NULL);
}

static void t_drawn_parts_are_counted_with_their_rows(ctest_t *test) {
    static const char parts[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},"
        "{\"id\":\"night\",\"component\":\"Column\",\"children\":[\"name\",\"one\",\"two\",\"three\",\"four\",\"five\",\"six\",\"seven\",\"eight\",\"nine\","
        "\"more1\",\"more2\",\"more3\",\"more4\"]},"
        "{\"id\":\"name\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},"
        "{\"id\":\"one\",\"component\":\"Divider\"},{\"id\":\"two\",\"component\":\"Divider\"},{\"id\":\"three\",\"component\":\"Divider\"},"
        "{\"id\":\"four\",\"component\":\"Divider\"},{\"id\":\"five\",\"component\":\"Divider\"},{\"id\":\"six\",\"component\":\"Divider\"},"
        "{\"id\":\"seven\",\"component\":\"Divider\"},{\"id\":\"eight\",\"component\":\"Divider\"},{\"id\":\"nine\",\"component\":\"Divider\"},"
        "{\"id\":\"more1\",\"component\":\"Divider\"},{\"id\":\"more2\",\"component\":\"Divider\"},{\"id\":\"more3\",\"component\":\"Divider\"},"
        "{\"id\":\"more4\",\"component\":\"Divider\"}";
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->documents[0] = screendoc_kit_small("\"nights\":{\"read\":\"diary.upcoming\"}", parts);
    kit->unit = "{\"id\":\"n#\",\"title\":\"Night #\"}";
    kit->count = ROOM_ROWS;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/rows")), ROOM_DRAWN_ROWS);
    CHECK(test, blockpage_kit_build()->room.components < 100);
}

static uint32_t room_folds(uint32_t bytes) {
    blockpage_kit *kit = room_with(1, 0, bytes);
    kit->documents[0] = room_four();
    return blockpage_kit_write(kit) ? kit->folds : ROOM_ROWS;
}

static void t_a_page_writes_24576_letters_and_not_one_more(ctest_t *test) {
    CHECK_EQ_U64(test, room_folds(24576 / 4), 0);
    CHECK_EQ_U64(test, room_folds(24576 / 4 + 1), 1);
}

static uint32_t room_turns(uint32_t count) {
    blockpage_kit *kit = blockpage_kit_begin(9);
    kit->count = count;
    return blockpage_kit_write(kit) ? kit->turns : ROOM_ROWS;
}

static void t_a_page_that_is_full_to_the_last_value_stands(ctest_t *test) {
    uint32_t most = 1;
    while (most < ROOM_ROWS && room_turns(most + 1) == 0) most++;
    CHECK(test, most > 3);
    CHECK(test, most < ROOM_ROWS);
    CHECK_EQ_U64(test, room_turns(most), 0);
    CHECK(test, blockpage_kit_build()->room.values <= 1000);
    uint32_t turns = room_turns(most + 1);
    CHECK(test, turns >= 1);
    CHECK(test, turns <= 4);
}

CTEST_SUITE("blockpage_room", {"a_text_over_the_limit_of_the_renderer_stays_in_its_block", t_a_text_over_the_limit_of_the_renderer_stays_in_its_block},
            {"twelve_full_lists_give_a_page", t_twelve_full_lists_give_a_page},
            {"long_rows_are_cut_and_the_last_blocks_fold", t_long_rows_are_cut_and_the_last_blocks_fold},
            {"a_block_too_heavy_folds_and_its_neighbours_stay", t_a_block_too_heavy_folds_and_its_neighbours_stay},
            {"a_first_block_too_heavy_leaves_the_others", t_a_first_block_too_heavy_leaves_the_others},
            {"a_page_of_one_heavy_block_keeps_its_head_and_menu", t_a_page_of_one_heavy_block_keeps_its_head_and_menu},
            {"a_full_menu_stands_around_twelve_lines", t_a_full_menu_stands_around_twelve_lines},
            {"the_fullest_frame_of_all_stands_with_twelve_lines", t_the_fullest_frame_of_all_stands_with_twelve_lines},
            {"a_heavy_screen_in_the_fullest_frame_becomes_a_line", t_a_heavy_screen_in_the_fullest_frame_becomes_a_line},
            {"the_heaviest_screen_stands_on_a_page_with_a_full_menu", t_the_heaviest_screen_stands_on_a_page_with_a_full_menu},
            {"the_most_crowded_screen_stands_on_a_page_with_a_full_menu", t_the_most_crowded_screen_stands_on_a_page_with_a_full_menu},
            {"a_page_keeps_room_kept_bytes_and_not_4_more", t_a_page_keeps_room_kept_bytes_and_not_4_more},
            {"a_page_sends_room_sent_and_folds_over", t_a_page_sends_room_sent_and_folds_over},
            {"a_page_holds_room_message_and_folds_over", t_a_page_holds_room_message_and_folds_over},
            {"a_page_writes_blockpage_text_and_folds_over", t_a_page_writes_blockpage_text_and_folds_over},
            {"the_first_block_folds_last", t_the_first_block_folds_last},
            {"large_documents_fold_from_the_end", t_large_documents_fold_from_the_end},
            {"drawn_parts_are_counted_with_their_rows", t_drawn_parts_are_counted_with_their_rows},
            {"a_page_writes_24576_letters_and_not_one_more", t_a_page_writes_24576_letters_and_not_one_more},
            {"a_page_that_is_full_to_the_last_value_stands", t_a_page_that_is_full_to_the_last_value_stands})
