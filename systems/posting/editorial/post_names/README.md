# post_names

Pure helper: what an answer calls a post. Callers: `posting_facts` (the end of every row) and `posting_setup` (the posts a changed setting
does not hold back).

| Function | Purpose |
|---|---|
| `post_names_title` | The name of the post's event; `(no name)`, `(event removed)`, `(written by a person)` or `(event not known)` when there is none. |
| `post_names_put_title` | Writes that name. |
| `post_names_channel` | The name of the channel, empty when it has none. |
| `post_names_list_open`, `_add`, `_end` | A text with up to 10 posts under one leading sentence, each with `action=withdraw post_id=...`, its channel and its title; then how many more there are. Without a post only the text itself. |

It holds no state. The texts point into the tables that were handed over.
