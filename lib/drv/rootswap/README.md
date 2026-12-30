# rootswap: exchanges the application of a running program

`rootswap_main(config, port, words)` serves like `root_main`, and asks its port once a turn for another application (`look`). The two roots stand beside each
other in two memories; listener, data directory and lock are handed over.

| Step | What happens | If it fails |
|---|---|---|
| looking | the port seats the next application, a part a turn; then wiring, outlets, settings, all that can be judged without an exchange | refused, the old one never stopped |
| folding | the new one folds the event file beside the old one, at most `ROOTSWAP_FOLD_COST` a turn; `trying` is told before the next step | refused |
| draining | no driver takes work; what was accepted is finished within 1 s, else everybody is served again and the next try comes 5 s later, for 10 minutes | refused |
| the exchange | the last piece of the file, the old host closes, the new one opens on the fold, its drivers start | the old one opens the file again |
| opening | the tool table is accepted, at most 5 s | the old one opens the file again |

Then the requests go on: a connection whose request was not taken yet keeps its bytes and is served by the new application, new ones waited in the queue of the listener.
From the first request on there is no way back but another order. `wants_back` ends a try at any step before.

An application with more than one listener is refused so far.
