# money.costs_words

The finished words about the costs, for the tools and for the view: a line by its name, amounts, days, the name of a change and
the answer of `list_costs`. Pure functions over the state `money.costs` and the calendar; they read no clock and write only into
the buffer they are given. The list keeps within 4,096 bytes; a longer one says with which `offset` to go on. With a line it lists every stored
fact of that line that still speaks.
