# Visit Ledger

Un diario dei pranzi fuori. Segni dove hai mangiato, quanto hai speso e che voto gli dai, anche in un foglio Excel, e lui ti dice dove si mangia meglio, quanto stai spendendo e da quanto manchi da un posto. Gira sul tuo computer, senza account e senza internet.

*In English: a diary of meals out. Give it an Excel, CSV or JSON file and it ranks the places, adds up what you spent and suggests where to go next. The engine is in C; there are packages for Windows, macOS, Linux and Docker.*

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

Estrai l'archivio e lancia `./ape`; su Windows basta un doppio clic su `APE.cmd`. Se non gli dici altro, ti chiede quale file leggere. Su Linux e macOS puoi installarlo nella tua cartella con `bash install.sh`. I pacchetti per macOS e Windows non sono firmati, quindi la prima volta il sistema chiederà conferma. Per controllare i file scaricati c'è `SHA256SUMS`.

Guide: [installazione e Docker](docs/DISTRIBUTION.md) · [formati e colonne](docs/DATA_FORMATS.md) · [analisi](docs/ANALYSIS.md) · [finestra grafica e console](docs/INTERFACES.md) · [com'è fatto](docs/ARCHITECTURE.md) · [usare il lettore C altrove](docs/LIBRARY.md).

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

Come funzionano consigli, confronti e classifiche: [docs/ANALYSIS.md](docs/ANALYSIS.md).

## Formati

Excel XLSX/XLSM/XLS, CSV, TSV, TXT delimitato, JSON, JSONL/NDJSON, ODS, XML tabellare e YAML. Riconoscimento automatico oppure `--type`. TXT non significa testo libero: occorre una tabella con intestazione. Word/PDF/XLSB non vengono convertiti automaticamente.

Schema richiesto: `restaurant,date,time,name,cost,vote`. Alias italiani documentati e vecchi `location`/`price` sono riconosciuti in qualsiasi ordine. Colonne mancanti, aggiuntive o ambigue producono un errore esplicito. Prezzi con massimo due decimali, voti 0–5, date e orari validi. Formule XLSX/ODS rifiutate; macro mai eseguite.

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

## Limiti

- Su Windows non ci sono la finestra grafica, la console interattiva e l'installazione con `install.sh`.
- Fino a un milione di visite, in memoria. Gli adattatori leggono file fino a 64 MB. Nomi fino a 512 byte, campi CSV fino a 4095 byte.
- È pensato per una persona alla volta, sul proprio disco.
- I conti valgono per le visite che hai segnato, e i voti sono i tuoi. L'andamento mensile salta i mesi vuoti e non tiene conto dell'inflazione.
- `duplicates` ti mostra le righe uguali. Se sono un errore o due caffè nello stesso posto lo sai tu.
- I report CSV neutralizzano le formule; il file delle visite conserva i valori originali.

Le prove eseguite sono in [docs/VALIDATION.md](docs/VALIDATION.md).

## Struttura

| Cartella | Contenuto |
|---|---|
| `src/` | Motore, CLI, libreria di lettura `libvisitio` e libreria di analisi `libapeanalysis`, in C17. |
| `tools/` | Adattatore Python per Excel, ODS, XML e YAML. |
| `packaging/` | Pacchetti autonomi, installazione e controlli sui pacchetti estratti. |
| `tests/` | Prove su CLI, lettori, analisi e distribuzione. |
| `third_party/yyjson/` | Lettore JSON, con la sua licenza. |

## Com'è nato

L'idea è del 2018 o giù di lì. Ero all'università e andavo a pranzo con alcuni amici che facevano già ricerca nel gruppo APE dell'INFN, e si parlava di fare un programma per i posti dove mangiare. Con la loro ricerca non c'entra niente, ma il comando si chiama ancora `ape`. Se preferisci, nei pacchetti c'è anche `visit-ledger`.

Poi è rimasto per anni sui miei dischi, ripreso ogni tanto di notte. Nel 2026 l'ho finito con l'aiuto dell'AI, che ho usato anche per scrivere il codice.

## Licenza

Puoi scaricare i pacchetti e provarli sul tuo computer. Per tutto il resto, codice compreso, [chiedimi prima](LICENSE). I componenti di altri hanno le loro licenze, incluse nei pacchetti.
