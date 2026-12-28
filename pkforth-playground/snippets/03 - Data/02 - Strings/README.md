# Strings

`S" ..."` leaves the address and the length of a text, which is what `TYPE`, `SEARCH` and `COMPARE` take. Nothing marks the end of a string in memory, so a part of a string is a string too: `/STRING` cuts its start without copying anything.
