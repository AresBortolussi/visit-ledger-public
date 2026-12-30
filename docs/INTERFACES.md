# Finestra grafica e console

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
