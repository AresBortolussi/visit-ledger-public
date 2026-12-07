APE 2.1: motore C con avvio guidato, formati dati tabellari e pacchetti pronti all’uso.

- Portabile: scaricare l’archivio nativo della propria piattaforma, estrarre e avviare `ape`. Non occorre installare Python, dipendenze o compilatori.
- Standalone installato: dal pacchetto, `bash install.sh` installa nel proprio prefisso personale senza modificare Python di sistema.
- Docker: scaricare l’immagine della propria architettura, `docker load -i FILE.tar.gz`, poi avviare `ape-docker.sh` dalla cartella dati. La cartella corrente mantiene lo stesso path assoluto nel container.
- Sono richiesti soltanto percorso assoluto e formato (automatico premendo Invio).
- Python normalizza Excel XLSX/XLSM/XLS, CSV, TSV, TXT delimitato, JSON/JSONL, ODS, XML e YAML. Tutti i calcoli restano in C.
- Linux x86_64/arm64 e macOS Intel/Apple Silicon. Binari macOS non firmati/notarizzati. Windows: Docker Linux o WSL, non binario nativo.
- File originali preservati; checksum, componenti e licenze inclusi. Vedere README e docs/DISTRIBUTION.md nel pacchetto.
