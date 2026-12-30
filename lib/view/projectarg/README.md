# The argument `project`

Reads the argument `project` of a tool: the name of a project (as in the list of projects, in any case that `project_named` takes) or its number.
Left out, it is project 1. A name or a number that the book does not hold fails with the list of the projects that there are. While the book is
still empty, as in a log of before the projects, each number from 1 to 999 passes and no name does.
A closed project is found by its number only: its name may be taken by another project later. Asked for by its name it fails with "the project
Kettle (2) is closed; only its number names it now", and the list of the projects marks it, `Kettle (2, closed)`.
The numbers of the tools that hold and open a project stand here too: the table of tools and the module that answers them are in two subsystems.
