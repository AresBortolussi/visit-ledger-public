# Analisi

## Scegliere dove andare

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

## Confrontare due periodi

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

## Classifiche e distribuzione dei voti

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
