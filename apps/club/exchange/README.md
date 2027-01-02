# exchange: the real club exchanged for another one

The exchange of the application in the running program (`lib/drv/rootswap`) with the modules of the real club and made-up events. `before` is the
club without its ninth system and with one press rule less: the application that serves before the real one, or after the way back.

| Question | Answer |
|---|---|
| Does a module's state after an exchange differ from the state after a plain start of the same application on the same file? | no, byte for byte, both ways, and the event file is the same: `exchange_states_test` |
| Whose press rules stand after it? | those of the application that serves now, also after the way back: `exchange_states_test` |
| The new application words every tool differently, has rows more at the end, or retires a row in its place; and the way back from each? | the same as after a start: `exchange_tools_test` |
| Do clocks and the daily work run twice or not at all? | as after a start: their states are among those compared, and the first turn of a new driver clock is the same one |

`states_file` keeps the file at the moment of the switch, so that the start and the exchange read the same bytes at the same time of the day, with
the same random numbers. `states_kit` holds both applications as the program does (`club_rooms`) and walks all instances. `states_tools`
changes the tool table of `before` for one test.

What the running program does with requests, pages, the sign-in and calls to outside is not tested here: this folder has no sockets.
