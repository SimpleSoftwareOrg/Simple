#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pushoffer/tests/pushoffer_kit.h"

static pushoffer_reader first_reader;
static pushoffer_reader other_reader;
static pushoffer_kit_buf stream;
static pushoffer_kit_buf answer_one;
static pushoffer_kit_buf answer_two;
static char long_text[PUSHOFFER_PACKET_BYTES];

static void fill_letters(char *target, size_t count) {
    memset(target, 'a', count);
}

static void check_same_reader(ctest_t *test, const pushoffer_reader *left, const pushoffer_reader *right) {
    CHECK_EQ_I64(test, left->state, right->state);
    CHECK_EQ_I64(test, left->fault, right->fault);
    CHECK_EQ_U64(test, left->command_count, right->command_count);
    CHECK_EQ_U64(test, left->option_count, right->option_count);
    CHECK_EQ_MEM(test, left->commands, sizeof left->commands, right->commands, sizeof right->commands);
    CHECK_EQ_MEM(test, left->options, sizeof left->options, right->options, sizeof right->options);
}

static void check_same_answers(ctest_t *test, const pushoffer_reader *left, const pushoffer_reader *right) {
    pushoffer_place place = {core_str_from_cstr("refs/change/57/2"), {pushoffer_kit_aaa_id, PUSHOFFER_ID_BYTES}};
    core_str_t reason = core_str_from_cstr("no");
    CHECK(test, pushoffer_kit_init(&answer_one, PUSHOFFER_ANSWER_BYTES));
    CHECK(test, pushoffer_kit_init(&answer_two, PUSHOFFER_ANSWER_BYTES));
    CHECK(test, pushoffer_greet(left, &answer_one.buf) == pushoffer_greet(right, &answer_two.buf));
    CHECK(test, pushoffer_take(left, &place, &answer_one.buf) == pushoffer_take(right, &place, &answer_two.buf));
    CHECK(test, pushoffer_refuse(left, reason, &answer_one.buf) == pushoffer_refuse(right, reason, &answer_two.buf));
    CHECK_EQ_MEM(test, core_buf_str(&answer_one.buf).ptr, core_buf_len(&answer_one.buf), core_buf_str(&answer_two.buf).ptr, core_buf_len(&answer_two.buf));
}

static void feed_in_pieces(pushoffer_reader *reader, core_str_t bytes, size_t step) {
    pushoffer_start(reader);
    for (size_t offset = 0; offset < bytes.len; offset += step) {
        size_t take = bytes.len - offset < step ? bytes.len - offset : step;
        pushoffer_feed(reader, (core_str_t){bytes.ptr + offset, take});
    }
}

static void t_a_push_is_read(ctest_t *test) {
    core_str_t good = pushoffer_kit_good(&stream);
    CHECK_EQ_U64(test, good.len, 184);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, good), PUSHOFFER_WHOLE);
    CHECK_EQ_U64(test, first_reader.command_count, 1);
    CHECK_EQ_MEM(test, first_reader.commands[0].old_id, PUSHOFFER_ID_BYTES, pushoffer_kit_zero_id, PUSHOFFER_ID_BYTES);
    CHECK_EQ_MEM(test, first_reader.commands[0].new_id, PUSHOFFER_ID_BYTES, pushoffer_kit_aaa_id, PUSHOFFER_ID_BYTES);
    CHECK_EQ_MEM(test, first_reader.commands[0].name, first_reader.commands[0].name_length, "refs/for/latest/item-500", 24);
    CHECK_EQ_U64(test, first_reader.option_count, 2);
    CHECK_EQ_MEM(test, first_reader.options[0].bytes, first_reader.options[0].length, "item=500", 8);
    CHECK_EQ_MEM(test, first_reader.options[1].bytes, first_reader.options[1].length, "class=repair-latest", 19);
    CHECK_EQ_I64(test, pushoffer_feed(&first_reader, (core_str_t){NULL, 0}), PUSHOFFER_WHOLE);
}

static void t_a_push_without_options_is_whole_after_the_names(ctest_t *test) {
    static const char *const names[] = {"refs/for/latest/pr-7"};
    core_str_t bytes = pushoffer_kit_push(&stream, (pushoffer_kit_list){names, 1}, (pushoffer_kit_list){NULL, 0});
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, bytes), PUSHOFFER_WHOLE);
    CHECK(test, !first_reader.push_options);
    CHECK_EQ_U64(test, first_reader.command_count, 1);
    CHECK_EQ_U64(test, first_reader.option_count, 0);
}

static void t_the_same_bytes_in_pieces_of_one(ctest_t *test) {
    static const size_t steps[] = {1, 2, 3, 5, 7, 11};
    core_str_t good = pushoffer_kit_good(&stream);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, good), PUSHOFFER_WHOLE);
    for (size_t index = 0; index < sizeof steps / sizeof steps[0]; index++) {
        feed_in_pieces(&other_reader, good, steps[index]);
        check_same_reader(test, &first_reader, &other_reader);
        check_same_answers(test, &first_reader, &other_reader);
    }
    for (size_t cut = 1; cut < good.len; cut++) {
        pushoffer_start(&other_reader);
        pushoffer_feed(&other_reader, (core_str_t){good.ptr, cut});
        pushoffer_feed(&other_reader, (core_str_t){good.ptr + cut, good.len - cut});
        check_same_reader(test, &first_reader, &other_reader);
    }
}

static void t_it_says_when_the_greeting_is_due(ctest_t *test) {
    core_str_t good = pushoffer_kit_good(&stream);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, (core_str_t){good.ptr, 30}), PUSHOFFER_HELLO);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, (core_str_t){good.ptr, 31}), PUSHOFFER_READS_COMMANDS);
}

static void t_each_bad_length_breaks(ctest_t *test) {
    static const char *const bad[] = {"0001", "0002", "0003", "fff1", "00g0"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, core_str_from_cstr(bad[index])), PUSHOFFER_BROKEN);
        CHECK_EQ_I64(test, first_reader.fault, PUSHOFFER_BAD_LENGTH);
    }
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, core_str_from_cstr("fff0")), PUSHOFFER_HELLO);
}

static void check_bad_version(ctest_t *test, core_str_t packet) {
    CHECK(test, pushoffer_kit_init(&stream, sizeof stream.bytes));
    pushoffer_kit_packet(&stream, packet);
    pushoffer_kit_flush(&stream);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, core_buf_str(&stream.buf)), PUSHOFFER_BROKEN);
    CHECK_EQ_I64(test, first_reader.fault, PUSHOFFER_BAD_VERSION);
}

static void t_each_bad_version_breaks(ctest_t *test) {
    check_bad_version(test, core_str_from_cstr("version=2"));
    check_bad_version(test, core_str_from_cstr("version=10"));
    check_bad_version(test, core_str_from_cstr("version=1 "));
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, core_str_from_cstr("0000")), PUSHOFFER_BROKEN);
    CHECK_EQ_I64(test, first_reader.fault, PUSHOFFER_BAD_VERSION);
    CHECK(test, pushoffer_kit_init(&stream, sizeof stream.bytes));
    pushoffer_kit_packet(&stream, core_str_from_cstr("version=1"));
    pushoffer_kit_packet(&stream, core_str_from_cstr("version=1"));
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, core_buf_str(&stream.buf)), PUSHOFFER_BROKEN);
    CHECK_EQ_I64(test, first_reader.fault, PUSHOFFER_BAD_VERSION);
    memcpy(long_text, "version=1\0", 10);
    fill_letters(long_text + 10, 329);
    check_bad_version(test, (core_str_t){long_text, 339});
}

static void t_unknown_abilities_are_passed_over(ctest_t *test) {
    CHECK(test, pushoffer_kit_init(&stream, sizeof stream.bytes));
    pushoffer_kit_packet(&stream, (core_str_t){"version=1\0atomic new-one push-options\n", 38});
    pushoffer_kit_flush(&stream);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, core_buf_str(&stream.buf)), PUSHOFFER_READS_COMMANDS);
    CHECK(test, first_reader.push_options && first_reader.atomic);
    CHECK(test, pushoffer_kit_init(&stream, sizeof stream.bytes));
    pushoffer_kit_packet(&stream, (core_str_t){"version=1\0my-push-options", 25});
    pushoffer_kit_flush(&stream);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, core_buf_str(&stream.buf)), PUSHOFFER_READS_COMMANDS);
    CHECK(test, !first_reader.push_options && !first_reader.atomic);
}

static void check_bad_command(ctest_t *test, core_str_t body) {
    CHECK(test, pushoffer_kit_init(&stream, sizeof stream.bytes));
    pushoffer_kit_packet(&stream, core_str_from_cstr("version=1"));
    pushoffer_kit_flush(&stream);
    pushoffer_kit_packet(&stream, body);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, core_buf_str(&stream.buf)), PUSHOFFER_BROKEN);
    CHECK_EQ_I64(test, first_reader.fault, PUSHOFFER_BAD_COMMAND);
}

static void t_each_bad_command_breaks(ctest_t *test) {
    static const char bad_id[41] = "Aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    fill_letters(long_text, 82);
    check_bad_command(test, (core_str_t){long_text, 82});
    memcpy(long_text, bad_id, 40);
    long_text[40] = ' ';
    memcpy(long_text + 41, pushoffer_kit_aaa_id, 40);
    long_text[81] = ' ';
    memcpy(long_text + 82, "refs/a", 6);
    check_bad_command(test, (core_str_t){long_text, 88});
    memcpy(long_text, pushoffer_kit_zero_id, 40);
    long_text[40] = 'x';
    check_bad_command(test, (core_str_t){long_text, 88});
    long_text[40] = ' ';
    long_text[81] = 'x';
    check_bad_command(test, (core_str_t){long_text, 88});
    long_text[81] = ' ';
    long_text[86] = ' ';
    check_bad_command(test, (core_str_t){long_text, 88});
    long_text[86] = 0x7F;
    check_bad_command(test, (core_str_t){long_text, 88});
    CHECK(test, pushoffer_kit_init(&stream, sizeof stream.bytes));
    pushoffer_kit_packet(&stream, core_str_from_cstr("version=1"));
    pushoffer_kit_flush(&stream);
    pushoffer_kit_flush(&stream);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, core_buf_str(&stream.buf)), PUSHOFFER_BROKEN);
    CHECK_EQ_I64(test, first_reader.fault, PUSHOFFER_NO_COMMAND);
}

static core_str_t make_name_command(ctest_t *test, size_t name_len, bool with_lf, bool extra_after_lf) {
    size_t body_len = name_len;
    pushoffer_kit_init(&stream, sizeof stream.bytes);
    pushoffer_kit_packet(&stream, core_str_from_cstr("version=1"));
    pushoffer_kit_flush(&stream);
    fill_letters(long_text, name_len);
    if (with_lf) {
        long_text[body_len++] = '\n';
    }
    if (extra_after_lf) {
        long_text[body_len++] = 'x';
    }
    pushoffer_kit_command(&stream, pushoffer_kit_zero_id, pushoffer_kit_aaa_id, (core_str_t){long_text, body_len});
    pushoffer_kit_flush(&stream);
    return core_buf_str(&stream.buf);
}

static void t_a_name_of_255_bytes_is_read(ctest_t *test) {
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, make_name_command(test, 255, false, false)), PUSHOFFER_WHOLE);
    CHECK_EQ_U64(test, first_reader.commands[0].name_length, 255);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, make_name_command(test, 256, false, false)), PUSHOFFER_BROKEN);
    CHECK_EQ_I64(test, first_reader.fault, PUSHOFFER_NAME_TOO_LONG);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, make_name_command(test, 255, true, false)), PUSHOFFER_WHOLE);
    CHECK_EQ_U64(test, first_reader.commands[0].name_length, 255);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, make_name_command(test, 255, true, true)), PUSHOFFER_BROKEN);
    CHECK_EQ_I64(test, first_reader.fault, PUSHOFFER_NAME_TOO_LONG);
    CHECK(test, pushoffer_kit_init(&stream, sizeof stream.bytes));
    pushoffer_kit_packet(&stream, core_str_from_cstr("version=1"));
    pushoffer_kit_flush(&stream);
    fill_letters(long_text, 60000);
    pushoffer_kit_packet(&stream, (core_str_t){long_text, 60000});
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, core_buf_str(&stream.buf)), PUSHOFFER_BROKEN);
    CHECK_EQ_I64(test, first_reader.fault, PUSHOFFER_NAME_TOO_LONG);
}

static void t_more_after_the_end_breaks(ctest_t *test) {
    core_str_t good = pushoffer_kit_good(&stream);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, good), PUSHOFFER_WHOLE);
    CHECK_EQ_I64(test, pushoffer_feed(&first_reader, (core_str_t){"0", 1}), PUSHOFFER_BROKEN);
    CHECK_EQ_I64(test, first_reader.fault, PUSHOFFER_MORE_AFTER_END);
    CHECK_EQ_I64(test, pushoffer_feed(&first_reader, (core_str_t){"z", 1}), PUSHOFFER_BROKEN);
    CHECK_EQ_I64(test, first_reader.fault, PUSHOFFER_MORE_AFTER_END);
    CHECK_EQ_I64(test, pushoffer_kit_read(&first_reader, good), PUSHOFFER_WHOLE);
    CHECK_EQ_I64(test, pushoffer_feed(&first_reader, (core_str_t){"0z", 2}), PUSHOFFER_BROKEN);
    CHECK_EQ_I64(test, first_reader.fault, PUSHOFFER_MORE_AFTER_END);
}

CTEST_SUITE("pushoffer_read",
            {"a_push_is_read", t_a_push_is_read},
            {"a_push_without_options_is_whole_after_the_names", t_a_push_without_options_is_whole_after_the_names},
            {"the_same_bytes_in_pieces_of_one", t_the_same_bytes_in_pieces_of_one},
            {"it_says_when_the_greeting_is_due", t_it_says_when_the_greeting_is_due},
            {"each_bad_length_breaks", t_each_bad_length_breaks},
            {"each_bad_version_breaks", t_each_bad_version_breaks},
            {"unknown_abilities_are_passed_over", t_unknown_abilities_are_passed_over},
            {"each_bad_command_breaks", t_each_bad_command_breaks},
            {"a_name_of_255_bytes_is_read", t_a_name_of_255_bytes_is_read},
            {"more_after_the_end_breaks", t_more_after_the_end_breaks})
