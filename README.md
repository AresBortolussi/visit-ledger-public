# Visit Ledger — Restaurant Visit Analytics

Copia pubblica di Visit Ledger con codice, prove ed esempi sintetici.

Strumento locale per registrare visite, controllare la qualità dei dati e confrontare spesa e valutazioni dei ristoranti. Motore **C17** per CLI, filtri, statistiche, classifiche e scritture; **I lettori C gestiscono delimitati e JSON/JSONL; Python rimane per gli altri formati**.

Nato come iniziativa personale e informale durante pranzi con persone del gruppo APE dell’INFN, senza appartenenza al gruppo né affiliazione al progetto di ricerca. Il comando `ape` rimane compatibile; i pacchetti 2.2 includono anche `visit-ledger`.

Incremento corrente: **2.3.0-dev.6**, non una release di parità nativa completa.
[Funzionalità verificate e limiti](docs/INTEGRATION_STATUS.md).

## Scarica e usa

| Sistema | Pacchetto nativo |
|---|---|
| **Windows** 10 (1903 o successivo) e 11, x86_64 | `ape-VERSIONE-windows-x86_64.zip` |
| **macOS** Intel e Apple Silicon | `ape-VERSIONE-macos-ARCHITETTURA.tar.gz` |
| **Linux** x86_64 e arm64 (glibc 2.35+) | `ape-VERSIONE-linux-ARCHITETTURA.tar.gz` |

In questa copia pubblica non c'è ancora una release. I pacchetti di sviluppo si trovano tra gli artifact del flusso [Build downloadable packages](https://github.com/AresBortolussi/visit-ledger-public/actions/workflows/distribution.yml) (serve un account GitHub) oppure si compilano dai sorgenti.

| Modalità | Avvio | Python installato dall’utente? |
|---|---|---|
| **Portabile** | Estrarre il pacchetto e lanciare `./ape` (su Windows `ape.exe`, o doppio clic su `APE.cmd`) | No, adattatore incluso |
| **Standalone installato** (Linux e macOS) | `bash install.sh`, poi `~/.local/bin/ape` | No, nessuna installazione globale |
| **Docker** | Caricare l’immagine, entrare nella cartella dati, lanciare `ape-docker.sh` | No, runtime nel container |
| **Solo motore C** | `make`, poi `./build/ape` | No per CSV canonici |

Senza argomenti chiede soltanto il percorso assoluto del file dati e il formato (Invio per riconoscimento automatico). Esegue le statistiche in C. I temporanei sono gestiti automaticamente; l’importazione non modifica i file originali.

Guide: [installazione, portabile e Docker](docs/DISTRIBUTION.md) · [formati e colonne](docs/DATA_FORMATS.md).

## Docker: monta la cartella corrente

```bash
docker load -i ape-docker-2.2.0-linux-x86_64.tar.gz
cd /percorso/assoluto/dati
/percorso/del/pacchetto/ape-docker.sh
```

Su Apple Silicon scegliere l’archivio arm64. Il launcher monta la cartella corrente **nello stesso percorso assoluto** nel container: si può incollare il path host senza tradurlo in `/data`. Lavora con UID/GID dell’utente, senza rete e senza lasciare container. Gestisce spazi, virgole e virgolette nei percorsi. Per file esterni alla cartella montata rilanciare dalla cartella genitore appropriata.

## Formati

Excel XLSX/XLSM/XLS, CSV, TSV, TXT delimitato, JSON, JSONL/NDJSON, ODS, XML tabellare e YAML. Riconoscimento automatico oppure `--type`. TXT non significa testo libero: occorre una tabella con intestazione. Word/PDF/XLSB non vengono convertiti automaticamente.

Schema richiesto: `restaurant,date,time,name,cost,vote`. Alias italiani documentati e vecchi `location`/`price` sono riconosciuti in qualsiasi ordine. Colonne mancanti, aggiuntive o ambigue producono un errore esplicito. Prezzi con massimo due decimali, voti 0–5, date e orari validi. Formule XLSX/ODS rifiutate; macro mai eseguite.

## CLI

```bash
./ape stats --input /percorso/visite.xlsx
./ape rank --input /percorso/visite.json --sort rating --min-count 2 --format json
./ape list --input /percorso/visite.txt --type txt --from 2026-10-01 --to 2026-10-31
./ape validate --input /percorso/visite.ods
./ape add --input /percorso/visite.csv --restaurant 'Osteria Verde' \
  --date 2026-10-25 --time 20:30 --name Ada --cost 27.50 --vote 4.5
```

`--type` sceglie il formato di ingresso; `--format text|json|csv` quello del report. `--output FILE` salva atomicamente il report senza poter sovrascrivere la sorgente. `add` modifica soltanto CSV canonici, non riscrive Excel o JSON.

| Comando | Risultato |
|---|---|
| `validate` | Validazione completa e conteggio |
| `list` | Visite filtrate per locale e date inclusive |
| `stats` | Visite, spesa totale/media, media/mediana, deviazione standard e intervallo dei voti per locale |
| `rank` | Ordine per voto, costo medio crescente o visite |
| `add` | Inserimento validato con lock e sostituzione atomica |
| `timeline` | Andamento mensile di visite, spesa e voto medio |
| `duplicates` | Osservazioni identiche e numero di occorrenze, senza cancellazione |

Opzioni: `--restaurant NAME`, `--from`, `--to`, `--sort rating|cost|visits`, `--min-count N`. I nomi distinguono maiuscole/minuscole, i pareggi sono ordinati per nome, la deviazione standard è di popolazione. Exit code 0 successo, 2 errore.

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

## Struttura e limiti

`src/`: motore e avvio C; `tools/`: adattatori dati; `packaging/`: pacchetti e installer; `scripts/`: launcher; `tests/`: collaudi; `examples/`: dati sintetici; Questa copia pubblica include il codice corrente, i test e gli esempi sintetici.

Massimo un milione di visite, elaborazione in memoria per dataset locali moderati. Adattatori: input fino a 64 MB. Nomi fino a 512 byte, campi CSV fino a 4095 byte. Non è un servizio multiutente. Lock e aggiornamenti atomici richiedono filesystem locale e scrittori cooperanti. I report CSV neutralizzano formule; il dataset canonico conserva i valori originali. I duplicati sono definiti sui sei campi normalizzati: il report non decide se siano errori o osservazioni legittime.

Pacchetti macOS e Windows non firmati: al primo avvio il sistema può chiedere conferma. Su Windows non sono inclusi finestra grafica, console interattiva e installer. Risultati e limiti del collaudo: [docs/VALIDATION.md](docs/VALIDATION.md).

## Controllo del campione

```bash
./ape timeline --input /percorso/visite.xlsx --format json
./ape duplicates --input /percorso/visite.csv --format csv
```

La timeline non riempie i mesi senza osservazioni e non corregge inflazione o selezione del campione. I voti sono soggettivi; non sono una valutazione certificata dei locali. Filtri applicati prima dell’aggregazione; `--min-count` limita anche i gruppi mensili.

## Mappa del repository

La [mappa delle cartelle](DIRECTORY_MAP.md) collega le guide dei percorsi mantenuti.

## Confrontare due periodi

```bash
./build/ape compare --input visite.csv \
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

## Classifiche e distribuzione dei voti

```bash
./build/ape rank --input visite.csv --author Ada --min-count 3 --sort median
./build/ape rank --input visite.csv --sort monthly-stability --format json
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

## Ritrovare un locale e visualizzare i voti

```bash
make
./build/ape rank --input visite.csv --author Ada --sort longest-ago
./build/ape rank --input visite.csv --sort longest-ago --format json
```

`longest-ago` ordina dalla visita più lontana alla più recente. Usa l’ultima
visita per locale nel campione filtrato, quindi `--author Ada` risponde a
«da quanto tempo Ada non passa di lì?». Nel JSON trovi `last_visit` e
`rating_bins`. Le cinque fasce sono [0,1), [1,2), [2,3), [3,4), [4,5].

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

## Cosa conta a pranzo?

```bash
./build/ape choose --input visite.csv --profile quality --max-cost 25 --format json
./build/ape choose --input visite.csv --author Ada --profile rediscover
```

`choose` usa le visite già registrate. `quality` ordina per mediana,
`budget` per spesa media e `rediscover` per ultima visita più lontana.
`--max-cost` è il limite sul **costo medio registrato** per locale. Il costo
della prossima visita può essere diverso. L'autore e il campione minimo si
impostano come per `rank`. Distanza e attesa non entrano in questi profili,
perché non sono campi del diario corrente.

La console interattiva facoltativa usa **Notcurses Core** (configurabile senza
backend multimediale). Dopo averlo installato e reso visibile da pkg-config:

```bash
make tui
./build/ape tui --input visite.csv --author Ada
```

Usa **1–3** per rispondere alla domanda iniziale, **+/-** per il budget,
**B** per rimuoverlo, le frecce per il locale e **Q** per uscire. In
automazione usa `choose` senza terminale o librerie grafiche.
