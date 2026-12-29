#include "apps/club/face/drawn/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

static const char face_block_keys_wrong_document[] =
    "{\"surfaceId\":\"keys_wrong\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"Keys for posting\",\"icon\":\"info\",\"sources\":{\"keys\":{\"read"
    "\":\"posting.key_store\",\"args\":{\"show\":0},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\""
    ",\"children\":{\"path\":\"/keys/rows\",\"componentId\":\"card\"}},{\"id\":\"card\",\"component\":\"Card\",\"juiTone\":\""
    "warning\",\"child\":\"all\"},{\"id\":\"all\",\"component\":\"Column\",\"children\":[\"title\",\"text\",\"unlock\",\"add_"
    "1\",\"add_2\",\"add_3\",\"rows\"]},{\"id\":\"title\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"h4\",\"ju"
    "iTone\":\"warning\",\"text\":{\"@path\":\"title\"}},{\"id\":\"text\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTo"
    "ne\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"unlock\",\"component\":\"Column\",\"children\":{\"path\":\"unloc"
    "k\",\"componentId\":\"unlock_go\"}},{\"id\":\"unlock_go\",\"component\":\"Button\",\"variant\":\"primary\",\"child\":\"a"
    "dd_words\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:unlock\"}}}},{\"id\":\"add_1\",\"component"
    "\":\"Column\",\"children\":{\"path\":\"add_1\",\"componentId\":\"add_go_1\"}},{\"id\":\"add_go_1\",\"component\":\"Butto"
    "n\",\"variant\":\"primary\",\"child\":\"add_words\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:k"
    "ey_1\"}}}},{\"id\":\"add_2\",\"component\":\"Column\",\"children\":{\"path\":\"add_2\",\"componentId\":\"add_go_2\"}},{"
    "\"id\":\"add_go_2\",\"component\":\"Button\",\"variant\":\"primary\",\"child\":\"add_words\",\"action\":{\"event\":{\"na"
    "me\":\"_go\",\"context\":{\"to\":\"link:key_2\"}}}},{\"id\":\"add_3\",\"component\":\"Column\",\"children\":{\"path\":\""
    "add_3\",\"componentId\":\"add_go_3\"}},{\"id\":\"add_go_3\",\"component\":\"Button\",\"variant\":\"primary\",\"child\":"
    "\"add_words\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_3\"}}}},{\"id\":\"add_words\",\"com"
    "ponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"label\"}},{\"id\":\"rows\",\"component\":\"Column\",\"juiRo"
    "ws\":true,\"children\":[\"gone_2\",\"there_2\",\"gone_3\",\"there_3\",\"gone_1\",\"there_1\",\"bare\"]},{\"id\":\"there_"
    "1\",\"component\":\"Column\",\"children\":{\"path\":\"there_1\",\"componentId\":\"there_go_1\"}},{\"id\":\"there_go_1\","
    "\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"there_line\",\"action\":{\"event\":{\"name\":\"_go\",\"c"
    "ontext\":{\"to\":\"link:key_1\"}}}},{\"id\":\"gone_1\",\"component\":\"Column\",\"children\":{\"path\":\"gone_1\",\"comp"
    "onentId\":\"gone_go_1\"}},{\"id\":\"gone_go_1\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"gone_lin"
    "e\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_1\"}}}},{\"id\":\"there_2\",\"component\":\"C"
    "olumn\",\"children\":{\"path\":\"there_2\",\"componentId\":\"there_go_2\"}},{\"id\":\"there_go_2\",\"component\":\"Butto"
    "n\",\"variant\":\"borderless\",\"child\":\"there_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"li"
    "nk:key_2\"}}}},{\"id\":\"gone_2\",\"component\":\"Column\",\"children\":{\"path\":\"gone_2\",\"componentId\":\"gone_go_2"
    "\"}},{\"id\":\"gone_go_2\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"gone_line\",\"action\":{\"eve"
    "nt\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_2\"}}}},{\"id\":\"there_3\",\"component\":\"Column\",\"children\":"
    "{\"path\":\"there_3\",\"componentId\":\"there_go_3\"}},{\"id\":\"there_go_3\",\"component\":\"Button\",\"variant\":\"bor"
    "derless\",\"child\":\"there_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_3\"}}}},{\"id"
    "\":\"gone_3\",\"component\":\"Column\",\"children\":{\"path\":\"gone_3\",\"componentId\":\"gone_go_3\"}},{\"id\":\"gone_"
    "go_3\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"gone_line\",\"action\":{\"event\":{\"name\":\"_go"
    "\",\"context\":{\"to\":\"link:key_3\"}}}},{\"id\":\"there_line\",\"component\":\"Row\",\"align\":\"center\",\"children\""
    ":[\"name\",\"there_word\"]},{\"id\":\"name\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path"
    "\":\"name\"}},{\"id\":\"there_word\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"text\":\"Replace\"},{\"id\":\"gone_l"
    "ine\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"name\",\"gone_word\"]},{\"id\":\"gone_word\",\"componen"
    "t\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"warning\",\"text\":{\"@path\":\"word\"}},{\"id\":\"bare\",\"component\":"
    "\"Column\",\"children\":{\"path\":\"bare\",\"componentId\":\"bare_line\"}},{\"id\":\"bare_line\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"text\":{\"@path\":\"line\"}}]}";
static const face_source face_block_keys_wrong_sources[] = {
    {.name = "keys", .look = &club_look_posting_key_store},
};

const screenblock_drawn face_blocks_4[FACE_BLOCKS_4] = {
    {.name = "keys_wrong", .document = face_block_keys_wrong_document, .sources = face_block_keys_wrong_sources, .number = 87, .source_count = 1},
};
