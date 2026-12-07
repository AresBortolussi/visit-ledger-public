# Funzionalità verificate e limiti

Versione di sviluppo (vedi il file [VERSION](../VERSION)).

## Funzionalità

- Libreria statica `libvisitio.a` con selezione esplicita del motore: `auto`, `c` o `python`.
- Testo delimitato UTF-8 con alias e riordino delle colonne, riconoscimento del delimitatore, normalizzazione di date e importi localizzati.
- JSON, JSONL e NDJSON letti in C con yyjson 0.13.0 (licenza MIT, conservata in `third_party/yyjson`).
- La modalità `c` non avvia mai Python.
- Motore e pacchetti nativi per Linux, macOS e Windows; i test vengono eseguiti su tutti e tre i sistemi.

## Limiti

- Su Windows non sono disponibili la finestra grafica, la console interattiva e l'installer.
- XLSX, XLSM, XLS, ODS, XML e YAML sono letti solo tramite Python (modalità `auto` o `python`); la modalità `c` li rifiuta.
- La parità completa sulle codifiche e sugli spazi Unicode tra i due lettori non è raggiunta.
- Il nome APE ha un'origine informale: il progetto non è affiliato al gruppo APE dell'INFN.

I risultati del collaudo sono in [VALIDATION.md](VALIDATION.md).
