# lib/drv/pageserve/target: the query of a look, read

`pageserve_target_read` turns the text behind the `?` of `/look` into a `pageserve_target` or refuses it. It is pure: text in, values out,
no server, no clock. The names, their ranges and what an unknown name does are in the README of `lib/drv/pageserve`.
Whether an address is a page of this server is not known here; `pageserve_query_read` in `lib/drv/pageserve` asks that afterwards for `at` and `from`.
The tests are `pageserve_target_test` and `pageserve_target_fuzz` of `lib/drv/pageserve`; they read through the server's own function.
