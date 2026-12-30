# `figures`: what the page "System" shows, taken from what the program holds

`clubd_figures_take(held, ask)` fills `system_card_facts` from the sums of the request times, the book of the alarms, the status of the other services and
the count of the tables. It keeps nothing but the bytes of the titles, and `held` belongs to the caller.

- **Counted** is what people and Claude ask for: calls, pages, presses, pictures, media, hooks. Files of the page and measurements are not, and neither is the page
  "System" itself (`own_page`), so that looking at the figures does not change them. What open pages ask by
  themselves is counted in `by_itself`, and what of it failed in `by_itself_failed`: when that fails for everybody, no page can be used.
- The day the recording began is not whole, and says so.
- A service is late when it was silent for three times as long as it usually is outside the opening hours: till 45 minutes, website 30, card payments 90, sign-in 180.
- The shares are whole percents and are 100 together.
