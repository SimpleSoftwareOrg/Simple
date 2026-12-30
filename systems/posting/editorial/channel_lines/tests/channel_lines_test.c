#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/channel_lines/channel_lines.h"

static posting_content_state lines_content;
static char lines_text[1024];

static const char *lines_say(void) {
    posting_view_buf buf = {.data = lines_text, .cap = sizeof lines_text - 1u};
    memset(lines_text, 0, sizeof lines_text);
    channel_lines_put(&buf, &lines_content);
    return lines_text;
}

static void t_channel_lines_name_only_channels_that_are_set(ctest_t *test) {
    memset(&lines_content, 0, sizeof lines_content);
    CHECK_EQ_STR(test, lines_say(), "channels:\n");
    lines_content.channels[2].has_set = 1u;
    lines_content.channels[2].enabled = 1u;
    lines_content.channels[2].mode = EDITORIAL_MODE_MANUAL;
    lines_content.places.channel_account[2] = EDITORIAL_ACCOUNT_TEST;
    CHECK_EQ_STR(test, lines_say(), "channels:\n  ch=3 mode=2 enabled=1 desc=0 service=0 ids=0 account=TEST\n");
}

CTEST_SUITE("channel_lines",
            {"name_only_channels_that_are_set", t_channel_lines_name_only_channels_that_are_set})
