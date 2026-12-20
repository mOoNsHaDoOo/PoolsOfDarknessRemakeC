# Build

## Requisiti (non nel repository)

| Cosa | Dove lo cercano gli script |
|---|---|
| Eseguibile originale (`Pools of Darkness`, disco 1) | `orig/pod.exe` |
| SAS/C 6.58 installato (6.50 + patch 6.55-6.58) | `$SASC` (default `/home/user/dl/tools/sc`) |
| vamos (amitools ≥ 0.10, con machine68k) | `PATH` |
| Python 3 + capstone 5 | |
| vasm (solo per `make verify`) | percorso scritto in `tools/rt.sh` |
| Ghidra 12 + JDK 25 (solo per rigenerare il decompilato) | `$GHIDRA` (`tools/ghidra/run_full.sh`) |
| FS-UAE + Kickstart 1.3 (solo per il test in emulatore) | `$UAE`, `$KICK` |

SAS/C gira sotto **vamos** (`tools/vsc`), quindi tutto il build avviene su Linux
con i tool originali Amiga.

## Opzioni di compilazione

Il gioco originale è stato compilato con Lattice C 5 con interi a 16 bit (`-w`):
gli argomenti `int`/`short`/`char` sono passati come word sullo stack.
Con SAS/C 6.58 lo stesso ABI si ottiene con:

```
sc DATA=NEAR CODE=NEAR SHORTINTEGERS NOSTACKCHECK ...
```

così funzioni C e funzioni ancora in assembler si chiamano a vicenda senza
adattatori. Le variabili globali stanno tutte nella sezione `__MERGED`
(dati "near", indirizzati via A4). Unica differenza rispetto a Lattice: slink
pone `_LinkerDB` a inizio dati + `$8000` (Lattice: `$7FFE`), quindi gli
spiazzamenti A4 cambiano di 2 ma sono tutti simbolici.

## Il build ibrido

```
asm/m*.asm      ->  SAS/C asm  ->  build/obj/*.o
asm/data*.asm   ->  SAS/C asm  ->  build/obj/data*.o   (l'hunk DATA, in ordine)
src/*.c         ->  SAS/C sc   ->  build/cobj/*.o   (src/<nome>.c: tools/file_names.json)
slink  (SMALLCODE SMALLDATA, LIB scs.lib amiga.lib)  -> build/pod
```

* L'hunk DATA è emesso in pezzi consecutivi tagliati solo a indirizzi
  allineati a 4: slink non inserisce padding e l'adiacenza degli oggetti
  (tabelle lette oltre l'etichetta, ecc.) resta quella originale.
* Le stringhe costanti che il compilatore originale aveva messo nell'hunk
  CODE restano nei moduli assembler; il C le dichiara `extern __far`.
* Riferimenti PC-relativi tra moduli diversi diventano assoluti (SAS asm non
  accetta `jsr esterno(pc)`); i salti corti diventano `.w`.

## Tutti i controlli

```
make check
```

esegue `tools/checkall.sh`: compila le due versioni (`make`, `make fixed`)
senza avvisi di SAS/C, `make verify`, `tools/globals.py` e
`tools/macros.py`, `tools/gen_smakefile.py --check`, `tools/gcc_lint.sh`,
`tools/fixtest.py` e un campione del test differenziale; si ferma al primo
controllo che fallisce. Il test differenziale completo (circa mezz'ora) e
l'avvio in FS-UAE si lanciano a parte (`docs/DIFFTEST.md`).

## Build nativo con smake

Su un Amiga (o sotto vamos) con SAS/C 6.58 installato basta, dalla
cartella del progetto:

```
smake
```

La versione con i bug dell'originale corretti (`POD_FIX_BUGS`, vedi
`docs/BUGS.md`; con make è `make fixed` → `build/pod_fixed`):

```
smake clean
smake SCDEF=DEF=POD_FIX_BUGS
```

`smakefile` e la lista di link `pod.lnk` sono generati da
`tools/gen_smakefile.py` con gli stessi file e le stesse opzioni del
Makefile: gli oggetti vanno accanto ai sorgenti (`src/*.o`, `asm/*.o`, così
non serve creare cartelle) e l'eseguibile è `pod`, identico byte per byte a
`build/pod`. smake ha un limite alla lunghezza di una riga (continuazioni
comprese): gli oggetti sono quindi raggruppati per dieci, e ogni oggetto
dipende solo dal suo sorgente, dal suo header e dagli header comuni; dopo
aver cambiato un altro header serve `smake clean`. Dopo aver aggiunto o
tolto un file sorgente si rigenera con `python3 tools/gen_smakefile.py`
(`--check` dice se i due file sono aggiornati; oggi gli oggetti sono 715:
352 moduli `asm/m*.asm`, 24 `asm/data*.asm`, 339 `src/*.c`). Sotto vamos:
`tools/vsc smake`.

Tutti i moduli compilano senza nessun avviso, senza bisogno di `IGNORE`.

## Verifica del C scritto a mano

Tutto il C è ormai scritto a mano (`docs/HANDWRITING.md`):
`tools/agentcheck.sh <indirizzi>` rigenera `c_funcs.txt` e `asm/`,
ricompila, linka e fa il test differenziale (48 casi) delle funzioni
indicate; `tools/handcheck.sh <indirizzi>` fa lo stesso e in più l'avvio in
FS-UAE (`tools/uae_check.py`) e `make verify`.

## Il ciclo di conversione (`tools/iterate.sh`, storia)

Il ciclo usato quando il C era generato da Ghidra; resta nel repository
ma le funzioni scritte a mano non passano più da lì:

1. `tools/ghidra2c.py` converte il decompilato Ghidra in C (salta le funzioni
   in `c_skip.txt` e quelle con artefatti non modellabili).
2. Compilazione di tutti i file C; le funzioni rifiutate da SAS/C vanno in
   `c_skip.txt`.
3. `tools/modules.py` rigenera `asm/` senza le funzioni presenti in C.
4. Link, poi `tools/difftest.py` confronta ogni funzione C con l'originale;
   le funzioni non equivalenti vanno in `c_skip.txt`.

## Round trip byte-exact

`make verify` emette il disassemblato completo in un solo file (riferimenti
A4 scritti come differenza di simboli) e lo assembla con vasm: l'eseguibile
ottenuto ha codice, dati e rilocazioni identici all'originale.
