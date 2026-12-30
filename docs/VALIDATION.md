# Prove eseguite

I risultati aggiornati sono nei [controlli automatici](https://github.com/AresBortolussi/visit-ledger-public/actions) di ogni commit.

## Che cosa viene provato

- **Calcoli:** spesa, medie, mediane, classifiche, filtri, mesi, confronti fra periodi, dataset vuoti e 3000 locali distinti.
- **Dati in ingresso:** CSV con virgola e punto e virgola, TSV, TXT UTF-16, JSON e NDJSON, XML, YAML, XLSX, XLSM, XLS e ODS. File malformati, numeri non finiti e caratteri di controllo vengono rifiutati.
- **Scritture:** aggiunta atomica, blocco fra processi, sorgente mai sostituita da un report, nessun risultato parziale dopo un errore, file temporanei eliminati.
- **Sicurezza:** formule neutralizzate nei report CSV, percorsi e testi mai interpretati dalla shell.
- **Lettore C:** legge CSV, TSV e JSON senza avviare Python e rifiuta i formati che non conosce.
- **Pacchetti:** estratti in un'altra cartella ed eseguiti senza Python né compilatore, su Linux x86_64 e arm64, macOS Intel e Apple Silicon e Windows x86_64. L'immagine Docker è provata sulle due architetture Linux.

## Come ripeterle

```bash
make test
make sanitize
```

`make sanitize` usa AddressSanitizer e UndefinedBehaviorSanitizer. Dove il rilevamento delle perdite di memoria non è disponibile, usare `ASAN_OPTIONS=detect_leaks=0 make sanitize`.

## Che cosa non è stato provato

- Interruzione della corrente durante una scrittura.
- Un dataset reale da un milione di visite.
