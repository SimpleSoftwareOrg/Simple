# rootanswer: what a program says about its application file

The text of the file `application` in the data directory, read and written:

```
application 1
running <digest that is kept: the way back, or none>
served <digest that served last and is not kept yet, or none>
number <the last order>
tries <how often the program ended badly with it, the running try not counted>
begun <offset> <group> <checksum of the last group before an exchange that is not settled> <digest of the new application> | none
state none | trying | serving | kept | refused
skipped <records of a newer application that the serving one skips>
said <one sentence, or nothing>
```

`rootload` decides what stands in it (see there). A text that is not whole is no answer, and `rootload` does not start with it.

`examples.txt` holds orders and answers that are read and some that are refused, for every program that writes the one or reads the other. A line
`== <order or answer> <good or bad> <name>` begins an example, all lines up to the next one are its text. The tests here and in `rootload` read it.
