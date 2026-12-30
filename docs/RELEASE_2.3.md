# Visit Ledger 2.3

Prima release ufficiale scaricabile. Visit Ledger è il nome di presentazione del progetto personale APE: il comando `ape` e i nomi degli archivi restano compatibili e il pacchetto include anche `visit-ledger`.

## Pacchetti

- **Native**, senza bisogno di Python installato: Linux `x86_64` e `arm64`, macOS Intel e Apple Silicon, Windows `x86_64`.
- **Docker**, immagine offline salvata come archivio per Linux `x86_64` e `arm64`.
- Ogni file è elencato in `SHA256SUMS` per la verifica dell'integrità.

## Funzioni

- Motore di statistica in C17 con letture multiformato (CSV e JSON, più i formati tabellari gestiti in fase di importazione), normalizzate prima dell'aggregazione.
- `timeline`: andamento mensile di visite, spesa totale e media e voto medio; mesi in ordine cronologico, filtri applicati prima dell'aggregazione.
- `duplicates`: individua osservazioni identiche nei sei campi dopo la normalizzazione e ne conta le occorrenze, senza eliminare dati. Il report serve a una revisione umana: osservazioni identiche possono essere legittime.
- Motore Windows nativo e pacchetto portabile.
- Origine e limiti del progetto esplicitati; sorgenti dimostrativi separati dai dati personali.

## 2.3.1

Solo documentazione: la 2.3.0 conteneva un README che negava l'esistenza di una release.

## Note

Non è un sistema di recensioni pubbliche né una piattaforma aziendale multiutente. I voti sono osservazioni soggettive e le statistiche descrivono soltanto il campione caricato. L'integrità dei pacchetti si verifica con `SHA256SUMS`; i sorgenti restano compilabili con `make`.
