# Visit Ledger

Un diario dei pranzi fuori che risponde a domande pratiche: dove si mangia meglio, quanto si spende, da quanto manca un locale. Legge fogli Excel, CSV, JSON e altri formati sul proprio computer, senza rete e senza account.

Il motore è in **C17**: lettura di CSV e JSON, filtri, statistiche e scritture atomiche. Un adattatore Python, già incluso nei pacchetti, legge gli altri formati.

```text
$ ape rank --input examples/visits.csv --sort median
Caffè, Centrale | visits=1 | spent=EUR 5.20 | mean cost=EUR 5.20 | vote=5.000 | median=5.000 | ...
Osteria Verde | visits=2 | spent=EUR 55.50 | mean cost=EUR 27.75 | vote=4.000 | median=4.000 | ...
Trattoria Blu | visits=1 | spent=EUR 18.00 | mean cost=EUR 18.00 | vote=4.000 | median=4.000 | ...
```

## Scarica

Dall'[ultima release](https://github.com/AresBortolussi/visit-ledger-public/releases/latest), senza installare Python:

| Sistema | File |
|---|---|
| **Windows** 10 (1903 o successivo) e 11, x86_64 | `ape-VERSIONE-windows-x86_64.zip` |
| **macOS** Intel (`x86_64`) e Apple Silicon (`arm64`) | `ape-VERSIONE-macos-ARCHITETTURA.tar.gz` |
| **Linux** x86_64 e arm64, glibc 2.35 o successiva | `ape-VERSIONE-linux-ARCHITETTURA.tar.gz` |
| **Docker** su Linux x86_64 e arm64 | `ape-docker-VERSIONE-linux-ARCHITETTURA.tar.gz` |

Estrarre l'archivio e lanciare `./ape`, su Windows `ape.exe` o doppio clic su `APE.cmd`. Senza argomenti il programma chiede il file da leggere. Su Linux e macOS `bash install.sh` lo installa nella cartella personale. I pacchetti macOS e Windows non sono firmati, quindi al primo avvio il sistema può chiedere conferma. `SHA256SUMS` permette di controllare i file scaricati.

Guide: [installazione e Docker](docs/DISTRIBUTION.md) · [formati e colonne](docs/DATA_FORMATS.md) · [funzionalità verificate e limiti](docs/INTEGRATION_STATUS.md).

## Comandi

| Comando | Risultato |
|---|---|
| `validate` | Controlla tutto il file e conta le visite |
| `list` | Visite filtrate per locale e date |
| `stats` | Spesa, voti, mediana, deviazione standard e ultima visita per locale |
| `rank` | Classifica per voto, mediana, costo, visite, coerenza dei voti o ultima visita |
| `choose` | Suggerisce un locale: qualità, budget o riscoperta |
| `compare` | Confronta due periodi, anche a parità di locali |
| `timeline` | Andamento mensile di visite, spesa e voto medio |
| `duplicates` | Righe identiche, senza cancellarle |
| `add` | Aggiunge una visita a un CSV canonico |

```bash
./ape stats --input visite.xlsx
./ape list --input visite.txt --type txt --from 2026-10-01 --to 2026-10-31
./ape timeline --input visite.xlsx --format json
./ape add --input visite.csv --restaurant 'Osteria Verde' \
  --date 2026-10-25 --time 20:30 --name Ada --cost 27.50 --vote 4.5
```

`--type` sceglie il formato di ingresso, `--format text|json|csv` quello del report. `--output FILE` salva il report e non può sovrascrivere la sorgente. Filtri: `--restaurant`, `--author`, `--from`, `--to`, `--min-count`. Le date sono inclusive e i nomi distinguono maiuscole e minuscole. Il programma esce con 0 se riesce e con 2 in caso di errore.

### Scegliere dove andare

```bash
./ape choose --input visite.csv --profile quality --max-cost 25 --format json
./ape choose --input visite.csv --author Ada --profile rediscover
```

`choose` usa le visite già registrate. `quality` ordina per mediana,
`budget` per spesa media e `rediscover` per ultima visita più lontana.
`--max-cost` è il limite sul **costo medio registrato** per locale. Il costo
della prossima visita può essere diverso. L'autore e il campione minimo si
impostano come per `rank`. Distanza e attesa non entrano in questi profili,
perché non sono campi del diario corrente.

### Confrontare due periodi

```bash
./ape compare --input visite.csv \
  --baseline-from 2026-01-01 --baseline-to 2026-01-31 \
  --from 2026-02-01 --to 2026-02-28 --min-count 2 --format json
```

Il report mostra prima tutte le visite e poi soltanto quelle nei locali con
almeno il numero di visite richiesto in **entrambi** i periodi. In questo modo
puoi vedere quando uno spostamento della media coincide con un cambio dei
locali frequentati. I periodi sono inclusivi, in ordine e senza sovrapposizioni.
I locali vengono abbinati per nome esatto. Le medie sono ponderate per visita.
Il report conta separatamente i locali presenti in un solo periodo e quelli
con un campione troppo piccolo. Quando il campione è vuoto, le medie JSON sono
`null`. L'analisi non modifica il diario e non include i nomi dei partecipanti.

### Classifiche e distribuzione dei voti

```bash
./ape rank --input visite.csv --author Ada --min-count 3 --sort median
./ape rank --input visite.csv --sort monthly-stability --format json
```

`--author` filtra il campo `name` per corrispondenza esatta. Puoi ordinare per
media, mediana, costo medio, numero di visite, coerenza dei singoli voti
(`consistency`) e stabilità delle medie mensili (`monthly-stability`).
La varianza mensile assegna lo stesso peso a ciascun mese osservato. Per
calcolarla servono almeno due mesi. Per la classifica di coerenza servono
almeno due voti, altrimenti il locale segue quelli con dati sufficienti.
La moda è disponibile se un voto ricorre più degli altri almeno due volte.
La varianza e la moda sono nel report JSON. Il CSV conserva le colonne
già usate dai flussi esistenti. La libreria statica C `libapeanalysis.a`
contiene i calcoli e può essere riutilizzata da interfacce diverse.

## Formati

Excel XLSX/XLSM/XLS, CSV, TSV, TXT delimitato, JSON, JSONL/NDJSON, ODS, XML tabellare e YAML. Riconoscimento automatico oppure `--type`. TXT non significa testo libero: occorre una tabella con intestazione. Word/PDF/XLSB non vengono convertiti automaticamente.

Schema richiesto: `restaurant,date,time,name,cost,vote`. Alias italiani documentati e vecchi `location`/`price` sono riconosciuti in qualsiasi ordine. Colonne mancanti, aggiuntive o ambigue producono un errore esplicito. Prezzi con massimo due decimali, voti 0–5, date e orari validi. Formule XLSX/ODS rifiutate; macro mai eseguite.

## Docker: monta la cartella corrente

```bash
docker load -i ape-docker-VERSIONE-linux-x86_64.tar.gz
cd /percorso/assoluto/dati
/percorso/del/pacchetto/ape-docker.sh
```

Su Apple Silicon scegliere l’archivio arm64. Il launcher monta la cartella corrente **nello stesso percorso assoluto** nel container: si può incollare il path host senza tradurlo in `/data`. Lavora con UID/GID dell’utente, senza rete e senza lasciare container. Gestisce spazi, virgole e virgolette nei percorsi. Per file esterni alla cartella montata rilanciare dalla cartella genitore appropriata.

## Compilazione dai sorgenti

```bash
python3 -m venv .venv
.venv/bin/pip install --require-hashes -r requirements-test.txt
make
.venv/bin/python -m unittest discover -s tests -v
APE_PYTHON="$PWD/.venv/bin/python" bash scripts/ape.sh
APE_BUILD_PYTHON="$PWD/.venv/bin/python" bash packaging/build.sh
```

Il solo motore richiede un compilatore C17 e make su Linux/macOS, MinGW-w64 e `mingw32-make` su Windows. Le parti che dipendono dal sistema sono in `src/platform_posix.c` e `src/platform_windows.c`. Le dipendenze sono fissate con hash in `requirements-import.txt`, `requirements-build.txt` e `requirements-test.txt`. I pacchetti portabili non richiedono questi strumenti. Nessun launcher installa dipendenze automaticamente.

## Finestra grafica e console

Sono facoltative e si compilano dai sorgenti, su Linux e macOS.

La finestra grafica si compila a parte con raylib e pkg-config. CLI, report,
import ed export restano disponibili con il solo `make`.

```bash
make gui
./build/ape chart --input visite.csv --sort longest-ago
```

Puoi anche invocare direttamente `build/ape-gui`. Clicca un locale per
vedere la distribuzione e usa **Da quanto manca** o **R** per tornare
all’ordine cronologico. Con **Tab** cambi criterio. Lo snapshot PNG
si salva con `--snapshot percorso-nuovo.png`. La finestra e la CLI
usano la stessa libreria di analisi. Il font grafico Space Grotesk è
in `assets/gui` con la relativa licenza OFL.

La console interattiva facoltativa usa **Notcurses Core** (configurabile senza
backend multimediale). Dopo averlo installato e reso visibile da pkg-config:

```bash
make tui
./build/ape tui --input visite.csv --author Ada
```

Usa **1–3** per rispondere alla domanda iniziale, **+/-** per il budget,
**B** per rimuoverlo, le frecce per il locale e **Q** per uscire. In
automazione usa `choose` senza terminale o librerie grafiche.

## Limiti

- Fino a un milione di visite, in memoria. Gli adattatori leggono file fino a 64 MB. Nomi fino a 512 byte, campi CSV fino a 4095 byte.
- Un solo utente alla volta su un filesystem locale. Non è un servizio.
- I voti sono soggettivi e le statistiche descrivono solo il campione caricato. La timeline non riempie i mesi vuoti e non corregge l'inflazione.
- `duplicates` confronta sei campi e non decide se una riga ripetuta sia un errore.
- I report CSV neutralizzano le formule; il file delle visite conserva i valori originali.

Le prove eseguite sono in [docs/VALIDATION.md](docs/VALIDATION.md). La [mappa delle cartelle](DIRECTORY_MAP.md) spiega dove si trova il codice.

## Origine del nome

Il progetto è nato durante i pranzi con alcune persone del gruppo APE dell'INFN, senza appartenenza al gruppo né affiliazione al progetto di ricerca. Il comando `ape` ha conservato quel nome; nei pacchetti c'è anche `visit-ledger`.
