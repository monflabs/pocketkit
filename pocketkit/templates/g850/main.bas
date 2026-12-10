' {{NAME}}: asks for a number and prints its square. Test: pocket test {{FILE}}
' Lines starting with ' are pocket's, never sent to the machine. The ones below are the test:
' what is typed at INPUT (12, then RETURN), then what the screen must show. Rows 0 and 1 hold
' RUN MODE and the RUN that pocket test types. PRINT N*N puts the number at the right of the row
' (from column 20 here), and a whole number keeps its point: 144.
' @type 12
' @expect text 2 "N? 12"
' @expect text 3 20 "144."
10 INPUT "N? ";N
20 PRINT N*N
30 END
