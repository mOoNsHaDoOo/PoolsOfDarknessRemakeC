# Pools of Darkness (Amiga) — ricostruzione del sorgente

Ricostruzione del sorgente di **Pools of Darkness** (SSI, 1992, versione Amiga 1.0
del 1992-03-09) a partire dall'eseguibile originale, con l'obiettivo di un
sorgente **C89 compilabile con SAS/C 6.58** (più i moduli assembler non ancora
convertiti), leggibile e commentato.

> I file del gioco, il Kickstart, Workbench e SAS/C sono materiale con licenza:
> **non sono nel repository** (vedi `.gitignore`). Gli script li cercano in
> `orig/` e nelle cartelle indicate da variabili d'ambiente.

## Stato

| Parte | Stato |
|---|---|
| Disassemblato Capstone (ricorsivo) | 1620 funzioni, 94.774 istruzioni, 0 decode errati |
| Cross-check con Ghidra | 94.692 istruzioni in comune, **0 disaccordi di lunghezza**, un solo conflitto di confine, analizzato (`docs/CROSSCHECK.md`) |
| Round trip ASM | il file unico rigenera con vasm un eseguibile **identico** (codice, dati, rilocazioni) — `make verify` |
| Build modulare SAS/C | 352 moduli `asm/m*.asm` + 24 `asm/data*.asm`, assemblati con SAS/C `asm`, linkati con `slink`; gira in FS-UAE |
| C leggibile | 1537 funzioni riscritte a mano con nomi, strutture e commenti (`src/<nome>.c`), verificate per equivalenza con l'originale dal test differenziale (`tools/difftest.py`); strutture in `include/pod_structs.h` e `include/pod_shared.h`, nomi in `tools/names.json` |

### Stato della conversione (ultimo giro)

* 1620 funzioni (confini corretti: le stringhe corte puntate da `lea/pea`
  non sono più prese per funzioni)
* **1537 scritte a mano in C leggibile** in 339 file `src/<nome>.c`, con
  l'interfaccia in `include/<nome>.h`: 1464 del gioco, 73 della runtime
  Lattice e del driver audio; il C generato da Ghidra non c'è più
* altre 57 sono prese dalle librerie di SAS/C (`strcpy`, `strlen`, le 7
  funzioni di `amiga.lib`, i 48 stub delle librerie OS)
* il test differenziale (`tools/difftest.py`, 48 casi per funzione) trova
  **tutte le 1537 funzioni scritte a mano equivalenti** all'originale; per
  6 di esse il test usa solo gli ingressi che il gioco produce davvero (fuori
  da quel dominio l'originale legge memoria non inizializzata: vedi sotto).
  Ultimo giro completo su tutte le 1594 funzioni di `c_funcs.txt`: 1564
  `ok`, 27 `nosym` (funzioni prese dalle librerie che non hanno un simbolo
  in `build/pod`: il test non le può provare), 3 `FAIL` (`CreateStdIO`,
  `DeleteStdIO`, `DeleteExtIO` di amiga.lib, che sostituiscono quelle della
  runtime originale)
* in assembler restano solo le parti che il C non può esprimere:
  `StartupCode` (`$10000`, il punto d'ingresso: primo byte dell'hunk di
  codice, salta all'avvio con i registri e lo stack dati da AmigaDOS), lo
  startup e la fine della runtime Lattice (`CallSavingA4`, `CStartup`,
  `GetA4`, `RuntimeMain`, `RuntimeExit`, più `ReturnRestoringA4` e
  `RuntimeExitTail`, mai chiamati: A4, stack pointer salvato e
  ripreso, codice in supervisore), gli helper aritmetici a registri
  (`LongMul`, `LongDivS`, `LongModS`, `LongModU`, `LongDivU`,
  `LongDivModU`) e `SndLongDivModU` del driver audio (quoziente e resto in
  due registri); il resto sono dati presi per funzioni (`$1CBA4`, `$1CEF4`,
  `$2BFF2`, `$2CDBC`, `$2E61C`, `$3815C`, `$5A7E4`, `$5A8D4`: testi;
  `$5A2DA`, `CursorOff2Tail`: la fine di una stringa del modulo precedente)
  o etichette dentro altre funzioni (`$55406`, il corpo di `MergePlanes4`
  dopo il suo `LINK`; `$55618`, il corpo di una routine mai chiamata che
  comincia a `$55614`)
* la build ibrida arriva all'intro e al titolo in FS-UAE; `make verify`
  rigenera ancora l'eseguibile identico dall'assembler

Funzioni che differiscono solo sui dati casuali del test, fuori dagli
ingressi che il gioco produce: con le regole di dominio di
`tools/difftest.py` (`DOMAIN`, `RUN_CALLEES`, `OUT_WORD`, ricavate da tutti
i chiamanti: `docs/DIFFTEST.md`) passano anche loro, con 48 e con 200 casi;
senza, differiscono come prima:

* `GlibInsertItem`, `GlibDeleteItem`, `GlibResizeItem`: con un indice fuori
  dai limiti dell'archivio (o un archivio che non è quello del gruppo)
  anche l'originale usa una variabile locale non inizializzata;
* `DumpResourceGroups`: un numero di gruppo casuale in `ResourceIndex` (o
  più di 48 gruppi) fa scrivere l'originale fuori dal suo array locale,
  sopra il proprio parametro;
* `FindInArea`: se un combattente visto non è più vicino di 255 mezze
  caselle legge, come l'originale ("sic"), gli array locali con un indice
  preso dai registri del chiamante; sulla mappa di 50 x 25 caselle una
  linea è lunga al massimo 122;
* `QuitGame`: con una lista di gestori d'uscita non vuota la runtime
  chiama i gestori presi dalla memoria casuale (nel gioco la lista e il
  gestore finale sono sempre NULL).

`CheckOldAge`, `FullyRestoreParty`, `ScrollPlanes` e `MoveMemLong` sono
passate con tre regole del test (limite di cicli, ritorno sbagliato,
salti a 24 bit: `docs/DIFFTEST.md`). Fuori dal gioco differiscono ancora
`CreateStdIO`, `DeleteStdIO` e `DeleteExtIO` della runtime, sostituite da
quelle di amiga.lib, che preparano e segnano diversamente la richiesta.

### Riscrittura a mano

Ogni modulo è `src/<nome>.c` scritto a mano: nomi veri per parametri e
variabili, strutture, costanti con nome, commenti; l'interfaccia è in
`include/<nome>.h`. Ogni variabile globale ha una sola dichiarazione, con
un solo tipo: in `include/pod_vars.h` se la usano più moduli, nel suo `.c`
se la usa un modulo solo (`tools/globals.py` lo controlla), e lo stesso
vale per le costanti `#define` (`tools/macros.py`; i numeri con un significato
hanno un nome: id degli incantesimi `SP_*`, tipi di effetto `EF_*`, eventi
`EVENT_*`, tipi di oggetto `IT_*`, colori del testo `COLOUR_*`, ... ricavati dal
codice e dai dati originali); i commenti descrivono i testi del gioco con
parole nostre invece di citarli; le strutture
usate da più moduli (mappa del combattimento, corpi, nubi, liste di
bersagli, tabelle della creazione dei personaggi, ...) sono in
`include/pod_shared.h`, i registri custom in `include/pod_custom.h`. I tipi interi sono quelli di `stdint.h`
(`include/pod_stdint.h` li definisce per SAS/C, altrove include
`<stdint.h>`). I prototipi hanno i tipi veri (testi `char *`, buffer
`void *`, puntatori a struttura, typedef per i puntatori a funzione) e
SAS/C compila tutti i moduli senza nessun avviso. Le regole sono in
`docs/HANDWRITING.md`.

`tools/ghidra2c.py` riconosce le funzioni scritte a mano dal commento
`Nome   [$indirizzo]` e le scrive in `c_funcs.txt`; `tools/modules.py`
le toglie dall'assembler. La riscrittura è stata
fatta in parallelo da 16 gruppi (rami `hand/w00`...`hand/w15`, uniti con
`tools/merge_workers.py`, che riconcilia anche i nomi in `tools/names.json`).
Verifica: `tools/handcheck.sh <indirizzi>` (build, test differenziale,
avvio in FS-UAE, `make verify`).

### Runtime Lattice → librerie SAS/C

`strcpy` e `strlen` vengono da `scs.lib` (libreria C di SAS/C con int a 16 bit,
come il gioco); `CreatePort`, `DeletePort`, `CreateExtIO`, `DeleteExtIO`,
`CreateStdIO`, `DeleteStdIO`, `NewList` da `amiga.lib`; i 48 stub delle
librerie OS sono chiamate dirette con le pragma dell'NDK 1.3. Il resto della
runtime è scritto a mano (`src/sasc_startup.c`, `src/sasc_strings.c`,
`src/runtime_lib.c`: `StrCat`, `StrNCat`, `StrNCpy`, la lettura della riga
di comando `ParseCommandLine`, il `WINDOW` dell'icona `OpenToolWindow`,
`DoBeginIO`, i gestori d'uscita `RunExitHandlers`, `CloseFileDesc`). Restano in assembler
lo startup e la fine del programma (A4, stack pointer salvato e ripreso,
codice in supervisore), gli helper aritmetici a registri (usati ancora
dalle funzioni in assembler, che si aspettano registri e flag conservati;
nel C sono operatori). I "punti
d'ingresso alternativi" di `strcat`/`strncat` erano in realtà le stringhe
`"*"` e `" "` dello startup. Le funzioni di `amiga.lib` non sono identiche a
quelle della runtime originale: il test differenziale trova diverse
`CreateStdIO`, `DeleteStdIO` e `DeleteExtIO` (`DeleteExtIO`/`DeleteStdIO`
scrivono -1 in altri campi della richiesta prima di `FreeMem`, su memoria
subito liberata).

### Driver audio

Il driver musicale (da `$5B12A` alla fine del codice) è in C in
`src/sound_voices.c`, `src/sound_driver_init.c` e `src/sound_driver.c`:
voci, inviluppi, controller, conversione nota→periodo, lettore della
partitura, comandi, caricamento della performance, i tre server di
interrupt. Le funzioni chiamate negli interrupt sono `__saveds` (lì A4 non
punta ai dati); quelle con gli argomenti nei registri usano `__asm` con
`register __dN/__aN`. Le strutture (`SndVoice`, `SndChannel`,
`SndInstrument`, `SndSample`, `SndScore`, ...) sono in
`include/pod_shared.h`. Resta in assembler solo `SndLongDivModU`.

### Leggibilità del C generato (storia)

Questa sezione descrive la fase in cui il C era generato da Ghidra (oggi
tutto il C è scritto a mano; i tipi di `tools/structs.json` e la catena
sotto servono ancora per `include/pod_structs.h`, `docs/STRUCTURES.md` e per
il decompilato di riferimento in `build/ghidra_full/`). Il C generato usava le strutture di `include/pod_structs.h` invece degli
accessi a puntatore con offset (`p->armor_class`, `p->turn->initiative`,
`CurrentPlayer->ability[AB_INT].current` al posto di `*(byte *)(p + 0x187)`).
Le strutture sono descritte una volta sola in `tools/structs.json` (campi
ricavati dalle schermate del gioco che li stampano e confrontati con le
strutture di CoK/DKK) e da lì vanno sia nell'header sia in Ghidra:

1. `tools/gen_structs.py` genera `include/pod_structs.h`, `docs/STRUCTURES.md`
   e i tipi per Ghidra (struct, globali tipati, parametri tipati);
2. Ghidra applica i tipi e decompila con i nomi dei campi;
3. `tools/infer_types.py` propaga i tipi puntatore-a-struct ai parametri
   delle funzioni chiamate (voto sugli argomenti delle chiamate; stringhe,
   buffer e costanti votano contro; le funzioni variadiche non votano);
4. `tools/ghidra2c.py` + `tools/tidy_c.py` ripulivano il C (locali non
   usati, costanti carattere → numeri, `+=`/`++`, testo delle stringhe
   dell'originale in commento: `PrintAt(1,0x11,0xf,0,(LONG)LAB_31290 /* "..." */)`; nel codice scritto a mano questi commenti descrivono il testo con parole nostre).

### Nomi

Stato dei nomi: tutti i byte di `Player`, `Item`, `SpellInfo`, `CombatTurn`,
`Effect` e `ItemType` (la tabella dei tipi di oggetto), con layout uguali a
quelli di DKK, e delle strutture nuove rispetto a DKK, `GameVars` (stato di
gioco salvato: orologio, velocità, party, posizione sulla mappa esterna) e
`Gadget` (elementi dell'interfaccia), hanno un nome (i pochi byte che il
gioco non usa sono `pad_XX`/`import_XX`/`unused_XX`, con la spiegazione). Tutte le 1620
funzioni hanno un nome, anche le funzioni vuote, i dati presi per funzioni
e, nella runtime, le routine aritmetiche e di stringa e il driver audio
`Snd*` (la motivazione dei nomi dati in blocco è in
`tools/names_evidence.json`): l'interprete degli script ECL (`RunEcl`,
`EclDispatch` e i 53 handler degli opcode `$00-$41`, da `EclExit` a
`EclAddExperience`), le regole
(`RollDice`, `SavingThrow`, `ApplySpellEffect`, `DamagePlayer`, `DrainLevels`,
`TrainCharacter`, `CastSpell`, ...), l'interfaccia (`PrintAt`, `ChooseMenu`,
`AskYesNo`, ...), la grafica (blitter, bitplane, palette, clipping, immagini
compresse, gadget dell'interfaccia, puntatore del mouse), l'accampamento, i negozi, il
tempio e i tesori (`CampMenu`, `MemorizeMenu`, `ScribeMenu`, `ShopMenu`,
`TreasureMenu`, `VaultMenu`, `TempleMenu` e i suoi servizi, `LayOnHands`,
...), il combattimento (`CombatMainLoop`,
`BuildTurnOrder`, `PlayerCombatTurn`, `MonsterTurn`, `AiPickTarget`,
`AttackTarget`, `ResolveAttack`, `RecordAttack`, `LineOfSight`,
`FindInArea`, la mappa di combattimento, gli effetti e gli attacchi speciali
dei mostri, gli handler degli effetti dalla tabella `EffectHandlers` e
degli incantesimi dalla tabella `SpellHandlers`, uno per incantesimo:
`SpellConfusion`, `SpellSlow`, ...), la mappa e la vista
3D (`Draw3DView`, `MoveForward`, `WallType`, `SquareFlags`, `LoadWallSet`,
`DrawOverheadMap`, ...) il caricamento delle risorse e la decompressione
(archivi GLIB, Huffman per i testi, LZ, PackBits, chunky→planar: vedi
`docs/RESOURCES.md`) e il sistema (display, timer, file, tastiera,
console, audio). Gli effetti (benedizione, veleno,
cecità, ...) sono costanti `EF_*` ricavate dalla tabella dei nomi degli
effetti del gioco stesso (DATA $71FA8): `FindEffect(p1, EF_POISONED, ...)`.
Gli indirizzi dell'hunk DATA con un nome sono 978 (`tools/names.json`); nei file
`asm/data*.asm` non resta nessuna etichetta `DAT_`: quelle che nessuno usa non
sono emesse da `tools/modules.py`, e le stringhe nell'hunk di codice puntate
dai dati prendono il nome del puntatore (`TextSheStr`) o della tabella con
l'indice (`SpellNamesStr12`): orologio e tempo di riposo, tabelle per razza e
classe (dadi vita, punteggi minimi, soglie di età), registri ombra del blitter,
stato dei menu, del mouse e della musica, ... Gli script delle aree si leggono con
`tools/ecldis.py` (disassemblatore ECL, `docs/ECL.md`): da lì vengono i nomi
delle variabili di `GameVars` usate dagli script, compresi circa 260 flag
della storia (`thorne_defeated`, `kalistes_slain`, `council_mission`, ...);
i byte mai usati sono array `unused_XXX` (non resta nessun byte `unk_`).
Le variabili del personaggio lette dagli script
(`$401-$800`) sono in `docs/ECL.md`.
Quello che il gioco originale non usa mai (124 funzioni mai chiamate e 75
testi a cui nessuno arriva, resti di altri giochi della serie) è elencato in
`docs/UNUSED.md`, generato da `tools/unused.py` sul solo eseguibile originale.
Gli errori del gioco originale che il C conserva (le note "sic") sono
raccolti in `docs/BUGS.md`; `make fixed` compila `build/pod_fixed`, la
stessa versione con i bug corretti (opzione `POD_FIX_BUGS`: 38 dei 40
visibili e 32 dei 34 rari), mentre `make` resta identico all'originale;
`tools/fixtest.py` prova ogni correzione nell'emulatore 68000 (78 test:
l'originale mostra il bug, la versione corretta no).
I valori di `GameMode` sono
costanti `GM_*` (`GM_COMBAT`, `GM_EXPLORE`, `GM_CAMP`, ...).
I nomi stanno in
`tools/names.json` e valgono ovunque (C, assembler, test); quelli dati dopo
il passaggio di Ghidra vengono tradotti da `ghidra2c.py`, anche nei sorgenti
scritti a mano. Un nome uguale a una funzione dell'NDK 1.3 viene rifiutato
(con le pragma la SAS/C ne farebbe una chiamata di libreria).

## Struttura

```
asm/            sorgenti assembler generati (un file per modulo oggetto Lattice
                originale; data*.asm = l'hunk DATA nell'ordine originale)
src/            funzioni ricostruite in C89 (SAS/C 6.58, SHORTINTEGERS),
                un file per modulo del programma originale
include/        pod.h e header: tipi, strutture, chiamate AmigaOS 1.3 e un
                header di prototipi per modulo (<nome>.h)
tools/          tutta la catena di analisi e build (Python + script Ghidra)
docs/           documentazione tecnica
c_funcs.txt     funzioni prese dal C invece che dall'assembler (generato da
                tools/ghidra2c.py)
c_manual.txt    funzioni non generate: BlitStart, gli stub delle librerie OS
                e la runtime presa dalle librerie SAS/C
c_skip.txt      storico della conversione automatica: funzioni che il C
                generato non poteva sostituire (e perché); le funzioni
                scritte a mano non ne tengono conto
```

## Nomi dei file

Il programma originale era composto da moduli oggetto separati (il
linker li ha messi uno dopo l'altro); la ricostruzione li conserva: ogni
modulo è `asm/mNNNNN.asm` (NNNNN = indirizzo d'inizio) e la sua parte in C è
`src/<nome>.c`, con i prototipi in `include/<nome>.h`. I moduli originali
sono 353 (`build/modmap.json`); in `asm/` sono 352 (`build/modmap_c.json`,
scritto da `tools/modules.py`), perché le stringhe all'inizio di alcuni
moduli appartengono al modulo precedente: per questi il file assembler
comincia qualche byte dopo (per esempio il modulo `m1120a` è
`asm/m1120c.asm`), e il nome del modulo originale resta nell'intestazione
del file C. Il nome dice che cosa
c'è nel modulo: è quello della sua funzione più grande (per esempio
`check_combat_outcome`), o un nome scelto a mano quando il modulo contiene
più argomenti (`combat_outcome`, `ecl_menus`, `sound_driver`, ...); la
tabella è `tools/file_names.json`, generata da `tools/gen_file_names.py`.
L'intestazione di ogni file dice il modulo originale, l'intervallo di
indirizzi e le funzioni che contiene; `include/pod_protos.h` include tutti
gli header dei moduli. Un modulo con funzioni dai tipi incompatibili è
diviso in `<nome>.c`, `<nome>_1.c`, ...

## Catena di strumenti

1. `tools/hunkfile.py` — carica gli hunk AmigaDOS e produce un'immagine piatta
   rilocata (CODE `$010000`, DATA `$070000`, A4 = `$077FFE`).
2. `tools/disasm.py` — analisi ricorsiva con **Capstone**: funzioni, thunk ALV
   (le 539 `jmp` nell'hunk DATA generate da blink per le chiamate oltre ±32K),
   tabelle `switch` Lattice, codice morto, riferimenti small-data via A4.
3. `tools/emit.py` — sorgente Motorola riassemblabile (round trip byte-exact).
4. `tools/ghidra/*` — **Ghidra** headless: import, cross-check, firme con
   storage personalizzato (ABI Lattice `-w`: int a 16 bit), thunk ALV, chiamate
   di libreria con gli argomenti nei registri (LVO dagli FD dell'NDK 1.3),
   esportazione del decompilato. Compiler spec `68000_lattice.cspec` (int = 2 byte).
5. `tools/crosscheck.py` — confronto Capstone/Ghidra.
6. `tools/frames.py`, `tools/sigs.py` — layout dei parametri sullo stack,
   dimensione del valore di ritorno, chiamate AmigaOS.
7. `tools/modules.py` — divide in moduli per il build SAS/C.
8. `tools/ghidra2c.py` — decompilato Ghidra → C89 per SAS/C (oggi tutto il
   C è scritto a mano: riconosce le funzioni scritte a mano, scrive
   `c_funcs.txt` e traduce nei sorgenti i nomi `FUN_` dati dopo).
9. `tools/difftest.py` — **test differenziale**: esegue la funzione originale
   e quella compilata da SAS/C in un 68000 emulato (Musashi/machine68k) con la
   stessa memoria casuale, intercettando chiamate a funzioni e librerie;
   confronta valore di ritorno, sequenza di chiamate e memoria finale.
10. `tools/iterate.sh` — un giro completo della conversione automatica
    (storia): converti, compila, linka, testa; le funzioni non equivalenti
    tornavano in assembler. Per il C scritto a mano: `tools/agentcheck.sh`
    e `tools/handcheck.sh` (`docs/HANDWRITING.md`).
11. `tools/uae_hd.sh`, `tools/uae_check.py` — avvio headless in FS-UAE.
12. Controlli e generatori: `tools/globals.py` e `tools/macros.py` (una sola
    dichiarazione per variabile e per costante), `tools/gen_structs.py`
    (strutture), `tools/gen_file_names.py` (nomi dei file),
    `tools/gen_smakefile.py` (`smakefile` e `pod.lnk`), `tools/unused.py`
    (`docs/UNUSED.md`), `tools/ecldis.py` (script ECL), `tools/gcc_lint.sh`
    (GCC come secondo compilatore, solo controllo: nessun avviso),
    `tools/clang_analyze.sh` (analisi statica), `tools/fixtest.py` (test delle
    correzioni); `make check` (`tools/checkall.sh`) li esegue tutti.

## Build

Requisiti: SAS/C 6.58 installato (variabile `SASC`, default
`/home/user/dl/tools/sc`), `vamos` (amitools), Python 3 con capstone.

```bash
make -j4
```

Il risultato è `build/pod`. Con smake di SAS/C (su Amiga, o sotto vamos con
`tools/vsc smake`) lo `smakefile` produce lo stesso eseguibile, `pod`.

Build per PC (in corso, `docs/PORTING.md`): `make host` compila gli stessi
sorgenti con gcc e SDL2 in `build/host/pod` (serve `orig/pod.exe`, da cui
si generano i dati, e Python 3 con pycparser).
Per giocare la versione PC (Linux, Windows, macOS: dove mettere i file del
gioco, tasti, opzioni, pacchetti con `make dist-win` e `make dist-linux`):
`docs/PLAYING.md`.
Per il round trip byte-exact dell'originale:

```bash
make verify
```

Dettagli in `docs/BUILD.md`, `docs/CROSSCHECK.md`, `docs/DIFFTEST.md`,
`docs/HANDWRITING.md`, `docs/STRUCTURES.md`, `docs/RESOURCES.md`,
`docs/ECL.md`, `docs/UNUSED.md`, `docs/BUGS.md`.

## Test in emulatore

`tools/uae_hd.sh` avvia FS-UAE (compilato dai sorgenti 3.2.35) senza display
(Xvfb), Kickstart 1.3, A500 con 512K chip + 512K slow + 1MB fast, avvio da una
cartella HD con l'installazione su disco del gioco e il nostro eseguibile.
Il codice SAS/C non ottimizzato usa più stack del Lattice originale: la
startup-sequence di test esegue `stack 200000` (comando `Stack` preso dal
Workbench 1.3, il disco del gioco non lo contiene).
