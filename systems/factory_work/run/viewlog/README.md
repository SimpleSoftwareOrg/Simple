# viewlog

Writes the lines of a text a client has not seen yet as `juiAppendLog` messages for the run screen's `LogView`. It is pure: no I/O, no
allocation. `run.screen` uses it for the log of a run and for a part of a patch.

A `viewlog_text` is some whole lines with the number of the first one and of the one after the last, and a `key` that says whose lines they
are. A client's `viewlog_cursor` holds the key and how far that client is. `viewlog_append` writes one message of at most 60,000 bytes and never
more than the room the caller gives; the caller asks again until it says `VIEWLOG_SAID_NONE`. Another key than the cursor's starts at the
first line and sends `"clear": true` when the client has shown lines. `viewlog_forget` starts a client anew.

A line that begins with "step done (" is left out: the log of the image counts tokens there after every step, and the run's card has the sum.
The stored log and the answer of `factory_log` keep it.

A line longer than 100 bytes goes out as several, cut between letters, because a `LogView` does not wrap. `../hide` judges the
whole line before it is cut. A `plain` text goes out as it is: it is cut already, and nothing of a patch is hidden.

`tests/viewlog_test.c` tries every room from one byte to a whole message; `../run_screen/tests/run_append_test.c` tests the same through the
view of the module.
