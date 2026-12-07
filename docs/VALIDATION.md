# Collaudo APE 2

22 ottobre 2026. Linux, GCC 13.3, Python 3.12.14, openpyxl 3.1.5 per la prova XLSX opzionale.

Quattordici test coprono statistiche/costi, classifiche e filtri, date e dataset vuoti, aggiunta atomica e quoting, input malformati e numeri non finiti, protezione della sorgente, conversione legacy, fallimento import senza output parziale, neutralizzazione formule CSV, creazione dataset, lock concorrente, UTF-8/controlli, determinismo su 3000 locali distinti e adattatori TSV/JSONL/XLSX.

Compilazione con `-Wall -Wextra -Wpedantic -Wconversion -Wshadow` senza warning. Prove eseguite anche con AddressSanitizer e UndefinedBehaviorSanitizer; LeakSanitizer è disattivato in questo ambiente perché l’accesso a `/proc` necessario al rilevamento dei leak non è disponibile. Non viene quindi dichiarato un collaudo dei leak.

`make test` ripete il collaudo. `make sanitize` abilita i sanitizer; in ambienti con la stessa limitazione usare `ASAN_OPTIONS=detect_leaks=0 make sanitize`. CI predisposta per Linux e macOS, con e senza adattatore XLSX. Non è stato eseguito un test locale macOS, né un carico da un milione di visite o un fault di alimentazione.

## Revisione distribuzione 2.1 — 25 ottobre 2026

23 test superati localmente con tutti gli adattatori installati e il pacchetto Linux x86_64 costruito. Inclusi: 13 file di prova fra CSV, CSV con punto e virgola, TSV, TXT UTF-16, JSON/envelope/NDJSON, XML, YAML, XLSX, XLSM, XLS e ODS; avvio guidato; percorsi con spazi e testo che non deve essere interpretato dalla shell; output che non può sostituire la sorgente; pulizia dei temporanei; motore C senza adattatore; argomenti del launcher Docker con virgole e virgolette.

Il pacchetto portabile è stato copiato in un percorso diverso, eseguito con PATH privo di Python/compilatori e con PYTHONHOME/PYTHONPATH non validi. Importazione Excel e tutti gli altri formati sono riusciti. Anche installazione nel prefisso personale e ripetizione idempotente dell’installazione sono state provate. Si tratta di test del pacchetto effettivo, non del solo script Python.

La matrice GitHub della revisione verifica inoltre pacchetti estratti su Linux x86_64/arm64 e macOS Intel/Apple Silicon, e l’immagine Docker sulle due architetture Linux con gli stessi formati e avvio guidato. Il risultato dei job GitHub è l’evidenza per quelle piattaforme: il container e i binari macOS non possono essere eseguiti in questo ambiente locale Linux senza Docker.

## Revisione 2.2 — 26 ottobre 2026

27 test locali completati: 26 superati, uno del pacchetto congelato omesso nella prova sorgenti. I quattro nuovi casi verificano mensilità ordinate, aggregazioni filtrate, duplicati esatti senza modifica della sorgente e distinzione dei quasi duplicati. La matrice CI verifica separatamente pacchetti e Docker.
