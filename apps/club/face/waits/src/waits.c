#include "apps/club/face/waits/waits.h"

#include "lib/base/core/parse.h"

enum { WAITS_COLUMNS = 7, WAITS_COUNT_MAX = 40 };

typedef struct waits_tally {
    uint64_t count;
    bool known;
    bool more;
    uint8_t reserved[6];
} waits_tally;

static const rows_field waits_columns[WAITS_COLUMNS] = {
    {.name = "id", .shape = WAITS_SHAPE, .key = WAITS_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .label = "Number",
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The one row of this card"},
    {.name = "title", .shape = WAITS_SHAPE, .key = WAITS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS, .label = "Waits",
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "posts_count", .shape = WAITS_SHAPE, .key = WAITS_KEY_POSTS_COUNT, .kind = ROWS_COLUMN_NUMBER, .label = "Posts", .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .fact = "Posts that wait for the yes of this person; not known: not to be seen here or not read"},
    {.name = "articles_count", .shape = WAITS_SHAPE, .key = WAITS_KEY_ARTICLES_COUNT, .kind = ROWS_COLUMN_NUMBER, .label = "Articles", .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .fact = "Articles this person has still to read, counted up to 40; not known: not read"},
    {.name = "articles_more", .shape = WAITS_SHAPE, .key = WAITS_KEY_ARTICLES_MORE, .kind = ROWS_COLUMN_SWITCH, .label = "More", .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .fact = "There are more articles than articles_count says"},
    {.name = "to_posts", .shape = WAITS_SHAPE, .key = WAITS_KEY_TO_POSTS, .kind = ROWS_COLUMN_LINK, .label = "Open posts", .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .thing = "page_posts", .fact = "The page with the posts; not known: no post waits"},
    {.name = "to_articles", .shape = WAITS_SHAPE, .key = WAITS_KEY_TO_ARTICLES, .kind = ROWS_COLUMN_LINK, .label = "Open articles", .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .thing = "page_knowhow", .fact = "The page with the articles; not known: nothing to read"},
};

const rows_table waits_table = {.columns = waits_columns, .shape = WAITS_SHAPE, .column_count = WAITS_COLUMNS};

static bool waits_there(const rows_data *data, bool read) {
    return read && data != NULL && data->table != NULL;
}

static waits_tally waits_of_posts(const waits_ask *ask) {
    char digits[ROWS_DIGITS_BYTES];
    rows_place place = {0};
    waits_tally tally = {0};
    if (!waits_there(ask->posts, ask->posts_read)) return tally;
    tally.known = true;
    if (!rows_data_next(ask->posts, &place)) return tally;
    tally.known = core_parse_u64(rows_data_text(ask->posts, place, core_str_from_cstr("count"), digits), &tally.count);
    return tally;
}

static waits_tally waits_of_articles(const waits_ask *ask) {
    const rows_data *data = ask->articles;
    rows_place place = {0};
    waits_tally tally = {0};
    if (!waits_there(data, ask->articles_read)) return tally;
    tally.known = true;
    while (tally.count < WAITS_COUNT_MAX && rows_data_next(data, &place)) tally.count++;
    if (tally.count == 0) return tally;
    tally.more = ask->articles_cut || rows_data_next(data, &place);
    if (rows_data_rest(data, (rows_place){.end = data->bytes}, data->table->shape) > 0) tally.more = true;
    return tally;
}

void waits_fill(rows *builder, const waits_ask *ask) {
    if (builder == NULL || ask == NULL) return;
    waits_tally posts = waits_of_posts(ask);
    waits_tally articles = waits_of_articles(ask);
    if (posts.count == 0 && articles.count == 0) return;
    rows_begin(builder, WAITS_SHAPE);
    rows_text_data(builder, WAITS_KEY_ID, core_str_from_cstr("waits"));
    if (posts.known) rows_unsigned_data(builder, WAITS_KEY_POSTS_COUNT, posts.count);
    if (articles.known) rows_unsigned_data(builder, WAITS_KEY_ARTICLES_COUNT, articles.count);
    if (articles.known) rows_unsigned_data(builder, WAITS_KEY_ARTICLES_MORE, articles.more ? 1 : 0);
    if (posts.count > 0) rows_text_data(builder, WAITS_KEY_TO_POSTS, core_str_from_cstr("page_posts:all"));
    if (articles.count > 0) rows_text_data(builder, WAITS_KEY_TO_ARTICLES, core_str_from_cstr("page_knowhow:all"));
}
