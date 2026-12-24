# lib/mod/consentbook/consentgiven: `consentbook.given`

Holds the settings of the application for [consentbook](../README.md): the switch of each class, the legal check, the digest of the texts in force and the number of
people. One selector, `consentbook.settings` (`consentbook_settings`, 120 bytes), filled from the `initial` of the instance. No event reaches it.

It is a module of its own because `initial` covers the whole state of an instance: together with the book, each program would carry 7 MB of
zeros. The tests of `consentbook.keep` one folder up run with it.
