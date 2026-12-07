# Architettura APE 2

Il motore è C17 con API POSIX per lock e sostituzione atomica. Python converte i formati esterni nello schema canonico, senza assumere responsabilità di analisi. Bash localizza la cartella del progetto, compila solo se necessario e inoltra gli argomenti senza concatenarli in comandi shell.

`src/data.c` gestisce parser CSV, UTF-8, date, importi e memoria. Il parser supporta virgolette, virgole nei nomi, escape delle virgolette e CRLF. I campi testuali applicativi rifiutano controlli e ritorni a capo, anche se il parser sa riconoscere un record CSV quotato multilinea. Il motore richiede intestazione canonica esatta, così i cambi di schema non vengono interpretati in silenzio.

`src/main.c` gestisce CLI, filtri, aggregazioni e report. Le visite filtrate sono ordinate per ristorante con `qsort`, poi aggregate in una scansione. Le mediane richiedono l’ordinamento dei voti del gruppo; la varianza usa Welford. Complessità complessiva O(N log N), memoria O(N), senza scansione quadratica per ogni locale. Gli importi sono int64 in centesimi, con limiti che impediscono overflow anche sul totale massimo ammesso.

Il comando add acquisisce un lock POSIX sul file laterale `.lock`, legge e valida il dataset, scrive una nuova versione temporanea, esegue flush/fsync e rename. Il lock rimane associato al percorso e non viene eliminato alla fine, per evitare gare sulla creazione di un nuovo inode di lock. La sostituzione evita file parziali; non garantisce durabilità del rename dopo un guasto elettrico su ogni filesystem e non supporta scrittori esterni non cooperanti. Non usare su percorsi modificati da soggetti non fidati.

Il report su file usa sostituzione atomica e non può sovrascrivere il dataset sorgente. JSON esegue escaping dei controlli e delle virgolette. CSV di report neutralizza formule dei fogli di calcolo; non va usato come archivio canonico per nomi che iniziano con quei caratteri, perché la neutralizzazione aggiunge un apostrofo.

L’importatore Python valida tutte le righe prima di rendere disponibile il risultato. Scrive in un temporaneo con gli stessi vincoli del C. La creazione senza `--replace` usa hard link atomico e fallisce se esiste già un output. Il formato XLSX è opzionale e legge il primo foglio, rifiutando formule; gli altri formati usano solo la libreria standard.
