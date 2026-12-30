# `screenchart`: a chart of a screen, as parts and lists for JUI

A pure module. A document names a chart (`lib/view/screendoc/chart`); this module writes what the renderer gets.

- `screenchart_parts(page, json, text)` writes the parts of one BarChart, PieChart or Series in the block `key`; false: the part is none of them.
- `screenchart_row(page, row, out)` puts the lists of every chart of the source into the row that ends `out->json`, and counts what is spoken and drawn.
- `told`: no chart is drawn, every number stands as text. For a page that has no chart part.

What holds:

- **Not known is not 0.** The renderer has no number for it and would say 0 in its hint. So a point with a number that is not known is left out of the
  drawing and named under the chart, with the words the document has for it. A real 0 keeps its place on the axis.
- **Every number is also text.** The whole chart is one sentence for a screen reader: title, points, numbers with their unit.
- **One function writes the numbers**, `face_words_decimal`, the same as on the rest of the page. Money stays in cents and is never a fraction of ours.
- **What cannot be drawn is text**: a pie with a loss, with a number not known or with the sum 0, and numbers of more than 30 bits. More than 31 points, or 8 parts
  of a pie, are not drawn and a sentence says so.
- Up to 7 days are named `Thu`, more of them `24 Dec`.
