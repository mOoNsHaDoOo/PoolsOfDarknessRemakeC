# Cross-check Capstone / Ghidra

Due disassemblatori indipendenti sullo stesso eseguibile (immagine piatta
rilocata: CODE `$010000`, DATA `$070000`).

* **Capstone 5.0.3** (`tools/disasm.py`): discesa ricorsiva propria
  dall'entry point, dai puntatori a codice nell'hunk DATA, dai bersagli dei
  thunk ALV, dalle tabelle `switch`, più euristiche prudenti (prologhi Lattice
  e codice morto validati da una "sonda" che non modifica lo stato).
* **Ghidra 12.2** (`tools/ghidra/`), due passate:
  1. *indipendente*: solo entry point e auto-analisi;
  2. *con seed*: funzioni di Capstone, firme, thunk ALV, LVO di libreria.

`python3 tools/crosscheck.py EXE CARTELLA_GHIDRA [report.txt]` confronta
Capstone con un'esportazione di Ghidra (`insns.txt`, `functions.txt`).

## Risultato attuale

Con l'esportazione della passata completa con seed
(`tools/ghidra/run_full.sh` → `build/ghidra_full`):
`python3 tools/crosscheck.py orig/pod.exe build/ghidra_full`

| | passata completa con seed |
|---|---|
| istruzioni Capstone | 94.774 |
| istruzioni Ghidra | 94.700 |
| istruzioni in comune | 94.692 |
| **disaccordi di lunghezza** | **0** |
| conflitti di confine | 1 (`$2FFBC`) |
| funzioni in comune | 1620 (Capstone 1620, Ghidra 1622) |

Le 7 istruzioni solo di Ghidra sono i due `clr.l / frestore / rte` dello
startup (sotto) e il `link` di `$55614`, una routine mai chiamata che
Capstone fa cominciare a `$55618`; le due funzioni solo di Ghidra sono
`$55614` e `$5ACF6`. Le 82 istruzioni solo di Capstone sono codice che
Ghidra non raggiunge.

## Risultati della prima analisi (storia)

Prima della correzione dei confini delle funzioni (quando le stringhe
corte puntate da `lea`/`pea` erano prese per funzioni: 1638 funzioni),
con le due passate in `build/ghidra_indep` e `build/ghidra_seeded`:

| | passata indipendente | passata con seed |
|---|---|---|
| istruzioni Capstone | 94.808 | 94.808 |
| istruzioni Ghidra | 44.324 | 90.669 |
| istruzioni in comune | 44.313 | 90.660 |
| **disaccordi di lunghezza** | **0** | **0** |
| conflitti di confine | 2 | 2 |
| funzioni in comune | 736 | 1637 |

La passata indipendente di Ghidra raggiunge circa metà del codice perché non
segue le chiamate `jsr x(A4)` verso i thunk ALV nell'hunk DATA: è proprio il
meccanismo che `tools/disasm.py` modella esplicitamente.

## Conflitti analizzati

Il primo è l'unico rimasto; gli altri due venivano dalla prima analisi.

* `$2FFBC` — Ghidra decodifica dentro un `bra.w $3005E` di Capstone. Il blocco
  `$2FE04-$2FFBA` è il corpo dei `case` di uno `switch` (tabella in `$2FFC6`,
  base `$3005C`); Ghidra entra a un offset sbagliato. Capstone è corretto (il
  riassemblaggio è byte-exact e i bersagli della tabella cadono tutti su
  istruzioni).
* `$3D568/$3D56C` — `lea $3D568(pc),a0` restituisce il puntatore alla
  callback di `sprintf` che memorizza un carattere nel buffer. Ghidra parte da
  `$3D568` accettando `0000 206C` come `ori.b #$6C,d0` (codifica non canonica:
  il byte alto dell'immediato dovrebbe essere 0); Capstone (modalità
  stretta) parte da `$3D56A`: `movea.l buf,a0 / addq.l #1,buf / move.b
  5(sp),(a0) / rts`, che è chiaramente la callback. Oggi `$3D568` è la
  stringa vuota `NoProgramArg` (restituita da `GetProgramArg`) e la
  callback è `FormatTextPutChar` a `$3D56A`: il conflitto non c'è più.
* `$5A49A`, `$5AC86` — `clr.l -(sp) / frestore (sp)+ / rte` nello startup
  Lattice: codice eseguito solo con FPU presente (test di `AttnFlags`).
  Capstone in modalità 68000 lo lascia come dati (`dc.w`), con lo stesso
  risultato in byte.

## Possibili inizi di funzione spuri (storia)

Durante l'assegnazione dei nomi sono emersi indirizzi che l'analisi tratta
come funzioni ma non lo sono: ingressi alternativi di 2 byte nel mezzo di
un'istruzione o di un prologo, che ricadono nella funzione successiva, e due
stringhe ("TLB" a `$4FDD8`, "BTX" a `$51FA0`) decodificate come codice. Il
codice generato resta comunque identico (round trip), ma questi indirizzi
non hanno un nome:

`$1120A $12BC6 $14846 $1CBA4 $1CEF4 $1E7AE $1EB3A $1FC96 $29D78 $2BFF2
$2CD3C $2CDBC $2E61C $308C4 $30F18 $3149A $34A16 $350C4 $3815C $3D0CC
$3D568 $3F39A $4FA6A $4FCE4 $4FDD8 $51FA0 $580A6`

Con la correzione dei confini quasi tutti non sono più inizi di funzione:
sono stringhe con un nome (per esempio `TileLibraryExt` a `$4FDD8`,
`TextLibExtension` a `$51FA0`) o restano byte senza etichetta. Restano
nell'elenco delle funzioni, tutti con un nome, solo sei testi presi per
funzioni (`$1CBA4`, `$1CEF4`, `$2BFF2`, `$2CDBC`, `$2E61C`, `$3815C`), che
stanno nei moduli assembler.
