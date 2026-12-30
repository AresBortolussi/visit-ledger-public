# Com'è fatto

I conti li fa tutti il programma in C. Python, quando serve, legge il file e lo trasforma in un CSV con sei colonne; il C lo ricontrolla da capo e va avanti da solo.

**Lettura** (`src/data.c`, `src/visitio*.c`). Il CSV può contenere virgolette, virgole nei nomi e righe che finiscono in CRLF. Un nome con un a capo o un carattere di controllo viene rifiutato. Le colonne devono essere quelle attese: se il file cambia forma, meglio un errore che un risultato sbagliato.

**Calcoli** (`src/main.c` e la libreria di analisi). Le visite vengono ordinate per locale e poi percorse una volta sola, quindi il tempo cresce poco più che in proporzione al numero di righe. I soldi sono interi in centesimi, per non perdere pezzi con gli arrotondamenti. La varianza usa il metodo di Welford.

**Scrittura.** `add` blocca il file, lo rilegge, scrive la versione nuova accanto e solo alla fine la mette al posto della vecchia. Così non resta mai un file a metà. Il file `.lock` rimane lì apposta: cancellarlo aprirebbe una finestra in cui due programmi potrebbero scrivere insieme. Restano due limiti: se va via la corrente in quell'istante, su alcuni dischi l'ultima modifica può andare persa; e un altro programma che scrive ignorando il blocco non viene fermato.

**Report.** Non possono sostituire il file delle visite. Nei CSV, un nome che inizia come una formula riceve un apostrofo davanti, altrimenti il foglio di calcolo lo eseguirebbe. Per questo un report non va riusato come diario.

**Windows, Linux e macOS.** Le differenze stanno in `src/platform_windows.c` e `src/platform_posix.c`.
