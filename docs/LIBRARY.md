# Usare il lettore C in un altro programma

`make` crea anche `build/libvisitio.a`, la libreria che legge i file delle visite. L'intestazione è `src/visitio.h`; per collegarla basta `build/libvisitio.a -lm`.

La libreria riceve un file già aperto e scrive un CSV ordinato. Prima di usarlo per dei calcoli va controllato con le funzioni di `src/ape.h`, come fa il programma.

## Quale lettore

| Scelta | Che cosa succede |
|---|---|
| `--reader c` | Legge tutto in C. Se il formato non lo conosce, dà errore: Python non parte mai. |
| `--reader python` | Usa sempre l'adattatore Python, anche per un CSV. |
| `auto` | CSV già in ordine in C, tutto il resto in Python. È il comportamento normale. |

## Che cosa legge in C

- CSV, TSV e TXT in UTF-8, con le colonne in qualunque ordine e gli stessi nomi alternativi dell'adattatore.
- JSON, JSONL e NDJSON, con [yyjson](https://github.com/ibireme/yyjson) 0.13.0. Se l'oggetto contiene altro oltre alle visite si ferma, così non butta via niente senza dirlo.
- Date ISO o giorno-mese-anno, importi con la virgola, le migliaia e il simbolo dell'euro.

I limiti sono 64 MB per file, un milione di visite, 64 livelli di annidamento e 128 MB di memoria per il JSON.

## Che cosa manca

Excel, ODS, XML e YAML si leggono solo con Python. Lo stesso vale per i testi che non sono in UTF-8, e su qualche spazio Unicode insolito i due lettori non si comportano ancora allo stesso modo.
