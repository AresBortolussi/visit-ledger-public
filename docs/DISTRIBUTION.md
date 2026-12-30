# Scaricare e usare Visit Ledger

APE offre tre modalità. Il motore, la CLI, le statistiche e la gestione del dataset sono in C. Python è un adattatore di formati: non calcola medie, classifiche o altri risultati.

## 1. Portabile — scarica, estrai, usa

Dalla sezione Releases del repository scaricare l’archivio `ape-VERSIONE-PIATTAFORMA-ARCHITETTURA.tar.gz`, non lo ZIP automatico dei sorgenti GitHub. Estrarlo e aprire il terminale nella cartella estratta:

```bash
./ape
```

Il programma chiede soltanto il **percorso assoluto del file dati** e il **formato** (Invio per riconoscerlo automaticamente). Esegue poi le statistiche con il motore C. Esempio: `/Users/nome/Dati/visite.xlsx` oppure `/home/nome/dati/visite.json`.

Python, compilatori e pacchetti non devono essere installati sul computer dell’utilizzatore: l’adattatore e il suo runtime sono inclusi in `lib/`. Non separare `ape` dalla cartella `lib/`. Si può spostare l’intera cartella anche in un percorso con spazi. Su macOS `APE.command` avvia lo stesso programma dal Terminale.

Le build native sono distinte per Linux x86_64/arm64 e macOS Intel/Apple Silicon. La baseline Linux viene costruita su Ubuntu 22.04 (glibc 2.35); macOS viene verificato su macOS 15. Per Windows 10 (1903 o successivo) e 11 c'è un pacchetto nativo x86_64: estrarre lo ZIP e aprire `ape.exe` dal terminale, oppure fare doppio clic su `APE.cmd`. I percorsi si scrivono nella forma `C:\Users\nome\dati.xlsx`. Non esiste un unico eseguibile valido per tutti i sistemi. I binari Windows non sono firmati e SmartScreen può chiedere conferma. I binari macOS non sono firmati/notarizzati; il primo avvio può richiedere l’autorizzazione esplicita nelle impostazioni di sicurezza del Mac.

Per fare una prova automatica senza domande:

```bash
./ape stats --input /percorso/assoluto/visite.xlsx
./ape rank --input /percorso/assoluto/visite.json --sort cost --format json
```

`--type` indica il formato dei **dati in ingresso**; `--format` indica il formato del **report in uscita**. Nessun file dati originale viene modificato dall’importazione. Il CSV temporaneo è creato in una cartella privata e rimosso alla normale uscita, anche in caso di errore di validazione.

## 2. Standalone installato

Solo Linux e macOS. Dalla cartella del medesimo pacchetto portabile:

```bash
bash install.sh
"$HOME/.local/bin/ape"
```

Oppure `bash install.sh --prefix /percorso/assoluto/prefisso`. Non serve sudo per il prefisso personale. Il programma viene collocato in `prefisso/lib/ape-VERSIONE` e il comando è un collegamento in `prefisso/bin/ape`. Non vengono installati Python o librerie globali. I dati restano dove li tiene l’utente. L’installer rifiuta di sostituire un programma estraneo chiamato `ape`.

## 3. Docker

Scaricare il file `ape-docker-VERSIONE-linux-ARCHITETTURA.tar.gz` dalla stessa release e caricarlo:

```bash
docker load -i ape-docker-VERSIONE-linux-x86_64.tar.gz
```

L’architettura deve corrispondere al motore Docker; su Apple Silicon usare arm64. Il launcher `ape-docker.sh` è incluso nei pacchetti nativi ed è anche nei sorgenti in `scripts/`. Copiarlo in una posizione comoda, poi **spostarsi nella cartella dei propri dati** e avviarlo:

```bash
cd /percorso/assoluto/dati
/percorso/del/pacchetto/ape-docker.sh
```

Il launcher monta esattamente la cartella corrente, con lo **stesso percorso assoluto** host/container, e vi imposta la directory di lavoro. Si può quindi incollare il percorso assoluto del file così com’è sul computer. Sono accessibili i file contenuti nella cartella montata e nelle sue sottocartelle; per leggere altrove, rilanciare dalla cartella genitore opportuna. Un link simbolico verso una cartella esterna non rende accessibile quella cartella.

UID/GID corrispondono all’utente host, il container viene rimosso all’uscita e non usa rete. La cartella dati è l’unico mount host; i temporanei sono in `/tmp` nel container. Per report su file, indicare un percorso nella cartella montata. Per uso non interattivo:

```bash
/percorso/del/pacchetto/ape-docker.sh stats --input "$PWD/visite.xlsx" --format json
```

Dai sorgenti si può invece costruire l’immagine con `docker build -t ape:$(cat VERSION) .` e usare `bash scripts/ape-docker.sh`. Il build iniziale scarica le dipendenze; il container risultante lavora offline.

## Solo C, senza adattatore

`make` produce `build/ape`: questo eseguibile può essere copiato e usato da solo per CSV canonici UTF-8. Nessun Python viene avviato per quei file. Per gli altri formati occorre il pacchetto completo o Docker. Il comando `add` modifica solo dataset CSV canonici; non riscrive file Excel, JSON o altri formati sorgente.

## Integrità e build

Ogni pacchetto include `SHA256SUMS`, licenze e versioni dei componenti inclusi. Le release contengono anche checksum degli archivi. Le dipendenze di importazione/build sono fissate con hash in `requirements-*.txt`.

Chi compila dai sorgenti crea un virtualenv e installa `requirements-test.txt`, esegue `make test` e `APE_BUILD_PYTHON="$PWD/.venv/bin/python" bash packaging/build.sh`. Il workflow costruisce pacchetti nativi per Linux, macOS e Windows, esegue il collaudo sui pacchetti estratti, verifica Docker e pubblica una release versionata dai commit di `main`. Una release esistente non viene sovrascritta: per un nuovo rilascio incrementare `VERSION` e la versione C.
