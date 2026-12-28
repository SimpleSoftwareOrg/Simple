#include "apps/club/face/face_collect_bar.h"

#include "apps/club/face/looks.h"
#include "systems/trade/recipes/recipes_ask/recipes_ask.h"

typedef enum { BAR_UNTOLD = 0, BAR_TOLD, BAR_BROKEN } bar_given;

typedef struct bar_work {
    const face_day_from *from;
    const face_day_ask *ask;
    face_day_answer *answer;
    const items_menu *menu;
} bar_work;

static bar_given bar_thing(const face_day_ask *ask, const char *name, core_str_t *text) {
    const json_value_t *given = json_obj_get(ask->arguments, core_str_from_cstr(name));
    if (given == NULL) return BAR_UNTOLD;
    return json_get_str(given, text) ? BAR_TOLD : BAR_BROKEN;
}

static uint8_t bar_rows(const face_day_ask *ask) {
    return (ask->rows < ROWS_PAGE_ROWS ? ask->rows : ROWS_PAGE_ROWS) & UINT8_MAX;
}

static bool bar_categories(const bar_work *work) {
    view_categories_read read = {.menu = work->menu, .scratch = &work->from->scratch->categories, .rows = bar_rows(work->ask),
                                 .sold_only = !work->ask->owner && !work->ask->viewer};
    face_day_answer *answer = work->answer;
    core_str_t text = {0};
    bar_given given = bar_thing(work->ask, "group", &text);
    if (given == BAR_BROKEN) return false;
    if (given == BAR_TOLD && !view_products_group_from_text(text, &read.group)) return true;
    if (work->ask->after.len > 0) answer->gone = !view_categories_list_before(&read, work->ask->after, &read.before);
    answer->before = read.before;
    return view_categories_list_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool bar_waiting_groups(const bar_work *work) {
    view_categories_read read = {.menu = work->menu, .scratch = &work->from->scratch->categories, .rows = bar_rows(work->ask), .owner = work->ask->owner};
    face_day_answer *answer = work->answer;
    if (work->ask->after.len > 0) answer->gone = !view_categories_waiting_before(&read, work->ask->after, &read.before);
    answer->before = read.before;
    return view_categories_waiting_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static view_products_read bar_products_read(const bar_work *work) {
    return (view_products_read){.menu = work->menu, .scratch = &work->from->scratch->products, .rows = bar_rows(work->ask), .owner = work->ask->owner};
}

static bool bar_products(const bar_work *work) {
    view_products_read read = bar_products_read(work);
    face_day_answer *answer = work->answer;
    core_str_t text = {0};
    if (bar_thing(work->ask, "category", &text) != BAR_TOLD) return false;
    if (!view_products_group_from_text(text, &read.group)) return true;
    if (work->ask->after.len > 0) answer->gone = !view_products_list_before(&read, work->ask->after, &read.before);
    answer->before = read.before;
    return view_products_list_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool bar_changes(const bar_work *work) {
    view_products_read read = bar_products_read(work);
    face_day_answer *answer = work->answer;
    if (work->ask->after.len > 0) answer->gone = !view_products_changes_before(&read, work->ask->after, &read.before);
    answer->before = read.before;
    return view_products_changes_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool bar_product(const bar_work *work) {
    view_products_read read = bar_products_read(work);
    core_str_t text = {0};
    if (bar_thing(work->ask, "product", &text) != BAR_TOLD) return false;
    if (!view_products_product_from_text(work->menu, text, &read.product)) return true;
    return view_products_one_collect(&read, work->answer->place, work->answer->capacity, &work->answer->bytes);
}

static bool bar_recipe(const bar_work *work) {
    recipes_ask_place place = {.place = work->answer->place, .capacity = work->answer->capacity};
    const recipes_book *book = work->from->state(work->from->context, "recipes.book", sizeof(recipes_book));
    core_str_t text = {0};
    uint32_t key = 0;
    items_view shown = {0};
    if (book == NULL || bar_thing(work->ask, "product", &text) != BAR_TOLD) return false;
    if (!view_products_product_from_text(work->menu, text, &key) || !items_item_view(work->menu, key, &shown) || shown.pos_id == 0) return true;
    bool whole = recipes_ask_product_collect(book, shown.pos_id, &place);
    work->answer->bytes = place.bytes;
    return whole;
}

bool face_collect_bar(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    static const struct {
        const face_look *look;
        bool (*collect)(const bar_work *work);
    } reads[] = {{&club_look_pos_list_categories, bar_categories}, {&club_look_pos_list_products, bar_products},
                 {&club_look_pos_product, bar_product},            {&club_look_pos_check_changes, bar_changes},
                 {&club_look_pos_waiting_groups, bar_waiting_groups}, {&club_look_recipes_get, bar_recipe}};
    bar_work work = {.from = from, .ask = ask, .answer = answer};
    for (uint32_t index = 0; index < sizeof reads / sizeof reads[0]; index++) {
        if (reads[index].look != ask->look) continue;
        work.menu = from->state(from->context, "pos.menu", sizeof(items_menu));
        return work.menu != NULL && reads[index].collect(&work);
    }
    return false;
}

static core_str_t bar_group_title(const items_menu *menu, core_str_t text) {
    uint32_t group = 0;
    items_category_info info;
    if (!view_products_group_from_text(text, &group)) return (core_str_t){0};
    if (!items_category_describe(menu, group, &info) || (info.flags & POS_CATEGORY_FLAG_GONE) != 0u) return (core_str_t){0};
    return info.name;
}

static core_str_t bar_product_title(const items_menu *menu, core_str_t text) {
    uint32_t key = 0;
    items_view shown = {0};
    if (!view_products_product_from_text(menu, text, &key) || !items_item_view(menu, key, &shown)) return (core_str_t){0};
    return shown.name;
}

core_str_t face_bar_title(const face_day_from *from, const face_day_ask *ask, bool is_group) {
    if (from == NULL || from->state == NULL || ask == NULL) return (core_str_t){0};
    const items_menu *menu = from->state(from->context, "pos.menu", sizeof(items_menu));
    if (menu == NULL) return (core_str_t){0};
    return is_group ? bar_group_title(menu, ask->after) : bar_product_title(menu, ask->after);
}
