# factory_work/run/said_page: what the agent says, in rows

Writes one part of the page "the agent says" (#302), for the screen and for `factory_said`. Pure. In this order:

1. The checks the agent claims in its report, as the pull request will list them, "not verified". They are shown whole, because they become public;
   a row under a check says when it looks like a key or a path of this machine.
2. Its last message, or why there is none: none left, hidden because it holds the model key, or not known because the end is missing.
3. The commands, the last first, with exit code and time, each "according to the agent's output": the factory did not see them run. When the
   output was too long the counts say "at least".

Messages and commands have stars like the log. Rows with `#` are worded by the factory, rows with a space are the agent's.
Without stored words the page says that the output is being read (`reading`) or that it was not read; it never makes up a message.
