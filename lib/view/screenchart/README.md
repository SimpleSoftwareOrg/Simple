# `screenchart`: a chart of a screen, as parts and lists for JUI

A pure module. A document names a chart (`lib/view/screendoc/chart`); this module writes what the renderer gets.

- `screenchart_parts(page, json, text)` writes the parts of one BarChart, PieChart or Series in the block `key`; false: the part is none of them.
- `screenchart_row(page, row, out)` puts the lists of every chart of the source into the row that ends `out->json`, and counts what is spoken and drawn.
- `told`: no chart is drawn, every number stands as text. For a page that cannot draw charts or does not know the marks for "not known".

What holds:

- **Not known is not 0.** Every point keeps its place and its label. Beside each list of values stands a list of marks (`_u__` and the Series, `_unknown` for a
  pie) with 1 where the number is not known: missing, or its fact `known` says no. The renderer draws no value there, and the text under the chart names the
  first 6 such points. An engine that does not know the marks must ask for `told`, or it would draw a 0.
- **A closed column leaves without a trace.** `classes_left_out` are the classes of columns this person may not see. A Series with such a column is in no
  part, list or text, and the others stay. When no Series is left, or the names of the points are closed, nothing of the chart is there.
- **Every number is also text.** The whole chart is one sentence for a screen reader: title, points, numbers with their unit.
- **One function writes the numbers**, `face_words_decimal`, the same as on the rest of the page. Money stays in cents and is never a fraction of ours.
- **What cannot be drawn is text**: a chart with nothing known, a pie with a loss or with the sum 0, and numbers of more than 30 bits. A number above 10^15 is
  "too large". More than 31 points, or 8 parts of a pie, are not drawn and a sentence says so.
- Days that lie within one week are named `Thu`, others `24 Dec`, with the year when it is not the one of `today`. A name of more than 24 bytes is cut.
