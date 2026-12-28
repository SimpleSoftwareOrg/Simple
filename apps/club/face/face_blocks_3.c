#include "apps/club/face/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

static const char face_block_posts_not_sent_document[] =
    "{\"surfaceId\":\"posts_not_sent\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"me"
    "tadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Not sent\",\"icon\":\"warning\",\"sources\":{\"posts\":{\"read"
    "\":\"posting.not_sent_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"componen"
    "t\":\"Column\",\"children\":[\"posts\"]},{\"id\":\"posts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"pat"
    "h\":\"/posts/rows\",\"componentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"variant\":\"borderless\",\"ch"
    "ild\":\"post_all\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_a"
    "ll\",\"component\":\"Column\",\"children\":[\"post_line\",\"post_needs\",\"post_warnings\"]},{\"id\":\"post_line\",\"com"
    "ponent\":\"Row\",\"align\":\"center\",\"children\":[\"post_left\",\"post_what\"]},{\"id\":\"post_what\",\"component\":\""
    "Row\",\"align\":\"center\",\"weight\":5,\"children\":[\"post_title\",\"post_state\"]},{\"id\":\"post_left\",\"component"
    "\":\"Column\",\"weight\":2,\"children\":[\"post_night\",\"post_channels\"]},{\"id\":\"post_night\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"component\":\""
    "Column\",\"children\":{\"path\":\"channels\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"post_state\",\"component\":\"Col"
    "umn\",\"children\":{\"path\":\"state_bad\",\"componentId\":\"state_bad\"}},{\"id\":\"state_bad\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"juiTone\":\"error\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_needs\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"needs\"}},{\"id\":\"post_warnings\",\"component\":\"Col"
    "umn\",\"children\":{\"path\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"alig"
    "n\":\"center\",\"children\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name"
    "\":\"warning\",\"juiTone\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":"
    "\"error\",\"weight\":1,\"text\":{\"@path\":\"text\"}}]}";
static const char face_block_posts_not_sent_narrow[] =
    "{\"surfaceId\":\"posts_not_sent\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"me"
    "tadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Not sent\",\"icon\":\"warning\",\"sources\":{\"posts\":{\"read"
    "\":\"posting.not_sent_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"componen"
    "t\":\"Column\",\"children\":[\"posts\"]},{\"id\":\"posts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"pat"
    "h\":\"/posts/rows\",\"componentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"variant\":\"borderless\",\"ch"
    "ild\":\"post_all\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_a"
    "ll\",\"component\":\"Column\",\"children\":[\"post_line\",\"post_needs\",\"post_warnings\"]},{\"id\":\"post_line\",\"com"
    "ponent\":\"Column\",\"children\":[\"post_title\",\"post_under\",\"post_channels\"]},{\"id\":\"post_night\",\"component\""
    ":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"compone"
    "nt\":\"Column\",\"children\":{\"path\":\"channels\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"componen"
    "t\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"componen"
    "t\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"post_state\",\"component\":\"Column\","
    "\"children\":{\"path\":\"state_bad\",\"componentId\":\"state_bad\"}},{\"id\":\"state_bad\",\"component\":\"Text\",\"juiV"
    "erbatim\":true,\"juiTone\":\"error\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_needs\",\"component\":\"Text\",\"juiV"
    "erbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"needs\"}},{\"id\":\"post_warnings\",\"component\":\"Column\","
    "\"children\":{\"path\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"align\":\""
    "center\",\"children\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name\":\"w"
    "arning\",\"juiTone\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"erro"
    "r\",\"weight\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"post_under\",\"component\":\"Row\",\"children\":[\"post_night"
    "\",\"post_dot\",\"post_state\"]},{\"id\":\"post_dot\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"@accessibility\":{"
    "\"hidden\":true},\"text\":\"\302\267\"}]}";
static const char *const face_block_posts_not_sent_posts_also[] = {"id", "warnings/id", "state_bad/id", "channels/id"};
static const face_source face_block_posts_not_sent_sources[] = {
    {.name = "posts", .look = &club_look_posting_not_sent_posts, .also = face_block_posts_not_sent_posts_also, .also_count = 4},
};

const screenblock_drawn face_blocks_3[FACE_BLOCKS_3] = {
    {.name = "posts_not_sent", .document = face_block_posts_not_sent_document, .narrow = face_block_posts_not_sent_narrow,
     .sources = face_block_posts_not_sent_sources, .number = 84, .source_count = 1},
};
