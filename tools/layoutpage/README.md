# tools/layoutpage

Tries `lib/view/panels` with six invented panels, before an application uses it.

    layoutpage < ACTIONS > PAGE

It writes the page to standard output as A2UI lines, then reads one line at a time from standard input. An action `layout.change` is applied
with `lib/view/layouthistory`, and the answer is the difference. It opens no socket and stores nothing. It ends with the input; exit code 1
means that the page could not be drawn or written.

| Line | Answer |
|---|---|
| a change | the lines that differ |
| a change that is refused, such as one with an old `base` or an unknown panel | layout and revision again, so a moved panel goes back; a word on standard error |
| anything else | nothing; a word on standard error |

## With a renderer window

The program speaks the lines of the renderer in both directions, so connect two pipes: what the renderer sends goes to standard input, what
the program writes goes to the renderer.

    mkfifo actions
    layoutpage < actions | RENDERER > actions

`RENDERER` is a program that reads A2UI lines from standard input and writes actions to standard output. It must have the packages `dock`
(`io.github.simplesoftwareorg.jui.dock.v1`) and `overlay`. **Not tested by hand:** the `dock` package did not exist when this was written.

`tests/session_client.txt` is a session, `tests/session_server.txt` its answers, byte for byte.
