#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/linelink/linewire.h"

static unsigned char room[LINEWIRE_MOST];

static linewire_rc read_text(const char *text, linewire_message *message, uint32_t *used) {
    uint32_t len = strlen(text) & UINT32_MAX;
    memcpy(room, text, len);
    return linewire_read(room, len, message, used);
}

static linewire_rc verdict(const char *text) {
    linewire_message message;
    uint32_t used = 0;
    return read_text(text, &message, &used);
}

static void t_the_three_messages_look_like_this(ctest_t *test) {
    const linewire_message greeting = {.verb = LINEWIRE_GREETING, .connection = 4, .number = INT64_MAX};
    const linewire_message say = {.verb = LINEWIRE_SAY, .number = 12, .length = 5, .text = (const unsigned char *)"a\nb c"};
    const linewire_message taken = {.verb = LINEWIRE_TAKEN, .number = 7};
    CHECK_EQ_U64(test, linewire_write(room, &greeting), 29);
    CHECK(test, memcmp(room, "line 1 4 9223372036854775807\n", 29) == 0);
    CHECK_EQ_U64(test, linewire_write(room, &say), 14);
    CHECK(test, memcmp(room, "say 12 5\na\nb c", 14) == 0);
    CHECK_EQ_U64(test, linewire_write(room, &taken), 8);
    CHECK(test, memcmp(room, "taken 7\n", 8) == 0);
}

static void t_a_message_ends_where_its_text_ends(ctest_t *test) {
    linewire_message message;
    uint32_t used = 0;
    CHECK_EQ_I64(test, read_text("say 3 4\nabcdtaken 1\n", &message, &used), LINEWIRE_OK);
    CHECK_EQ_I64(test, message.verb, LINEWIRE_SAY);
    CHECK_EQ_U64(test, message.number, 3);
    CHECK_EQ_U64(test, message.length, 4);
    CHECK(test, memcmp(message.text, "abcd", 4) == 0);
    CHECK_EQ_U64(test, used, 12);
    CHECK_EQ_I64(test, read_text("say 3 0\n", &message, &used), LINEWIRE_OK);
    CHECK_EQ_U64(test, used, 8);
    CHECK_EQ_I64(test, read_text("line 1 2 0\n", &message, &used), LINEWIRE_OK);
    CHECK_EQ_U64(test, message.connection, 2);
    CHECK_EQ_U64(test, message.number, 0);
}

static void t_a_part_waits_for_the_rest(ctest_t *test) {
    CHECK_EQ_I64(test, verdict(""), LINEWIRE_MORE);
    CHECK_EQ_I64(test, verdict("sa"), LINEWIRE_MORE);
    CHECK_EQ_I64(test, verdict("say 3 4"), LINEWIRE_MORE);
    CHECK_EQ_I64(test, verdict("say 3 4\nabc"), LINEWIRE_MORE);
}

static void t_other_heads_are_not_understood(ctest_t *test) {
    static const char *const bad[] = {
        "\n", "hello\n", "say\n", "say 1\n", "say 0 1\nx", "say 1 1 \nx", "say 1 1 1\nx", "say 01 1\nx", "say 1 +1\nx",
        "say  1 1\nx", "say 9223372036854775808 1\nx", "taken\n", "taken 1 \n", "taken 1 2\n", "taken 9223372036854775808\n",
        "line 2 1 0\n", "line 0 1 0\n", "line 1 0 0\n", "line 1 5 0\n", "line 1 1\n", "line 1 1 0 0\n", "Say 1 1\nx",
    };
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK_EQ_I64(test, verdict(bad[index]), LINEWIRE_BAD);
}

static void t_a_head_without_an_end_is_not_waited_for(ctest_t *test) {
    linewire_message message;
    uint32_t used = 0;
    memset(room, 'x', sizeof room);
    CHECK_EQ_I64(test, linewire_read(room, LINEWIRE_HEAD_MOST - 1, &message, &used), LINEWIRE_MORE);
    CHECK_EQ_I64(test, linewire_read(room, LINEWIRE_HEAD_MOST, &message, &used), LINEWIRE_BAD);
}

static void t_a_length_over_the_limit_is_known_from_the_head(ctest_t *test) {
    CHECK_EQ_I64(test, verdict("say 1 16384\n"), LINEWIRE_MORE);
    CHECK_EQ_I64(test, verdict("say 1 16385\n"), LINEWIRE_TOO_LONG);
    CHECK_EQ_I64(test, verdict("say 1 18446744073709551615\n"), LINEWIRE_TOO_LONG);
}

CTEST_SUITE("linewire",
            {"the_three_messages_look_like_this", t_the_three_messages_look_like_this},
            {"a_message_ends_where_its_text_ends", t_a_message_ends_where_its_text_ends},
            {"a_part_waits_for_the_rest", t_a_part_waits_for_the_rest},
            {"other_heads_are_not_understood", t_other_heads_are_not_understood},
            {"a_head_without_an_end_is_not_waited_for", t_a_head_without_an_end_is_not_waited_for},
            {"a_length_over_the_limit_is_known_from_the_head", t_a_length_over_the_limit_is_known_from_the_head})
