#include "systems/money/money/catalog/money_catalog.h"

const declare_tool money_rows[MONEY_TOOLS] = {
    {.name = "get_night_income",
     .title = "Get one night's income",
     .description = "Shows the income of one night at the club. Give either date (YYYY-MM-DD, the local date the night st"
                   "arts; a night runs from noon to noon local time) or event_id (the UUID of a calendar event; its nigh"
                   "t is the one its start falls in). The answer says whether the night is final (all its receipts taken"
                   " in) or still running, and gives the calendar event(s) of the night, income split bar / door / other"
                   ", payments split cash / card / other, tips, receipt counts, and the forecast with the difference to "
                   "expected in euro and percent. All amounts are euro, gross (VAT included), from the receipts of the p"
                   "oint-of-sale system (POS) or, for nights before it, from imported night totals (bar and door only). "
                   "Income does not include tips. Tips are tips recorded at the bar's POS; tips given on the card termin"
                   "al's own prompt are not included. Times are local time. Reads only; changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"The night as YY"
              "YY-MM-DD, the local date it starts.\"},\"event_id\":{\"type\":\"string\",\"description\":\"UUID of a"
              " calendar event; its night is used.\"}}}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_income",
     .title = "List income by night",
     .description = "Lists income night by night for a range of nights, with a totals line. Give from_date and to_date (Y"
                   "YYY-MM-DD, the local dates the nights start, both included, at most 62 nights). Lists only nights th"
                   "at have income, a forecast or a calendar event. Each line gives the night's state (final, not final,"
                   " not started, or imported for nights before the point-of-sale system), income split bar / door / oth"
                   "er, payments cash / card / other, tips, receipts and voids, the forecast with the difference to expe"
                   "cted, and the event names. All amounts are euro, gross (VAT included). Income does not include tips."
                   " Tips are tips recorded at the bar's POS; tips given on the card terminal's own prompt are not inclu"
                   "ded. A long answer stops after a whole night and its last line gives the offset that continues it. R"
                   "eads only; changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_date\":{\"type\":\"string\",\"description\":\"First nigh"
              "t, YYYY-MM-DD.\"},\"to_date\":{\"type\":\"string\",\"description\":\"Last night, YYYY-MM-DD, at most"
              " 61 days after from_date.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":62,\"descrip"
              "tion\":\"Listed nights to skip; the last line of a cut answer gives it.\"}},\"required\":[\"from_dat"
              "e\",\"to_date\"]}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_night_forecast",
     .title = "Set a night's forecast",
     .description = "Sets the forecast for one night by hand: expected income, optionally low and high, optionally the ex"
                   "pected bar and door parts. Give date (YYYY-MM-DD, the local date the night starts) and amounts in eu"
                   "ro, gross (VAT included), with at most two decimals; low must not be above expected, high not below "
                   "it, and bar plus door not above it. The forecast replaces any earlier forecast of that night, import"
                   "ed or by hand; the earlier one is not kept for display. It is refused when the stored forecast was m"
                   "ade later than this call. The change is immediate and lives only in this system; nothing is sent to "
                   "an outside system. It does not change income.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"The night as YY"
              "YY-MM-DD, the local date it starts.\"},\"expected\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1"
              "000000,\"description\":\"Expected income in euro, gross.\"},\"low\":{\"type\":\"number\",\"minimum\""
              ":0,\"maximum\":1000000,\"description\":\"Low end of the forecast in euro.\"},\"high\":{\"type\":\"nu"
              "mber\",\"minimum\":0,\"maximum\":1000000,\"description\":\"High end of the forecast in euro.\"},\"ba"
              "r\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000000,\"description\":\"Expected bar income in "
              "euro.\"},\"door\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000000,\"description\":\"Expected "
              "door income in euro.\"}},\"required\":[\"date\",\"expected\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "list_cash_ledger",
     .title = "List the cash ledger",
     .description = "Lists the club's cash ledger line by line for a range of nights, oldest first: every cash entry (cas"
                   "h put into or taken out of the club's cash) and every cash count, with the book balance after each e"
                   "ntry. Give from_date and to_date (YYYY-MM-DD, the nights, both included, at most 366 nights); to_dat"
                   "e defaults to the current night and from_date to 6 nights before to_date. Optionally give kind, cate"
                   "gory or direction to list only matching entries; counts are then not listed. Voided entries are list"
                   "ed, marked VOIDED, and count for nothing. Each line gives the entry or count id, the amount, kind an"
                   "d category, the till for till takings, the counterparty, who recorded it and when, and the note; a c"
                   "ount line gives the counted cash, the book balance before it, the difference and whether it was book"
                   "ed as a correction. Amounts are euro; times are local time. A long answer stops after a whole line a"
                   "nd its last line gives the offset that continues it. Reads only; changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_date\":{\"type\":\"string\",\"description\":\"First nigh"
              "t, YYYY-MM-DD; default 6 nights before to_date.\"},\"to_date\":{\"type\":\"string\",\"description\":"
              "\"Last night, YYYY-MM-DD, at most 365 days after from_date; default the current night.\"},\"kind\":{"
              "\"type\":\"string\",\"enum\":[\"income\",\"expense\",\"refund\",\"transfer\",\"correction\",\"openin"
              "g\"],\"description\":\"Only entries of this kind.\"},\"category\":{\"type\":\"string\",\"enum\":[\"o"
              "perations\",\"supplies\",\"materials\",\"delivery_handling\",\"supplier_delivery\",\"transport_waste"
              "\",\"staff_advance\",\"owner_transfer\",\"pass_through\",\"count_reconciliation\"],\"description\":"
              "\"Only entries of this category.\"},\"direction\":{\"type\":\"string\",\"enum\":[\"in\",\"out\"],\"d"
              "escription\":\"Only cash put in, or only cash taken out.\"},\"offset\":{\"type\":\"integer\",\"minim"
              "um\":0,\"maximum\":6656,\"description\":\"Matching lines to skip; the last line of a cut answer give"
              "s it.\"}}}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_cash_balance",
     .title = "Get the cash balance",
     .description = "Shows the book balance of the club's cash (the sum of every cash entry not voided) now, or after the"
                   " night given as date (YYYY-MM-DD), with the last cash count up to then: what was counted, by whom an"
                   "d when, what the book said before it, the difference and whether it was booked as a correction, and "
                   "the cash put in and taken out since. Amounts are euro; times are local time. Reads only; changes not"
                   "hing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"A night as YYYY"
              "-MM-DD; default now.\"}}}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_cash_summary",
     .title = "Summarize the cash ledger",
     .description = "Sums the club's cash ledger over a range of nights: the book balance before and after, cash put in a"
                   "nd taken out by kind and category, the cash counts and their differences, and night by night the cas"
                   "h of the point-of-sale (POS) receipts against the till cash booked into the ledger for that night. G"
                   "ive from_date and to_date (YYYY-MM-DD, both included, at most 366 nights). POS cash is the cash paid"
                   " on the night's receipts, refunds subtracted, tips recorded at the POS included; nights with only im"
                   "ported night totals have no POS cash figure. Voided entries are not counted. Amounts are euro. A lon"
                   "g answer stops after a whole night and its last line gives the offset that continues it. Reads only;"
                   " changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_date\":{\"type\":\"string\",\"description\":\"First nigh"
              "t, YYYY-MM-DD.\"},\"to_date\":{\"type\":\"string\",\"description\":\"Last night, YYYY-MM-DD, at most"
              " 365 days after from_date.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":366,\"descr"
              "iption\":\"Nights of the till list to skip; the last line of a cut answer gives it.\"}},\"required\""
              ":[\"from_date\",\"to_date\"]}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_cash_counts",
     .title = "List cash counts",
     .description = "Lists the cash counts of a range of nights, oldest first: who counted and when, the notes and coins "
                   "counted, the book balance before the count, the difference (counted minus book) with how serious it "
                   "is, whether it was booked as a correction, and the cash put in and taken out since the count before."
                   " Give from_date and to_date (YYYY-MM-DD, both included, at most 366 nights); to_date defaults to the"
                   " current night and from_date to 365 nights before it. Amounts are euro; times are local time. A long"
                   " answer stops after a whole count and its last line gives the offset that continues it. Reads only; "
                   "changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_date\":{\"type\":\"string\",\"description\":\"First nigh"
              "t, YYYY-MM-DD; default 365 nights before to_date.\"},\"to_date\":{\"type\":\"string\",\"description"
              "\":\"Last night, YYYY-MM-DD, at most 365 days after from_date; default the current night.\"},\"offse"
              "t\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":512,\"description\":\"Counts to skip; the last l"
              "ine of a cut answer gives it.\"}}}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "add_cash_entry",
     .title = "Add a cash entry",
     .description = "Records one movement of the club's cash: cash put in (direction in) or taken out (direction out), fo"
                   "r example till takings, a supplier or a crew member paid in cash, a cash refund, or cash moved to or"
                   " from the owner or a bank. Needs direction, amount (euro, at most two decimals, at most 20000), coun"
                   "terparty (who paid or was paid, or where the cash went; at most 32 bytes: about 16 Cyrillic or 32 La"
                   "tin letters) and note (what it was for; at most 768 bytes). date (YYYY-MM-DD, the night it belongs t"
                   "o; a night runs from noon to noon) defaults to the current night. kind defaults to income for in and"
                   " expense for out; give refund for cash given back to a guest, transfer for cash moved to or from the"
                   " owner, a staff member's own money or a bank (category owner_transfer, staff_advance or pass_through"
                   "), correction to book a count difference by hand (category count_reconciliation), opening only as th"
                   "e very first line of an empty ledger. category defaults to operations; an expense may also be suppli"
                   "es, materials, delivery_handling, supplier_delivery or transport_waste. till (door or bar) marks inc"
                   "ome taken from that till. The entry goes after every line already booked for its night. It is refuse"
                   "d when that would put it before a cash count of a later night, unless before_count is true; before_c"
                   "ount true also puts it before the first count of its own night (for a payout forgotten before that c"
                   "ount). The answer then shows how each count's difference changed. To correct an entry, void it with "
                   "void_cash_entry and call this with replaces_entry_id: every field not given is copied from the voide"
                   "d entry. The change is immediate and lives only in this system. Entries are never edited or deleted.",
     .schema = "{\"type\":\"object\",\"properties\":{\"direction\":{\"type\":\"string\",\"enum\":[\"in\",\"out\"],\""
              "description\":\"in: cash put into the club's cash; out: cash taken out. Required unless replaces_ent"
              "ry_id is given.\"},\"amount\":{\"type\":\"number\",\"minimum\":0.01,\"maximum\":20000,\"description"
              "\":\"Euro, at most two decimals, for example 45.50. Required unless replaces_entry_id is given.\"},"
              "\"counterparty\":{\"type\":\"string\",\"description\":\"Who paid or was paid, or where the cash went"
              "; 1 to 32 bytes. Required unless replaces_entry_id is given.\"},\"note\":{\"type\":\"string\",\"desc"
              "ription\":\"What it was for; 1 to 768 bytes. Required unless replaces_entry_id is given.\"},\"date\""
              ":{\"type\":\"string\",\"description\":\"The night as YYYY-MM-DD; default the current night.\"},\"kin"
              "d\":{\"type\":\"string\",\"enum\":[\"income\",\"expense\",\"refund\",\"transfer\",\"correction\",\"o"
              "pening\"],\"description\":\"Default income for in, expense for out.\"},\"category\":{\"type\":\"stri"
              "ng\",\"enum\":[\"operations\",\"supplies\",\"materials\",\"delivery_handling\",\"supplier_delivery\""
              ",\"transport_waste\",\"staff_advance\",\"owner_transfer\",\"pass_through\",\"count_reconciliation\"]"
              ",\"description\":\"Default operations (count_reconciliation for a correction).\"},\"till\":{\"type\""
              ":\"string\",\"enum\":[\"door\",\"bar\"],\"description\":\"Income taken from this till.\"},\"replaces"
              "_entry_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":6144,\"description\":\"A voided entry th"
              "is one enters again; fields not given are copied from it.\"},\"before_count\":{\"type\":\"boolean\","
              "\"description\":\"true to allow the entry before a cash count, which changes that count's difference"
              ".\"}}}",
     .annotations = 0},
    {.name = "void_cash_entry",
     .title = "Void a cash entry",
     .description = "Voids one entry of the cash ledger: it stays listed, marked VOIDED with who voided it, when and why,"
                   " and no longer counts in the balance. Give entry_id (from list_cash_ledger) and reason (at most 52 b"
                   "ytes: about 26 Cyrillic or 52 Latin letters). Voiding an entry that lies before a cash count changes"
                   " that count's difference and needs before_count true; the answer shows how each count's difference c"
                   "hanged. A void cannot be undone; to enter the entry again with the right values call add_cash_entry "
                   "with replaces_entry_id, which copies every field not given. The change is immediate and lives only i"
                   "n this system.",
     .schema = "{\"type\":\"object\",\"properties\":{\"entry_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":61"
              "44,\"description\":\"The entry to void, from list_cash_ledger.\"},\"reason\":{\"type\":\"string\",\""
              "description\":\"Why it is voided; 1 to 52 bytes.\"},\"before_count\":{\"type\":\"boolean\",\"descrip"
              "tion\":\"true to allow voiding an entry that lies before a cash count, which changes that count's di"
              "fference.\"}},\"required\":[\"entry_id\",\"reason\"]}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "record_cash_count",
     .title = "Record a cash count",
     .description = "Records a count of the club's cash and compares it with the book balance; the difference (counted mi"
                   "nus book) is always shown. Book the night's takings and payouts first: the count is compared with ev"
                   "ery entry booked so far and goes after them; it is refused when the ledger already has lines for a l"
                   "ater night. Give the counted notes and coins as pieces, an object from denomination in euro (500, 20"
                   "0, 100, 50, 20, 10, 5, 2, 1) to the number of pieces (0 to 9999), plus coins (euro, other coins, at "
                   "most two decimals), or give only total (euro) when the pieces were not counted; at most 100000 in al"
                   "l. date (YYYY-MM-DD) is the night whose cash is counted and defaults to the current night (a night r"
                   "uns from noon to noon, so a count at 05:00 belongs to the night before). book_difference (default tr"
                   "ue) also books the difference as a correction entry, so the book follows the counted cash from here "
                   "on; give false to leave the book as it is, for example while payouts are still being collected. A no"
                   "te (at most 768 bytes) is optional. The change is immediate and lives only in this system.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"The night as YY"
              "YY-MM-DD; default the current night.\"},\"pieces\":{\"type\":\"object\",\"properties\":{\"500\":{\"t"
              "ype\":\"integer\",\"minimum\":0,\"maximum\":9999},\"200\":{\"type\":\"integer\",\"minimum\":0,\"maxi"
              "mum\":9999},\"100\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999},\"50\":{\"type\":\"integer"
              "\",\"minimum\":0,\"maximum\":9999},\"20\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999},\"10"
              "\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999},\"5\":{\"type\":\"integer\",\"minimum\":0,"
              "\"maximum\":9999},\"2\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999},\"1\":{\"type\":\"inte"
              "ger\",\"minimum\":0,\"maximum\":9999}},\"additionalProperties\":false,\"description\":\"Pieces count"
              "ed per denomination in euro.\"},\"coins\":{\"type\":\"number\",\"minimum\":0,\"maximum\":100000,\"de"
              "scription\":\"Euro in coins not given as pieces.\"},\"total\":{\"type\":\"number\",\"minimum\":0,\"m"
              "aximum\":100000,\"description\":\"The counted euro, when no pieces are given; with pieces it must ma"
              "tch.\"},\"book_difference\":{\"type\":\"boolean\",\"description\":\"Default true: book the differenc"
              "e as a correction entry.\"},\"note\":{\"type\":\"string\",\"description\":\"Optional, at most 768 by"
              "tes.\"}}}",
     .annotations = 0},
    {.name = "book_till_cash",
     .title = "Book a night's till cash",
     .description = "Books the cash of one night's point-of-sale (POS) receipts into the cash ledger as one income entry "
                   "for both tills: the cash paid on the night's completed receipts, refunds subtracted, tips recorded a"
                   "t the POS included. Give date (YYYY-MM-DD, the night). A night that is not final yet is booked with "
                   "the receipts taken in so far, and the answer says so. Refused when that night already has till cash "
                   "booked (void that entry first) and for nights that have only imported night totals; nothing is booke"
                   "d for a night without POS cash. The entry goes after every line already booked for its night; before"
                   "_count works as in add_cash_entry. The change is immediate and lives only in this system; it changes"
                   " neither the POS nor the income figures.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"The night as YY"
              "YY-MM-DD.\"},\"before_count\":{\"type\":\"boolean\",\"description\":\"true to allow the entry before"
              " a cash count, which changes that count's difference.\"}},\"required\":[\"date\"]}",
     .annotations = 0},
    {.name = "set_night_income",
     .title = "Set a past night's income",
     .description = "Sets the income of one past night that has no point-of-sale (POS) receipts by hand: bar and door, a"
                   "nd optionally the number of visitors. Give date (YYYY-MM-DD, the local date the night starts) and b"
                   "ar and door in euro, gross (VAT included), with at most two decimals; give 0 for a part without inc"
                   "ome. A later call with other figures corrects the night and the answer names the old and the new on"
                   "es; visitors left out keep the stored number. It is refused for a night that has POS receipts and f"
                   "or a night that is not over. The night then counts as final and is shown like an imported one: bar "
                   "and door only, no cash, card or tips. Should POS receipts of that night be taken in later, they rep"
                   "lace these figures. The change is immediate and lives only in this system; nothing is sent to an ou"
                   "tside system. It does not change the forecast.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"The night as Y"
              "YYY-MM-DD, the local date it starts.\"},\"bar\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000"
              "000,\"description\":\"Bar income in euro, gross.\"},\"door\":{\"type\":\"number\",\"minimum\":0,\"m"
              "aximum\":1000000,\"description\":\"Door income in euro, gross.\"},\"visitors\":{\"type\":\"integer"
              "\",\"minimum\":1,\"maximum\":100000,\"description\":\"Visitors of the night; left out, the stored n"
              "umber stays.\"}},\"required\":[\"date\",\"bar\",\"door\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "add_cost_line",
     .title = "Add a cost line",
     .description = "Adds one kind of cost of the club, such as bar staff, rent or a DJ. how says what a rate is for "
                    "and result how it counts; both stay for the life of the line. Two steps: without confirm it chan"
                    "ges nothing, says what will be different and names seen; then call again with confirm true and t"
                    "hat seen. Refused when something newer was stored meanwhile. Line names and reasons are kept for"
                    " ever, also when a call is refused: no names of people, nothing about health.",
     .schema = "{\"type\":\"object\",\"properties\":{\"name\":{\"type\":\"string\",\"description\":\"Name of the"
               " line, at most 48 bytes.\"},\"how\":{\"type\":\"string\",\"enum\":[\"per_person_night\",\"per_pe"
               "rson_event\",\"per_hour\",\"per_night\",\"per_month\",\"share_of_door\"],\"description\":\"What "
               "a rate of this line is for.\"},\"result\":{\"type\":\"string\",\"enum\":[\"cost\",\"set_aside\","
               "\"investment\",\"once\"],\"description\":\"cost (default): comes again. set_aside: counts, not s"
               "pent. investment: below the result. once: comes once.\"},\"confirm\":{\"type\":\"boolean\",\"des"
               "cription\":\"True to write it; leave out to look first.\"},\"seen\":{\"type\":\"integer\",\"desc"
               "ription\":\"The number the look before gave.\"}},\"required\":[\"name\",\"how\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "rename_cost_line",
     .title = "Rename a cost line",
     .description = "Gives a cost line another name; nothing else changes. Two steps: without confirm it changes noth"
                    "ing, says what will be different and names seen; then call again with confirm true and that seen"
                    ". Refused when something newer was stored meanwhile. Line names and reasons are kept for ever, a"
                    "lso when a call is refused: no names of people, nothing about health.",
     .schema = "{\"type\":\"object\",\"properties\":{\"line\":{\"type\":\"string\",\"description\":\"The line, b"
               "y its name.\"},\"name\":{\"type\":\"string\",\"description\":\"The new name.\"},\"confirm\":{\"t"
               "ype\":\"boolean\",\"description\":\"True to write it; leave out to look first.\"},\"seen\":{\"ty"
               "pe\":\"integer\",\"description\":\"The number the look before gave.\"}},\"required\":[\"line\",\""
               "name\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "set_cost_position",
     .title = "Set the shift position of a cost line",
     .description = "Says which position of the shift list counts for a cost line from a day on, or that it no longer"
                    " does (ended true). Two steps: without confirm it changes nothing, says what will be different a"
                    "nd names seen; then call again with confirm true and that seen. Refused when something newer was"
                    " stored meanwhile.",
     .schema = "{\"type\":\"object\",\"properties\":{\"line\":{\"type\":\"string\",\"description\":\"The line, b"
               "y its name.\"},\"position\":{\"type\":\"string\",\"description\":\"The position of the shift lis"
               "t, by its name.\"},\"from\":{\"type\":\"string\",\"description\":\"From which day it holds, YYYY"
               "-MM-DD.\"},\"ended\":{\"type\":\"boolean\",\"description\":\"True: the position no longer counts"
               " for the line.\"},\"confirm\":{\"type\":\"boolean\",\"description\":\"True to write it; leave ou"
               "t to look first.\"},\"seen\":{\"type\":\"integer\",\"description\":\"The number the look before "
               "gave.\"}},\"required\":[\"line\",\"position\",\"from\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "set_cost_rate",
     .title = "Set the rate of a cost line",
     .description = "Sets what a cost line costs from a day on: an amount, or no rate (none true), or the end of the l"
                    "ine (ends true); give exactly one. For a share of the door the amount is a percent. A weekday or "
                    "kind not named keeps its older rate. A line ends for every weekday and kind. take_back true takes"
                    " back a rate said before. Two steps: without confirm it changes nothing, says what will be differ"
                    "ent and names seen; then call again with confirm true and that seen. Refused when something newer"
                    " was stored meanwhile. Line names and reasons are kept for ever, also when a call is refused: no "
                    "names of people, nothing about health.",
     .schema = "{\"type\":\"object\",\"properties\":{\"line\":{\"type\":\"string\",\"description\":\"The line, by its "
               "name.\"},\"from\":{\"type\":\"string\",\"description\":\"From which day it holds, YYYY-MM-DD.\"},\"amo"
               "unt\":{\"type\":\"number\",\"description\":\"Euro, or percent for a share of the door.\"},\"none\":{\""
               "type\":\"boolean\",\"description\":\"True: there is no rate.\"},\"ends\":{\"type\":\"boolean\",\"descr"
               "iption\":\"True: the line ends on that day.\"},\"about\":{\"type\":\"boolean\",\"description\":\"True:"
               " about, until the bill is here.\"},\"vat\":{\"type\":\"number\",\"description\":\"Percent of VAT conta"
               "ined in the amount, 0 for none; required with an amount.\"},\"paid\":{\"type\":\"string\",\"enum\":[\""
               "cash\",\"bank\"],\"description\":\"How it is paid.\"},\"reason\":{\"type\":\"string\",\"description\":"
               "\"Why, at most 200 bytes.\"},\"days\":{\"type\":\"string\",\"description\":\"all (default) or a list s"
               "uch as fri,sat.\"},\"kind\":{\"type\":\"string\",\"description\":\"One kind of night, named by an even"
               "t of its series or by the first 8 digits of the series id; all or left out: every kind.\"},\"take_back"
               "\":{\"type\":\"boolean\",\"description\":\"True: take back what was said with this line, from and kind"
               "; give no new value.\"},\"confirm\":{\"type\":\"boolean\",\"description\":\"True to write it; leave ou"
               "t to look first.\"},\"seen\":{\"type\":\"integer\",\"description\":\"The number the look before gave."
               "\"}},\"required\":[\"line\",\"from\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "set_usual_crew",
     .title = "Set the usual crew",
     .description = "Says how many people, or hours, a kind of night usually takes from a day on, without people on a "
                    "monthly pay, for several lines in one sentence. It is a proposal until somebody stands in the shi"
                    "ft list or a cost is entered; 0 means nobody. At most 24 lines at once. take_back true with line "
                    "takes back a number said before. Two steps: without confirm it changes nothing, says what will be"
                    " different and names seen; then call again with confirm true and that seen. Refused when somethin"
                    "g newer was stored meanwhile.",
     .schema = "{\"type\":\"object\",\"properties\":{\"lines\":{\"type\":\"array\",\"minItems\":1,\"maxItems\":24,\"it"
               "ems\":{\"type\":\"object\",\"properties\":{\"line\":{\"type\":\"string\"},\"number\":{\"type\":\"numbe"
               "r\",\"minimum\":0}},\"required\":[\"line\",\"number\"],\"additionalProperties\":false},\"description\""
               ":\"Each line and its usual number, in whole quarters.\"},\"from\":{\"type\":\"string\",\"description\""
               ":\"From which day it holds, YYYY-MM-DD.\"},\"days\":{\"type\":\"string\",\"description\":\"all (defaul"
               "t) or a list such as fri,sat.\"},\"kind\":{\"type\":\"string\",\"description\":\"One kind of night, na"
               "med by an event of its series or by the first 8 digits of the series id; all or left out: every kind."
               "\"},\"take_back\":{\"type\":\"boolean\",\"description\":\"True: take back what was said with this line"
               ", from, days and kind; give no new value.\"},\"line\":{\"type\":\"string\",\"description\":\"The line,"
               " only with take_back.\"},\"confirm\":{\"type\":\"boolean\",\"description\":\"True to write it; leave o"
               "ut to look first.\"},\"seen\":{\"type\":\"integer\",\"description\":\"The number the look before gave."
               "\"}},\"required\":[\"from\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "set_income_vat",
     .title = "Set the VAT of the income",
     .description = "Says which percent of VAT is contained in what came in from a day on, at the bar, the door and th"
                    "e other tills; give at least one. A day without one counts as not known, never as 0. take_back tr"
                    "ue takes back what was said from a day. Two steps: without confirm it changes nothing, says what "
                    "will be different and names seen; then call again with confirm true and that seen. Refused when s"
                    "omething newer was stored meanwhile.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from\":{\"type\":\"string\",\"description\":\"From which day it"
               " holds, YYYY-MM-DD.\"},\"bar_vat\":{\"type\":\"number\",\"minimum\":0,\"maximum\":100,\"descripti"
               "on\":\"Percent contained in the bar takings.\"},\"door_vat\":{\"type\":\"number\",\"minimum\":0,\"maxim"
               "um\":100,\"description\":\"Percent contained in the door takings.\"},\"o"
               "ther\":{\"type\":\"number\",\"description\":\"Percent contained in the other tills.\"},\"take_back\":{"
               "\"type\":\"boolean\",\"description\":\"True: take back what was said with this from; give no new value"
               ".\"},\"confirm\":{\"type\":\"boolean\",\"description\":\"True to write it; leave out to look first.\"}"
               ",\"seen\":{\"type\":\"integer\",\"description\":\"The number the look before gave.\"}},\"required\":["
               "\"from\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "list_costs",
     .title = "List the cost lines",
     .description = "Lists the cost lines with the rates that hold today and the VAT of the income; with line, everyth"
                    "ing stored of that line: rates and usual crews with their days, shift positions. A long answer sa"
                    "ys with which skip_rows to go on. Reads only; changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"line\":{\"type\":\"string\",\"description\":\"One line by its n"
               "ame: all that is stored of it.\"},\"skip_rows\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":100000,\"des"
               "cription\":\"Rows already read: where to go on, as the answer before named it.\"}}}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_salaried_person",
     .title = "Set who is on a monthly pay",
     .description = "Says that a person is on a monthly pay from a day on: the shifts of this person then cost nothin"
                    "g beside the shift list, at every cost line per person or per hour. Bills and entered costs stay"
                    " as they are. Two steps: without confirm it changes nothing, says what will be different and nam"
                    "es seen; then call again with confirm true and that seen. Refused when something newer was store"
                    "d meanwhile.",
     .schema = "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"string\",\"description\":\"The perso"
               "n: name, e-mail or number in the staff list.\"},\"from\":{\"type\":\"string\",\"description\":\""
               "From which day it holds, YYYY-MM-DD.\"},\"monthly\":{\"type\":\"boolean\",\"description\":\"True"
               ": a monthly pay covers the shifts, they cost nothing beside the shift list. False: they count ag"
               "ain.\"},\"replaces\":{\"type\":\"integer\",\"description\":\"The number of an earlier change of "
               "this person to take back for all days.\"},\"confirm\":{\"type\":\"boolean\",\"description\":\"Tr"
               "ue to write it; leave out to look first.\"},\"seen\":{\"type\":\"integer\",\"description\":\"The"
               " number the look before gave.\"}},\"required\":[\"person\",\"from\",\"monthly\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "set_cost",
     .title = "Enter what a cost line cost",
     .description = "Enters or corrects what a cost line cost on a night (a month for a line per month): amount, or num"
                    "ber of people or hours at that day's rate. 0.00 means it cost nothing. vat is always asked. take_b"
                    "ack true takes an entry away. Two steps: without confirm it changes nothing, shows what stands and"
                    " what will, and names seen, amount and, for a line per event, event; then call with confirm true an"
                    "d all it named. reason stays for ever, also when refused: no names of people, nothing about health.",
     .schema = "{\"type\":\"object\",\"properties\":{\"line\":{\"type\":\"string\",\"description\":\"The cost line, by "
               "its name.\"},\"date\":{\"type\":\"string\",\"description\":\"The night, YYYY-MM-DD.\"},\"month\":{\"typ"
               "e\":\"string\",\"description\":\"Line per month: YYYY-MM.\"},\"event\":{\"type\":\"string\",\"descripti"
               "on\":\"Line per person and event, night with several: its name or the 8 digits; with confirm the digits.\"},\"amou"
               "nt\":{\"type\""
               ":\"number\",\"description\":\"Euro, VAT included; below 0 is a credit.\"},\"number\":{\"type\":\"number"
               "\",\"minimum\":0,\"description\":\"People or hours; without amount, times the rate.\"},\"vat\":{\"type"
               "\":\"number\",\"minimum\":0,\"maximum\":100,\"description\":\"Percent inside the amount.\"},\"paid\":{"
               "\"type\":\"string\",\"enum\":[\"cash\",\"bank\"],\"description\":\"How it was paid; leave out if not kn"
               "own.\"},\"estimated\":{\"type\":\"boolean\",\"description\":\"True: the figure is an estimate.\"},\"par"
               "t\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":255,\"description\":\"0 the line; 1, 2: another pay"
               "ee or credit.\"},\"reason\":{\"type\":\"string\",\"description\":\"Why; stays for ever.\"},\"moved_from"
               "\":{\"type\":\"string\",\"description\":\"The night or month it was entered for by mistake.\"},\"moved_ev"
               "ent\":{\"type\":\"string\",\"description\":\"Line per person and event: the event there, like event.\"},\"take_b"
               "ack\":{\"type\":\"boolean\",\"description\":\"True: take the entry there away.\"},\"confirm\":{\"type\""
               ":\"boolean\",\"description\":\"True to write it; leave out to look first.\"},\"seen\":{\"type\":\"integ"
               "er\",\"description\":\"The number the look before gave.\"}},\"required\":[\"line\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "set_night_costs",
     .title = "Enter all costs of one night",
     .description = "Enters or corrects several cost lines of one night at once: 1 to 12 rows of line and amount (euro, V"
                    "AT included; 0.00 allowed), with optional event, vat, paid and estimated. A line named twice, a lin"
                    "e per month, or a line per person and event on a night with more than one fitting event is refused;"
                    " use set_cost for those. A row equal to what stands already writes nothing. Without vat, an existin"
                    "g entry or the night's single rate supplies it; otherwise vat is refused. reason applies to all row"
                    "s and stays for ever, also when refused: no names of people, nothing about health. Two steps: witho"
                    "ut confirm it writes nothing, shows what stands and what will (with event name and 8 digits for per"
                    "-event rows), and names seen; then call with confirm true, seen, and event digits on per-event rows"
                    ".",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"The night, YYYY-M"
               "M-DD.\"},\"costs\":{\"type\":\"array\",\"minItems\":1,\"maxItems\":12,\"items\":{\"type\":\"object\",\""
               "properties\":{\"line\":{\"type\":\"string\"},\"event\":{\"type\":\"string\"},\"amount\":{\"type\":\"num"
               "ber\"},\"vat\":{\"type\":\"number\",\"minimum\":0,\"maximum\":100},\"paid\":{\"type\":\"string\",\"en"
               "um\":[\"cash\",\"bank\"]},\"estimated\":{\"type\":\"boolean\"}},\"required\":[\"line\",\"amount\"],\"a"
               "dditionalProperties\":false},\"description\":\"The cost rows of the night, 1 to 12 distinct lines.\"},\""
               "reason\":{\"type\":\"string\",\"description\":\"Why, for all rows; stays for ever.\"},\"confirm\":{\"ty"
               "pe\":\"boolean\",\"description\":\"True to write them; leave out to look first.\"},\"seen\":{\"type\":\""
               "integer\",\"description\":\"The number the look before gave.\"}},\"required\":[\"date\",\"costs\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "fill_costs",
     .title = "Fill costs of a month",
     .description = "Enters or corrects 1 to 24 cost rows of a month: line, date (omit for monthly lines), and amount "
                    "(euro, VAT included; 0.00 ok) or number (times that day's rate or nearest rate). VAT and paid come "
                    "from that rate or existing entry, else VAT is 0 only if all rates say 0. Unchanged rows write "
                    "nothing. reason stays for ever, even if refused: no people names or health. Without confirm, "
                    "shows summary and seen; then pass confirm true and seen.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"description\":\"YYYY-MM.\"},"
               "\"rows\":{\"type\":\"array\",\"minItems\":1,\"maxItems\":24,\"items\":{\"type\":\"object\","
               "\"properties\":{\"line\":{\"type\":\"string\"},\"date\":{\"type\":\"string\"},\"amount\":{\"type\":"
               "\"number\"},\"number\":{\"type\":\"number\",\"minimum\":0}},\"required\":[\"line\"],"
               "\"additionalProperties\":false}},\"vat\":{\"type\":\"number\",\"minimum\":0,\"maximum\":100,"
               "\"description\":\"Percent inside the amount.\"},\"reason\":{\"type\":\"string\",\"description\":\"Why; stays for "
               "ever.\"},\"confirm\":{\"type\":\"boolean\",\"description\":\"True to write; omit to look first.\"},"
               "\"seen\":{\"type\":\"integer\",\"description\":\"Number from the look.\"}},\"required\":[\"month\","
               "\"rows\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "answer_cost_gap",
     .title = "Answer one missing cost gap",
     .description = "Answers one month gap with usual true or answers (1 to 8 rows: place 1 to 8, number or amount, "
                    "and optional vat 0 to 100 for that line; top-level vat fills rows without one; "
                    "place is 1 for line or bill). Crew: omitted places are 0 people; 0 in every place is fine too. "
                    "Night: place is the number of the line, omitted lines stay open; usual true fills lines that have one and leaves others open. "
                    "No longer a gap answers filled in already. reason stays for ever. Without confirm, shows summary "
                    "and seen; then pass confirm true and seen.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"description\":\"YYYY-MM.\"},"
               "\"gap\":{\"type\":\"string\",\"description\":\"Gap key (crew-02, line-3, bill-4, night-07).\"},"
               "\"usual\":{\"type\":\"boolean\"},"
               "\"answers\":{\"type\":\"array\",\"minItems\":1,\"maxItems\":8,\"items\":{\"type\":\"object\","
               "\"properties\":{\"place\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":48},"
               "\"number\":{\"type\":\"number\",\"minimum\":0},\"amount\":{\"type\":\"number\"},"
               "\"vat\":{\"type\":\"number\",\"minimum\":0,\"maximum\":100,\"description\":\"Percent inside the amount.\"}},"
               "\"required\":[\"place\"],\"additionalProperties\":false}},"
               "\"vat\":{\"type\":\"number\",\"minimum\":0,\"maximum\":100,\"description\":\"Percent inside the amount.\"},"
               "\"reason\":{\"type\":\"string\",\"description\":\"Why; stays for ever.\"},"
               "\"confirm\":{\"type\":\"boolean\",\"description\":\"True to write; omit to look first.\"},"
               "\"seen\":{\"type\":\"integer\",\"description\":\"Number from the look.\"}},"
               "\"required\":[\"month\",\"gap\"]}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "set_till_day",
     .title = "Mark a day as only the till or a night",
     .description = "Says whether a day with sales and no live event was only the till (income counts, no staff and no"
                    " costs are asked) or a night (its staff and costs are asked). Refused for a day with an event in "
                    "the calendar, without sales, or later than today. Two steps: without confirm it changes nothing, "
                    "says what will stand and names seen; then call again with confirm true and that seen. Refused whe"
                    "n something newer was stored meanwhile.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"The day, YYYY-MM-D"
               "D.\"},\"only_till\":{\"type\":\"boolean\",\"description\":\"True: only the till, not a night. False: "
               "a night.\"},\"confirm\":{\"type\":\"boolean\",\"description\":\"True to write it; leave out to look fir"
               "st.\"},\"seen\":{\"type\":\"integer\",\"description\":\"The number the look before gave.\"}},\"requir"
               "ed\":[\"date\",\"only_till\"]}",
     .annotations = DECLARE_IDEMPOTENT},
};

const declare_table money_table = {
    .tools = money_rows,
    .tool_count = MONEY_TOOLS,
};
