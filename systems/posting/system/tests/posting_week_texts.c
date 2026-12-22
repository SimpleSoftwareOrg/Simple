#include "systems/posting/system/tests/posting_week_texts.h"

const char posting_week_lang_one[] = "bg";
const char posting_week_lang_two[] = "en";
const char posting_week_variant[] = "landscape";

const posting_week_event posting_week_events[POSTING_WEEK_EVENTS] = {
    {.name = "Lantern Supper",
     .short_bg = "Вечеря на свещи. Музиката е тиха.",
     .short_en = "Supper by candlelight. The music is quiet.",
     .dress_bg = "Топли цветове",
     .dress_en = "Warm colours",
     .picture = "week/lantern-supper.jpg",
     .start_utc = 1800381600,
     .end_utc = 1800394200,
     .text = "19.01 | 20:00\n\n"
             "Вечеря на свещи.\n"
             "Музиката е тиха.\n\n"
             "Дрескод: Топли цветове\n\n"
             "---\n\n"
             "19.01 | 20:00\n\n"
             "Supper by candlelight.\n"
             "The music is quiet.\n\n"
             "Dress code: Warm colours"},
    {.name = "Paper Boats",
     .short_bg = "Сгъваме лодки от хартия! Няма нужда от опит.",
     .short_en = "We fold boats from paper! No practice needed.",
     .dress_bg = "",
     .dress_en = "",
     .picture = "week/paper-boats.jpg",
     .start_utc = 1800466200,
     .end_utc = 1800477000,
     .text = "20.01 | 19:30\n\n"
             "Сгъваме лодки от хартия!\n"
             "Няма нужда от опит.\n\n"
             "---\n\n"
             "20.01 | 19:30\n\n"
             "We fold boats from paper!\n"
             "No practice needed."},
    {.name = "Dice and Tea",
     .short_bg = "Игри на всяка маса 🎲. Чаят е от нас.",
     .short_en = "Games at every table 🎲. The tea is on us.",
     .dress_bg = "Удобни дрехи",
     .dress_en = "Comfortable clothes",
     .picture = "week/dice-and-tea.jpg",
     .start_utc = 1800558000,
     .end_utc = 1800572400,
     .text = "21.01 | 21:00\n\n"
             "Игри на всяка маса 🎲.\n"
             "Чаят е от нас.\n\n"
             "Дрескод: Удобни дрехи\n\n"
             "---\n\n"
             "21.01 | 21:00\n\n"
             "Games at every table 🎲.\n"
             "The tea is on us.\n\n"
             "Dress code: Comfortable clothes"},
    {.name = "Night Train",
     .short_bg = "Две зали — една до сутринта. Последният танц е в четири.",
     .short_en = "Two rooms — one until morning. The last dance is at four.",
     .dress_bg = "Черно и сребърно",
     .dress_en = "Black and silver",
     .picture = "week/night-train.jpg",
     .start_utc = 1800648000,
     .end_utc = 1800669600,
     .text = "22.01 | 22:00\n\n"
             "Две зали - една до сутринта.\n"
             "Последният танц е в четири.\n\n"
             "Дрескод: Черно и сребърно\n\n"
             "---\n\n"
             "22.01 | 22:00\n\n"
             "Two rooms - one until morning.\n"
             "The last dance is at four.\n\n"
             "Dress code: Black and silver"},
    {.name = "Slow Sunday",
     .short_bg = "Плочи и дълги разговори.",
     .short_en = "Records and long talks.",
     .dress_bg = "Вълнени чорапи",
     .dress_en = "Woollen socks",
     .picture = "week/slow-sunday.jpg",
     .start_utc = 1800806400,
     .end_utc = 1800820800,
     .text = "24.01 | 18:00\n\n"
             "Плочи и дълги разговори.\n\n"
             "Дрескод: Вълнени чорапи\n\n"
             "---\n\n"
             "24.01 | 18:00\n\n"
             "Records and long talks.\n\n"
             "Dress code: Woollen socks"}
};

const posting_week_event posting_week_moved = {
    .name = "Paper Boats",
    .short_bg = "Сгъваме лодки от хартия! Няма нужда от опит.",
    .short_en = "We fold boats from paper! No practice needed.",
    .dress_bg = "",
    .dress_en = "",
    .picture = "week/paper-boats.jpg",
    .start_utc = 1800727200,
    .end_utc = 1800738000,
    .text = "23.01 | 20:00\n\n"
            "Сгъваме лодки от хартия!\n"
            "Няма нужда от опит.\n\n"
            "---\n\n"
            "23.01 | 20:00\n\n"
            "We fold boats from paper!\n"
            "No practice needed."
};

const posting_week_event posting_week_renamed = {
    .name = "Dominoes and Tea",
    .short_bg = "Домино на всяка маса 🎲. Чаят е от нас.",
    .short_en = "Dominoes at every table 🎲. The tea is on us.",
    .dress_bg = "Удобни дрехи",
    .dress_en = "Comfortable clothes",
    .picture = "week/dice-and-tea.jpg",
    .start_utc = 1800558000,
    .end_utc = 1800572400,
    .text = "21.01 | 21:00\n\n"
            "Домино на всяка маса 🎲.\n"
            "Чаят е от нас.\n\n"
            "Дрескод: Удобни дрехи\n\n"
            "---\n\n"
            "21.01 | 21:00\n\n"
            "Dominoes at every table 🎲.\n"
            "The tea is on us.\n\n"
            "Dress code: Comfortable clothes"
};
