' SIEVE: the primes below 1000, by the sieve of Eratosthenes: a table of flags, where each prime
' crosses out its multiples from its square on. Prints how many primes there are and the largest.
' It takes about 30 s on the machine, so it says what it is doing meanwhile (row 4), then clears the
' screen for the result. examples/forth/sieve.fs, sieve-f.fs and sieve-b.fs are the same program in
' Forth, with integers, floats and BASIC's own numbers, to compare.
' An array index goes up to 255 at most, so the 1000 flags are in 10 rows of 100: F(N/100, N MOD 100).
' @expect text 0 "168 PRIMES BELOW 1000"
' @expect text 1 "THE LARGEST: 997"
10 CLS:N=1000:DIM F(9,99)
15 PRINT "SIEVE OF ERATOSTHENES":PRINT "PRIMES BELOW ";STR$ N:PRINT "PLEASE WAIT..."
20 FOR I=2 TO SQR N
30 R=INT (I/100):IF F(R,I-R*100) THEN 50
35 LOCATE 0,4:PRINT "MULTIPLES OF ";STR$ I;"  ";
40 FOR J=I*I TO N-1 STEP I:R=INT (J/100):F(R,J-R*100)=1:NEXT J
50 NEXT I
55 LOCATE 0,4:PRINT "COUNTING THEM...  ";
60 C=0
70 FOR I=2 TO N-1
80 R=INT (I/100):IF F(R,I-R*100)=0 THEN C=C+1:P=I
90 NEXT I
100 CLS:PRINT STR$ C;" PRIMES BELOW ";STR$ N
110 PRINT "THE LARGEST: ";STR$ P
120 END
