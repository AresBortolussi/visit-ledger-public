# Formati dei dati — nessun calcolo Python

Il contratto del motore C resta una tabella di visite con sei colonne. L’adattatore Python legge e normalizza i tipi; produce soltanto CSV UTF-8. Il motore C valida nuovamente i record e svolge tutta l’elaborazione.

| Formato | Lettura |
|---|---|
| `.csv` | Delimitatore riconosciuto fra virgola, punto e virgola, tab e barra verticale; quoting CSV |
| `.tsv` | Campi separati da tab |
| `.txt` | Tabella delimitata con intestazione; non testo libero o tabella a larghezza fissa |
| `.json` | Array di oggetti, oppure oggetto con array `visits`, `records` o `data` |
| `.jsonl`, `.ndjson` | Un oggetto JSON per riga |
| `.xlsx`, `.xlsm` | Primo foglio visibile, formule rifiutate; macro mai eseguite |
| `.xls` | Primo foglio; valori già memorizzati nel file, nessuna esecuzione di formule |
| `.ods` | Primo foglio; formule rifiutate, ripetizioni di righe/colonne limitate |
| `.xml` | Radice contenente record con attributi oppure figli corrispondenti alle sei colonne; nessun DTD/entità |
| `.yaml`, `.yml` | Come JSON; parsing sicuro e alias rifiutati |

Per estensioni non riconosciute si ispezionano firma del workbook e contenuto (JSON/XML/tabella). `--type` permette di forzare un formato senza cambiare il nome del file. File ZIP generici, `.xlsb`, PDF e Word non sono tabelle supportate. Il programma li segnala senza inventare estrazioni.

| Colonna canonica | Alias riconosciuti |
|---|---|
| `restaurant` | restaurant, location, locale, ristorante, venue |
| `date` | date, data, giorno, data_visita |
| `time` | time, ora, orario |
| `name` | name, nome, cliente, persona, nominativo |
| `cost` | cost, price, prezzo, costo, importo, spesa |
| `vote` | vote, voto, rating, valutazione, punteggio |

L’ordine delle colonne è libero in importazione; non servono domande di mappatura. I nomi sono confrontati senza distinzione fra maiuscole e minuscole. Colonne mancanti, aggiuntive o ambigue sono segnalate: non vengono scartate o inventate informazioni. Le righe completamente vuote delle tabelle sono ignorate. Se la struttura non corrisponde al contratto, il messaggio indica cosa correggere nel file.

Date ISO o giorno-mese-anno, orari `HH:MM`; celle Excel data/ora sono convertite nei relativi tipi. I costi richiedono massimo due decimali e accettano virgola decimale, prefissi/suffissi EUR/€ e le forme complete `1.234,50`/`1,234.50`. Un singolo separatore con tre cifre è ambiguo per un importo e viene rifiutato, non interpretato arbitrariamente. Voti tra 0 e 5, inclusi decimali. Nessun arrotondamento silenzioso dei costi, nessuna correzione di un voto fuori scala.

Testi UTF-8, UTF-16 con BOM o Windows-1252 (fallback dichiarato su stderr). Nomi limitati a 512 byte UTF-8 e privi di caratteri di controllo. Input fino a 64 MB per gli adattatori, workbook espanso fino a 128 MB, massimo un milione di visite. Le formule XLS sono lette come valori cached dal lettore legacy: per dati aggiornati occorre ricalcolare/esportare i valori nel proprio foglio prima dell’importazione.
