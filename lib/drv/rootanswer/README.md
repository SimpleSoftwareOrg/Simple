# rootanswer: what a program says about its application file

The text of the file `application` in the data directory, read and written:

```
application 1
running <digest that is kept: the way back, or none>
served <digest that served last and is not kept yet, or none>
number <the last order>
tries <how often the program ended badly with it, the running try not counted>
ends <how often it ended badly with the one that serves, this life not counted>
begun <offset> <group> <checksum of the last group before an exchange that is not settled> <digest of the new application> | none
place <offset> <group> <checksum of the last group before the last exchange that settled> <digest of the application that began there> | none
state none | trying | serving | kept | refused | waits
skipped <records of a newer application that the serving one skips>
said <one sentence, or nothing>
```

`place` is written when an exchange settles and stays, whatever the state is and over starts, until the next one settles. It is `none` when there was no exchange, and when an
application came to serve without one (a start took the ordered one because the one before could not start). An event file that is cut to `offset` bytes while the program is down
is the file that the application before had written, to the byte.

`waits` means that the ordered application is not taken while the program runs, because it would have to read the stored records again with every request held,
a kept answer is missing, an application file before is still in use, the list of mapped memory ranges is close to its limit, or a transient disk, outside, sign-in,
or file-loading error failed three times (retried after 10 s and 60 s). The sentence says which. The next start of the program takes it; a newer order replaces it.

`rootplan` decides what stands in it (see there). A text that is not whole is no answer, and the program does not start with it.

`examples.txt` holds orders and answers that are read and some that are refused, for every program that writes the one or reads the other. A line
`== <order or answer> <good or bad> <name>` begins an example, all lines up to the next one are its text. The tests here and in `rootload` read it.
