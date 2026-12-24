# Test differenziale delle funzioni C

`tools/difftest.py` verifica che ogni funzione ricostruita in C si comporti
come la funzione originale, eseguendo entrambe in un 68000 emulato (Musashi,
modulo `machine68k` di amitools).

```bash
python3 tools/difftest.py [-n CASI] [-j PROCESSI] [-o FILE] [INDIRIZZO ...]
```

Senza indirizzi (esadecimali, come `37bd4`) prova tutte le funzioni di
`c_funcs.txt`; `-n` è il numero di casi per funzione (24 per difetto;
`tools/agentcheck.sh` e `tools/handcheck.sh` ne usano 48), `-j` il numero
di processi (4), `-o` il file dei risultati (`build/difftest.json`).
`POD_B` sceglie un altro eseguibile ricostruito al posto di `build/pod`.
Ogni funzione dà `ok`, `FAIL` (con il primo punto di differenza),
`nosym` (nessun simbolo con quel nome nell'eseguibile ricostruito) o
`ERROR` (eccezione nel test stesso). Ultimo giro completo: 1564 `ok`, 27 `nosym`, 3 `FAIL`
(`CreateStdIO`, `DeleteStdIO`, `DeleteExtIO`, sostituite da quelle di
amiga.lib: il perché è nel `README.md`); con 120 casi (in quattro parti)
lo stesso risultato. `FindInArea`, `QuitGame`, `RunExitHandlers`,
`DumpResourceGroups`, `GlibInsertItem`, `GlibDeleteItem`,
`GlibResizeItem`, `CampFix` e `MakeHuffmanTable` passano con gli ingressi
che il gioco produce (regole di dominio: in fondo a questo file).

## Test delle correzioni (`tools/fixtest.py`)

`tools/fixtest.py` prova le correzioni di `POD_FIX_BUGS` (`docs/BUGS.md`)
con lo stesso emulatore e lo stesso caricatore di `tools/difftest.py`:

```bash
make && make fixed
python3 -I tools/fixtest.py [-v] [-b] [NOME ...]
```

Ogni test prepara lo stato che fa scattare un bug (personaggi, oggetti,
effetti, variabili globali, con le strutture di `tools/structs.json`),
chiama la funzione nell'originale e in `build/pod_fixed` e controlla che
l'originale mostri il bug descritto e la versione corretta il
comportamento voluto; dove c'è, anche che il caso normale non cambi.
L'originale è `orig/pod.exe` (i registri lasciati dal chiamante sono
quelli del codice originale); con `-b` è `build/pod`. Le chiamate alle
altre funzioni del gioco sono intercettate: il test dà i risultati che
servono (i tiri di `RollDice`, le letture dei file, le scelte dei menu)
oppure lascia girare quelle semplici (`FindEffect`, `MoveMem`,
`ExperienceForLevel`, ...). Stampa `PASS`/`FAIL` con una riga per test
ed esce con 1 se un test fallisce; `-v` mostra i valori visti e le
correzioni non provate, con il motivo. Ultimo giro: 78 test, tutti
`PASS`, con `orig/pod.exe` e con `-b`.

## Come funziona

* **A** = `orig/pod.exe` (codice a `$600000`), **B** = `build/pod` (codice a
  `$700000`). Il DATA di B è caricato in modo che ogni globale originale stia
  allo **stesso indirizzo** che in A (`$7xxxx`); le stringhe dei moduli C
  stanno subito prima.
* Per ogni caso entrambe le macchine ricevono la stessa
  memoria casuale:
  * l'hunk DATA iniziale dell'originale, con il BSS riempito di valori piccoli
    e di puntatori validi;
  * uno heap di 2 MB in cui molte longword sono puntatori validi allo heap
    stesso (così le liste concatenate restano in RAM);
  * argomenti casuali secondo il layout dei parametri (`build/frames.json`).
* Ogni chiamata a un'altra funzione del gioco è **intercettata**: viene
  registrata con i suoi argomenti e riceve un risultato fittizio
  deterministico. Le basi delle librerie AmigaOS puntano a una zona finta:
  ogni `jsr -n(a6)` è registrata con D0/D1/A0/A1.
* Gli helper del runtime (moltiplicazioni/divisioni a 32 bit di Lattice e
  SAS/C) vengono eseguiti, non intercettati.

## Confronto

Una funzione passa se in tutti i casi coincidono:

1. la sequenza di chiamate (funzione + argomenti) e di chiamate di libreria;
2. il valore di ritorno, mascherato alla sua dimensione;
3. la memoria finale (DATA, heap, area degli argomenti).

Normalizzazioni necessarie perché le due versioni sono compilate diversamente:

* puntatori alle variabili locali del chiamante (`&local`) → `STK`; la
  chiamata intercettata scrive un valore deterministico in quella posizione
  (simula un parametro di uscita);
* puntatori a stringhe/tabelle nell'hunk CODE o a letterali C → confronto
  del contenuto puntato;
* puntatori a funzioni → nome della funzione;
* i puntatori a codice memorizzati nel DATA (tabelle, thunk ALV) sono esclusi
  dal confronto di memoria;
* un accesso fuori RAM (puntatore casuale) chiude la parte confrontabile del
  caso: deve avvenire nello stesso punto in A e in B.

## Limiti noti

* Le attese attive su variabili cambiate dagli interrupt non sono
  osservabili (entrambe le versioni vanno in timeout); per questo il C
  generato da Ghidra, quando c'era, dichiarava `volatile` tutti i globali.
* Il consumo di stack non è confrontato: il codice SAS/C non ottimizzato usa
  più stack del Lattice originale; il test in emulatore usa `stack 200000`.
* Il comportamento temporale (vblank, blitter) non è modellato: l'ultima
  verifica è l'avvio in FS-UAE (`tools/uae_check.py`, `tools/bisect_uae.py`).

## Storia: problemi trovati e regole aggiunte

Le sezioni che seguono sono la cronaca dei giri di correzione, in ordine:
prima della conversione automatica del C generato da Ghidra (le regole
"del convertitore" riguardano `tools/ghidra2c.py`), poi della riscrittura
a mano. Le regole del test descritte qui sono in genere ancora attive in
`tools/difftest.py`; i nomi dei file e lo stato delle funzioni sono quelli
di allora.

### Errori trovati solo in emulatore (e regole aggiunte al convertitore)

La bisezione in FS-UAE (`tools/bisect_uae.py`, `tools/bisect_loop.sh`) ha
trovato classi di errori che il test differenziale per costruzione non vede.
Ognuna è diventata una regola automatica:

| Problema | Esempio | Rimedio |
|---|---|---|
| Parametri letti con `movem.l 4(sp),a0-a1` non riconosciuti → chiamate troncate | `strcpy` Lattice `$5AB68` | `tools/frames.py` conta le letture MOVEM |
| Funzioni con `link a6` (codice scritto a mano) senza parametri | `$557AA` | frame pointer generico |
| Buffer locale dimensionato da Ghidra sugli accessi visti, poi traboccato | nome file in `$3084E` | margine di 64 byte su ogni array locale |
| Struttura sullo stack riempita da una funzione chiamata, spezzata da Ghidra in variabili separate | `$5050C`, `$50890` | queste funzioni restano in assembler |
| Indirizzo di un oggetto del DATA scritto come costante numerica | tavolozza `$7398C` in `$53D88` (schermo nero) | ogni costante nell'intervallo DATA diventa `&simbolo` |
| Campo che coincide con un puntatore a codice rilocato | `SpellTable[0]` | nel test B usa gli stessi puntatori di A |

Il test differenziale allinea il DATA agli indirizzi originali, perciò non può
accorgersi di indirizzi assoluti cablati: per questo il convertitore li
elimina tutti in modo sistematico.

### Correzioni dal giro sui "chiamate diverse"

| Problema | Rimedio |
|---|---|
| Ghidra stampa l'estensione con segno di un oggetto `undefined1/2` come `(int)x`: in C, con `x` dichiarato `UBYTE`, diventa senza segno (`0xBE` → `0x00BE` invece di `0xFFBE`) | il convertitore rende esplicita l'estensione: `(WORD)(BYTE)x` / `(UWORD)(UBYTE)x` |
| Indirizzo di una stringa nell'hunk CODE senza etichetta (anche a indirizzo dispari) scritto come costante | anche queste costanti diventano simboli (`LAB_xxxxx`, `__far`) |
| Tester: puntatori al codice originale nel run B, thunk ALV passati come puntatori a funzione, frame SAS/C più profondi, puntatori dentro gli argomenti variadici | normalizzati come gli argomenti fissi |

### Gruppi residui (giro successivo)

| Problema | Rimedio |
|---|---|
| La ricomposizione `(WORD)(x>>16),(WORD)x → (LONG)x` veniva applicata a tutte le chiamate, togliendo un argomento a funzioni con due parametri word | limitata agli argomenti delle funzioni variadiche |
| Indirizzo di stringa costruito da Ghidra con `CONCAT22(hi, lo)` di due costanti separate | queste funzioni restano in assembler |
| Tester: registri non usati da una funzione OS confrontati comunque | solo i registri dichiarati nell'FD dell'NDK 1.3 |
| Tester: puntatore a funzione passato tramite un ALV generato da slink | l'ALV è seguito fino alla funzione |
| Tester: parametro di uscita `char` (indirizzo dispari in Lattice, pari in SAS/C) | il valore simulato ha i due byte uguali |

Restano casi singoli o dovuti a input casuali fuori dominio (es. indice di una
tabella locale da 32 byte preso da un byte casuale fino a 255): la differenza
riguarda solo letture oltre la fine della tabella.

### Giro delle strutture (tipi dei parametri e dei globali)

| Problema | Rimedio |
|---|---|
| L'inferenza dei tipi (`tools/infer_types.py`) votava `Item *` per il buffer di `strcpy`/`memset`/`memcpy` e per gli argomenti delle `printf`: Ghidra tipava allora i buffer locali come `Item` e la SAS/C riservava 72 byte dove la funzione ne azzera 96 (`$2C6F0`) | le funzioni variadiche non votano; stringhe, buffer locali, costanti e indirizzi del DATA votano contro; i tipi precedenti restano solo se non contraddetti |
| Struct locali per valore: stesso rischio di trabocco degli array | dichiarate in una `union` con 64 byte di margine; gli array di struct sullo stack restano in assembler |
| Controllo di boot: lo scatto a 60 s cadeva a volte in una dissolvenza dell'intro (pochi colori) e dava falsi colpevoli alla bisezione, perché l'emulatore va in tempo reale e il carico della macchina cambia i tempi | uno scatto ogni 10 s: nessuno deve mostrare il Guru, almeno uno deve essere un'immagine |
| La bisezione interrotta lasciava in `c_skip.txt` l'elenco temporaneo | `bisect_uae.py` ripristina il file anche su SIGTERM |
| Una funzione del gioco chiamata `TextLength` (come la funzione di `graphics.library`): con le pragma dell'NDK la SAS/C compilava le sue chiamate come chiamate di libreria | `ghidra2c.py` rifiuta i nomi delle funzioni dell'NDK 1.3 |
| Parametri non tipati perché i chiamanti non passano espressioni tipate | propagazione all'indietro: un parametro convertito da Ghidra a un solo tipo di struct (perché passato a un parametro tipato) prende quel tipo |
| Un globale con un nome (etichetta in Ghidra) ma senza tipo resta `undefined` per il decompilatore, che smette di dedurne il segno dal codice: `PartyX` passato come `$00C1` invece di `$FFC1`, `p1 < ClipTop` confrontato senza segno | in Ghidra solo i globali con un tipo esplicito ricevono l'etichetta; gli altri restano `DAT_xxxxx` e prendono il nome solo nel C (`ghidra2c.py`); l'estensione di segno esplicita vale anche per i nomi |
| Funzione passata come callback (`ReadFontFile`): una volta rinominata era dichiarata come variabile | le funzioni si riconoscono per indirizzo, non dal prefisso `FUN_` |
| Altri nomi di funzioni dell'NDK (`AddGadget`, `DrawImage` di intuition) | rifiutati dal controllo dei nomi, rinominati (`AddUiGadget`, `DrawPicture`) |

### Giro "funzioni rimanenti"

| Problema | Rimedio |
|---|---|
| Valore di ritorno dichiarato `char` ma letto come word da una parte dei chiamanti (`EclEvalOperand`: `moveq #0,d0` + `move.b`, oppure la word di `EclReadVar`): Ghidra mostrava `extraout_var` nei chiamanti | `sigs.py`: un byte caricato dopo `moveq #0,d0` vale 32 bit; se la funzione garantisce il valore più largo letto da qualche chiamante, vale quello |
| Funzioni chiamate con un numero diverso di argomenti (`GadgetMessage` con 2, 3 o 4 word, `LoadResourcePalette`): Ghidra riempiva quelli mancanti con `unaff_D2` | `sigs.py`: se i chiamanti tolgono dallo stack quantità diverse, la funzione è variadica e la parte fissa è quella comune |
| Accessi parziali di Ghidra `x._O_S_` (es. `p1._1_1_ = 0`: il byte basso di un parametro word) | `ghidra2c.py`: `(*(UBYTE *)((UBYTE *)&p1 + 1))`; l'offset è in memoria (big-endian), verificato sull'assembler |

### Giro "slot degli argomenti, aritmetica della runtime"

* **Slot degli argomenti non confrontati.** Il codice originale (C
  compilato da Lattice) scrive a volte nei propri parametri, per esempio
  restringendo un argomento byte sul posto; SAS/C tiene il valore in un
  registro. Dopo il ritorno il chiamante toglie gli argomenti dallo stack
  senza rileggerli, quindi la differenza non è osservabile: il test non
  confronta più quell'area. Così sono entrate funzioni come `PrintAt`,
  `PrintTextBox`, `CanMove`, `SquareFlags`, `ExpireEffects`.
* **Routine aritmetiche con argomenti nei registri.** Le divisioni, i
  resti e le moltiplicazioni a 32 bit passano da `LongDivS`, `LongModS`,
  `LongDivU`, `LongModU`, `LongMul` (argomenti in D0/D1). `tools/sigs.py` le
  dichiara a Ghidra con gli argomenti nei registri (righe `LIBFN` di
  `build/ghidra_apply.txt`) e `tools/ghidra2c.py` trasforma le chiamate in
  operatori C (`/`, `%`, `*`), che SAS/C compila con le proprie routine.
  Prima Ghidra mostrava le chiamate senza operandi.
* **Errori di compilazione risolti nel convertitore:** chiamate attraverso
  un globale che contiene un indirizzo di codice (cast a puntatore a
  funzione), funzioni usate come valore senza prototipo (dichiarate nel
  file), variabili `xRam` lette con la dimensione che hanno nei dati,
  costanti che Ghidra prendeva per indirizzi fuori dal programma, confronti
  con il puntatore nullo, cast a `GameVars *` (che è anche il nome della
  variabile), `sbyte`/`int3`.
* **Registri custom (`$DFFxxx`) lasciati in assembler:** Ghidra non dà in
  modo affidabile la dimensione dell'accesso (un `btst.b` su DMACONR, le
  scritture a 32 bit su BLTCON0/1), quindi le funzioni del blitter e del
  suono che li toccano restano in assembler.
* **I moduli dati esportano `SysBase`, `DOSBase`, `GfxBase`,
  `IntuitionBase`** quando il C li usa: altrimenti slink prende la versione
  auto-open di scs.lib, con il codice di avvio della libreria, e i dati si
  spostano di 44 byte.

### Argomenti variabili contati dal formato

Le parole che il test leggeva come argomenti variabili di `PrintAt` & co.
venivano dal numero di byte che il chiamante toglie dallo stack dopo la
chiamata; ma sia Lattice sia SAS/C tolgono a volte in un colpo solo gli
argomenti di più chiamate, e le parole in più sono memoria del chiamante
(diversa fra le due versioni). Ora, quando l'ultimo argomento fisso è una
stringa, il test conta gli argomenti dal formato (`%d`/`%c`/`%x` = 2 byte
con gli int a 16 bit, `%ld`/`%s` = 4, `*` = 2) e confronta esattamente
quelli (`VAF` nel log). Sono entrate 16 funzioni (`ShowFunds`,
`PrintTitleCredits`, `ShowLoadingMessage`, `ShowCombatResults`,
`InputString`, `PrintMessageV`, ...). Quando il formato è un buffer sullo
stack riempito da una funzione intercettata il contenuto non è noto e resta
il vecchio criterio.

### Salti attraverso puntatori casuali, budget di passi

* **Salti in memoria bassa o nello heap.** Alcune funzioni chiamano un
  puntatore a funzione letto da una struttura (callback delle liste, dei
  gadget, degli handler). Con la memoria casuale del test il puntatore vale
  spesso un numero piccolo: le due versioni saltavano in memoria bassa,
  eseguivano byte a zero e finivano in posti diversi secondo la disposizione
  della memoria della singola esecuzione. Ora un salto sotto `$10000` o
  nello heap chiude la parte confrontabile come un errore di accesso.
* **Budget di passi.** La versione SAS/C non è ottimizzata e può eseguire
  molte più istruzioni dell'originale: ha un limite quattro volte più alto.
  Se è l'originale ad andare in timeout (ciclo infinito sui dati casuali),
  la versione C si confronta fino allo stesso punto della sequenza di
  chiamate.
* Sono entrate 21 funzioni, fra cui `RunEcl`, `AdventureLoop`, `RollDice`,
  `RollAbilityScores`, `CampFix`, `UnpackBits`, `SetMem`, `LzwDecode`,
  `FadePalette`, `GetKey`, `ResizeResourceGroup`.

### Parte bassa delle variabili globali, puntatori spezzati

* **`(byte)X` di una variabile più larga.** Ghidra scrive `(byte)X` per il
  byte basso di una variabile di 2 o 4 byte (SUBPIECE), cioè l'ultimo byte
  in ordine big-endian; ma l'`extern` del file C può dichiarare `X` con la
  dimensione di quell'accesso, e allora `(UBYTE)X` leggeva il primo byte.
  Ora il convertitore scrive l'accesso esplicito,
  `(*(UBYTE *)((UBYTE *)&X + 1))`, corretto qualunque sia la dichiarazione.
  Esempio: l'originale controlla `btst #1,$76AD3` (byte basso di
  `DamageType`) e il C leggeva `$76AD2`. Il test differenziale non se ne
  era accorto in tutti i casi (dipende dai dati casuali): la regola ha
  corretto anche funzioni che passavano già.
* **Puntatori spezzati nelle chiamate variadiche.** Ghidra tipizza gli
  argomenti variabili come word e mostra un puntatore spinto con `pea` come
  due word (`1, 0x468a` per `$1468A`): il C passava l'indirizzo
  dell'originale, sbagliato nel programma ricostruito. Il confronto esatto
  degli argomenti contati dal formato (`VAF`) l'ha scoperto (funzioni come
  `CombatMove`, `JournalWordCheck` sono tornate in assembler); ora il
  convertitore ricompone la coppia quando forma l'indirizzo di
  un'etichetta del programma.
* **Salti fuori dal codice.** Un salto sotto `$600000` (dove il test non
  carica codice), esclusa l'area DATA con i thunk ALV, chiude la parte
  confrontabile come un errore di accesso.

### Registri custom, puntatori a funzione nelle tabelle

* **Registri custom (`$DFFxxx`).** La dimensione di ogni accesso viene
  dalle istruzioni della funzione che indirizzano il registro in modo
  assoluto (Capstone dà il suffisso `.b`/`.w`/`.l`): `btst.b #6,$dff002`
  diventa `(*(volatile UBYTE *)0xdff002) & 0x40`. `&DAT_dffxxx` è solo
  l'indirizzo. `BlitStart`, che carica tutti i registri del blitter
  attraverso un registro indirizzo con scritture a 32 bit, è scritta a mano
  (`src/blit_start.c`). Sono entrate `BlitStart`, `BlitPatternRows`,
  `BlitTestOverlap`, `SoundStopAll`, `SoundTone`.
* **Puntatori a funzione scritti in memoria.** Quando la funzione riempie
  una tabella di handler, l'originale scrive indirizzi del proprio codice e
  la versione C i suoi: il test li considera uguali quando indicano la
  stessa funzione.

### Immagini di codice in entrambe le memorie, thunk, timeout

* **Puntatori casuali che cadono in un'immagine di codice.** Con gli
  indirizzi a 24 bit, un puntatore casuale (per esempio `GameVars =
  $0C740005`) può cadere nel codice della versione SAS/C, caricato solo
  nella memoria di B: le due esecuzioni leggevano byte diversi. Ora le
  immagini di codice (e i letterali di B) sono caricate in tutte e due le
  memorie.
* **Thunk ALV.** Un puntatore a funzione scritto da B può essere l'indirizzo
  di un thunk `jmp` creato da slink: il test lo segue per sapere quale
  funzione indica.
* **Timeout dell'originale, errore di B.** Se l'originale finisce in un
  ciclo infinito sui dati casuali e la versione C, con più passi a
  disposizione, arriva a un errore di accesso, il confronto si ferma al
  punto raggiunto dall'originale.

### Registri non inizializzati (`unaff_`)

Ghidra chiama `unaff_D2b` (e simili) un registro callee-saved letto prima di
essere scritto su qualche percorso: quasi sempre è una variabile locale
assegnata solo dove serve (in `IsBackstab` il tipo dell'arma viene letto
solo se l'arma c'è). Il convertitore ora tiene queste funzioni (la
variabile diventa un locale) e scarta solo `unaff_` di D0/D1 (un valore
passato in un registro di lavoro) e di A4-A7; il test differenziale, con i
registri iniziali casuali, scopre le funzioni che dipendono davvero dal
valore del chiamante.

### Giro dell'unione dei moduli scritti a mano

Unendo i rami della riscrittura a mano, il test è stato esteso con altre
regole, tutte simmetriche (valgono allo stesso modo per l'originale e per
la versione C):

* **Parametri non spinti.** Se dopo la chiamata il chiamante toglie dallo
  stack meno byte di quelli che la funzione chiamata legge (`addq`/`lea`
  subito dopo il `jsr`), le parole in più sono resti dello stack del
  chiamante: non vengono confrontate, da nessuna delle due parti.
* **Variadiche per uso.** `GadgetMessage(indice, messaggio, ...)` legge solo
  le parole che il messaggio richiede: il test la tratta come variadica
  (`VARIADIC_BY_USE`), contando gli argomenti dallo stack tolto dal
  chiamante.
* **Puntatori nell'altra immagine.** Ognuna delle due memorie contiene
  anche il codice dell'altra versione; un puntatore casuale che cade nel
  codice di B viene confrontato per contenuto (o per nome di funzione)
  anche nell'esecuzione dell'originale.
* **Argomenti variabili e errori.** La regola "l'ultimo elemento contato
  dallo stack tolto può essere tagliato" vale anche quando l'esecuzione
  finisce in un errore di accesso.
* **Dopo un timeout non conta niente.** Gli eventi registrati dopo il
  timeout (errori della CPU fermata a metà) vengono scartati.
* **Timeout della versione C.** Se è la versione C a finire i passi mentre
  l'originale arriva a un errore, il confronto si ferma al punto raggiunto
  dalla versione C. `MoveMemLong` ha 16 volte i passi dell'originale invece
  di 4: l'originale copia 32 byte per istruzione con `movem.l`.
* `DIFFTEST_DUMP=indirizzo:caso` stampa gli eventi dei due lati, uno per
  riga, con le differenze segnate.

Altre regole aggiunte nello stesso giro:

* **Thunk ALV protetti.** Una scrittura attraverso un puntatore casuale può
  cadere su un thunk `jmp` dell'originale (nell'hunk DATA) e non sulla
  versione C, che ha i thunk altrove: le chiamate attraverso i thunk
  dell'originale usano la destinazione letta al caricamento.
* **Ingressi raggiunti in sequenza.** Un indirizzo che il database considera
  inizio di funzione ma che si raggiunge proseguendo dall'istruzione
  precedente (non con `jsr`/`bsr`) è un'etichetta interna: non viene
  intercettato come chiamata (`MergePlanes4`).
* **Argomenti di `GadgetMessage` dal messaggio** (`GADGET_MSG_ARGS`) e
  `FormatCore` variadica dopo i quattro argomenti fissi.
* **Formato in un buffer dello stack.** Se la stringa di formato è un buffer
  del chiamante che la funzione chiamata (emulata) non ha mai riempito, gli
  argomenti variabili non si confrontano.
* **Argomenti variabili per elemento.** Con il formato noto, gli argomenti
  variabili si separano elemento per elemento (2 o 4 byte), così un
  puntatore ai dati non viene letto a cavallo di due elementi.
* **Parametri di uscita.** L'emulazione del parametro di uscita non scrive
  sopra l'indirizzo di ritorno della funzione provata né oltre la cima
  dello stack, e non scrive per le funzioni che leggono soltanto
  (`INPUT_ONLY`: `PutScreenBlock`). I puntatori fino a 64 KB sopra la cima
  dello stack valgono come puntatori allo stack.

### Driver musicale: argomenti nei registri, audio.device

Le funzioni del driver musicale (`src/sound_voices.c`, `src/sound_driver_init.c`)
erano allora assembler scritto a mano con gli argomenti nei registri (oggi
sono in C, con `__asm` e `register __dN/__aN`). Regole
aggiunte, tutte simmetriche (stessi valori nelle due esecuzioni):

* **Dominio degli argomenti nei registri (`REG_ARGS`).** I registri
  casuali (indirizzi dello heap) sono fuori dal dominio di queste funzioni:
  un numero di canale audio `$2xxxxx` indicizza la tabella delle voci a
  megabyte di distanza. Per le funzioni elencate, dopo i registri casuali
  il test assegna a certi registri un valore in un intervallo (`(lo, hi)`)
  oppure un puntatore allo heap con alcuni byte scelti fra valori dati
  (`('ptr', {offset: scelte})`): lo stato della voce per
  `SndUpdateVoice`, il controller del messaggio per `SndControlChange`.
  Il generatore è inizializzato dal caso.
* **Base di audio.device.** Il driver chiama `BeginIO` attraverso la base
  del device che tiene in `SndAudioDevice` (`$74886`): ora è una base finta
  come quelle delle librerie (`audio`, `BeginIO` = -30 con la richiesta in
  A1), così la chiamata viene registrata invece di saltare a un indirizzo
  casuale e chiudere il caso.
* **Campi delle basi finte (`LIBFIELDS`).** `SndInit` legge `lib_Version`,
  `VBlankFrequency` ed `ex_EClockFrequency` di exec, `DisplayFlags` di
  graphics, e `SndStopChannel` la versione di audio.device: questi campi
  hanno valori plausibili, alternati con la parità del caso (V34/PAL/50 Hz
  e V37/NTSC/60 Hz; audio.device V37 o V36).
* **Valore restituito non letto (`RET_SIZE`).** `SndStopChannel` lascia in
  D0 quello che restituisce `BeginIO`; nessun chiamante lo legge, quindi
  non si confronta.
* Le divisioni per zero (velocità del vblank o tempo di portamento a zero
  nei dati casuali) fanno scattare l'eccezione in tutte e due le versioni
  (la routine di divisione di SAS/C usa `divu`): il caso finisce con un
  errore di accesso nello stesso punto della sequenza di eventi.

### Driver musicale: stato iniziale, puntatori allo stack in memoria

Regole aggiunte con `src/sound_driver.c` (modulo m5bcb0), simmetriche:

* **Dati iniziali a zero (`ZERO_DATA`).** Lo stato del driver (strumenti,
  voci, canali, partiture, variabili del lettore: `$73FB8-$7481A`; memoria
  del driver, richieste, campioni degli strumenti: `$7486E-$7498A`) sta
  nell'hunk DATA inizializzato, ma nel file è tutto a zero: con la memoria
  del file il test provava sempre lo stesso stato vuoto (nessuna voce,
  nessuna partitura). Ora queste zone sono riempite come il BSS, con un
  generatore a parte (il resto della memoria non cambia). Le parole
  casuali che, come metà alta di un puntatore, lo farebbero cadere in
  un'immagine di codice (`$60xxxx-$7Fxxxx`) vengono riestratte: una
  scrittura attraverso quel puntatore cambierebbe il codice eseguito da B
  ma solo la copia inerte nella memoria di A.
* **audio.device chiuso un caso su quattro.** La base finta di
  audio.device (`LIBBASE`) è scritta dopo; nei casi con seme `% 4 == 3`
  `SndAudioDevice` vale NULL, così `SndStart` apre il device (altrimenti
  ritornerebbe sempre subito).
* **Puntatori allo stack rimasti in memoria.** Una funzione può lasciare in
  memoria l'indirizzo di una sua variabile locale (`SndStart` mette nella
  richiesta di `OpenDevice` la mappa dei canali, che sta sullo stack): i
  frame di Lattice e SAS/C sono diversi, quindi nel confronto della memoria
  due longword che in A e in B sono entrambe indirizzi dello stack valgono
  uguali (come `STK` negli argomenti), anche a un indirizzo dispari.

### Giro della runtime Lattice

* **Funzioni di supporto di exec prese da `amiga.lib`.** `CreatePort`,
  `DeletePort`, `CreateStdIO`, `DeleteStdIO`, `CreateExtIO`, `DeleteExtIO`
  e `NewList` della runtime originale (`EXEC_SUPPORT`) sono intercettate
  come le funzioni del gioco, nei due lati: la build le prende da
  `amiga.lib`, che le implementa diversamente (segna porte e richieste
  prima di liberarle; con puntatori casuali che si sovrappongono le
  differenze si vedono negli argomenti di `FreeMem`). Così si confronta la
  funzione provata e non le due librerie (`CloseConsole`).
* **`jsr d16(a6)` fuori dalle librerie emulate.** Una chiamata di libreria
  attraverso una base che non è una delle librerie finte (`DoBeginIO`
  chiama `BeginIO` attraverso l'`io_Device` di una richiesta casuale)
  finisce la parte confrontabile come un accesso fuori RAM: il codice che
  si troverebbe lì dipende dalla disposizione della memoria.

### Giro delle ultime funzioni rimaste in assembler

Regole aggiunte (tutte simmetriche: valgono allo stesso modo per le due
esecuzioni):

* **Etichette di codice con un nome.** Un puntatore a codice scritto in
  memoria che non indica l'inizio di una funzione ma un'etichetta con un
  nome in `tools/names.json` (per esempio il solo `rts` dopo
  `CharmedEffect`, `CharmedEffectTail`, che `InstallEffectHandlers` mette
  nella tabella dei gestori) si confronta per nome: in A l'indirizzo
  originale, in B il simbolo con lo stesso nome.
* **Ingresso vero prima di quello del disassemblatore** (`TRUE_ENTRY`).
  `PotionOfHealing` e `PotionOfExtraHealing` cominciano 6 byte prima
  dell'indirizzo del database (le prime due `push` sono in fondo al modulo
  precedente, ed è quell'indirizzo che la tabella dei gestori contiene):
  l'originale viene eseguito da lì, e quell'indirizzo indica la funzione.
* **Routine della runtime sostituite da amiga.lib** (`REPLACED_RUNTIME`).
  `DeleteStdIO`/`DeleteExtIO` dell'originale e quelle di amiga.lib
  scrivono -1 in campi diversi della richiesta che liberano, poi
  `FreeMem`; `DeletePort` di amiga.lib legge ExecBase dall'indirizzo 4
  (l'originale da `SysBase`), che una scrittura attraverso un puntatore
  casuale in memoria bassa può cambiare: sono intercettate come le funzioni del gioco in tutte e due
  le esecuzioni (in A la routine originale, in B quella di amiga.lib).
  Così sono entrate `CloseInput` e `ShutdownSystem`.
* **`GadgetBroadcast` variadica per uso**, come `GadgetMessage`: le due
  parole dopo il messaggio vanno ai gestori dei gadget, che leggono solo
  quelle che il messaggio richiede (`GADGET_MSG_ARGS`); `EndGadgets`
  spinge solo i primi tre argomenti.
* **Valore restituito che punta al codice o a un letterale**: se i due
  valori differiscono si confronta ciò a cui puntano (`GetProgramArg`
  restituisce un testo vuoto del proprio modulo).

Tre regole hanno spiegato le ultime differenze "da analizzare":

* **Limite di cicli = timeout.** Oltre al limite di passi, ogni esecuzione
  ha un limite di cicli della CPU (`execute` a blocchi); finiva senza
  lasciare traccia, e la memoria veniva confrontata a metà lavoro. Ora è
  registrato come un timeout. Le `movem.l` dell'originale costano molti
  cicli per istruzione: `ScrollPlanes` (65536 righe con un numero di righe
  0) si fermava lì mentre la versione C, con meno cicli per passo,
  andava più avanti. Era anche la causa di `MoveMemLong`.
* **Ritorno a un indirizzo sbagliato.** Se la funzione provata ritorna
  (lo stack sale sopra il punto d'ingresso) ma non al chiamante, perché un
  trabocco sui dati casuali ha riscritto il suo indirizzo di ritorno, la
  parte confrontabile si chiude come per un errore di accesso: dove arriva
  dipende dalla disposizione del frame. `CheckOldAge`: `FormatText`
  intercettata restituisce un puntatore fittizio e `strcpy` copia una
  stringa lunga nel buffer di 41 byte.
* **Indirizzi a 24 bit nei salti.** Il controllo dei salti fuori dal codice
  usa i 24 bit bassi del PC: un puntatore casuale come `$2D5F0000` (cioè
  `$5F0000`) eseguiva memoria vuota fino a `$600000`, l'inizio del codice
  originale, e quindi il suo codice di avvio. `FullyRestoreParty`: la
  chiamata attraverso `SpellHandlers` con la tabella casuale.

### Unione dei rami rt, s1, s2, gm

* Il controllo `jsr d16(a6)` legge l'istruzione all'indirizzo precedente
  solo se è dentro la RAM emulata: con i salti a 24 bit (`pc & 0xffffff`)
  il `pc` precedente può essere un valore a 32 bit fuori dalla memoria, e
  la lettura faceva fallire il test con `MemoryError` (22 funzioni).
* Con il driver audio tutto in C, il bit del canale nelle richieste di
  audio.device (`CHANNEL_BIT` in `include/pod_shared.h`) segue l'originale
  anche per i numeri di canale casuali del test: `LSL.L` conta modulo 64,
  quindi i canali 32..63 non danno nessun bit.

### Salto alla base di una libreria

Un puntatore a funzione casuale può essere uguale alla base di una delle
librerie finte (offset 0): lì non c'è nessuna funzione della libreria, e i
"registri degli argomenti" che il test registrerebbe sono quelli lasciati
dal codice eseguito prima, che cambiano tra Lattice e SAS/C. Il caso
finisce come un salto nella memoria casuale (`('fault', 'jump')`), in
tutte e due le esecuzioni (`WaitGadgetEvent`, `UpdateGadgetPointer`).

### Dominio degli ingressi delle ultime sei funzioni

Sei funzioni scritte a mano differivano solo perché, sugli ingressi
casuali, anche l'originale legge una variabile locale mai assegnata o
scrive oltre un array locale. Per ognuna i chiamanti (in `src/`, in `asm/`
e nell'originale) dicono quali ingressi il gioco produce davvero; il test
ora prende gli ingressi solo da lì. Il confronto non cambia: le regole
restringono soltanto gli ingressi, e valgono allo stesso modo per le due
esecuzioni (generatore inizializzato dal caso).

* **`DOMAIN`**: una funzione per indirizzo, chiamata dopo l'estrazione
  della memoria e degli argomenti, che riscrive gli argomenti e la memoria
  di partenza.
* **`RUN_CALLEES`**: funzioni chiamate che vengono eseguite invece di
  ricevere un risultato fittizio; la chiamata resta registrata e
  confrontata, con le chiamate che fa a sua volta.
* **`OUT_WORD`**: per un parametro d'uscita di una funzione intercettata,
  il valore emulato resta dentro un limite (il solito numero modulo il
  limite, scritto come word).

| Funzione | Dominio | Da dove viene |
|---|---|---|
| `GlibInsertItem` | gruppo 0..47 con un archivio GLIB vero (0..256 voci), indice 0, oppure 1 se l'archivio ha almeno una voce; dimensione 0 | `LoadPicture` inserisce la voce 0 nell'archivio appena creato e poi la 1; `CreateEmptyPicture` la voce 0 quante volte vuole; la dimensione è sempre 0 |
| `GlibResizeItem` | gruppo con un archivio GLIB vero (1..256 voci), indice di una voce esistente (sotto 256); nuova dimensione casuale | `CopyGlibEntry` (una voce dell'immagine di destinazione, un byte), `GlibReadItem` (la voce che legge: 0 da `LoadPicture`) |
| `GlibDeleteItem` | come `GlibResizeItem` | nessun chiamante (`docs/UNUSED.md`): l'indice che il suo stesso controllo accetta, 0 <= indice < voci |
| `DumpResourceGroups` | `ResourceGroupCount` 0..48; ogni voce di `ResourceIndex` è `NO_GROUP` o un gruppo in uso | `EnsureFarMemory`; `SetupResourceGroup` libera un gruppo prima di aggiungere il 49°, solo lei scrive un gruppo in `ResourceIndex`, gli altri scrivono `NO_GROUP` |
| `FindInArea` | `LineOfSight` (intercettata) dà una distanza sotto 123 | una linea fra due caselle della mappa di 50 x 25 (`InFrontArc` scarta le altre) è lunga al massimo 2 * 49 + 24 = 122 mezze caselle: un combattente visto è sempre più vicino di 255 e la coppia di caselle migliore è sempre assegnata prima dell'uso; i registri D6/D7 del chiamante non contano più |
| `QuitGame` | `ExitHandlerList` e `ExitCleanupHook` NULL | nessuna istruzione del programma li scrive (BSS) |

Per le tre funzioni GLIB il gruppo punta a un archivio costruito nello
heap (intestazione con `GLIB`, numero di voci, tabella degli offset
crescenti) e `ResourceAddr`, `GlibCount`, `GlibEntrySize`, `MoveMem`,
`MoveMemLong` vengono eseguite (`RUN_CALLEES`): con i risultati fittizi
l'intestazione copiata nella variabile locale non era quella
dell'archivio, e il numero di voci del ciclo non aveva niente a che fare
con quello controllato da `GlibCount` (con le voci lette a zero
`GlibResizeItem` non assegnava mai la posizione della modifica).

Dentro questo dominio le sei funzioni passano (`ok` con 48 e con 200
casi); fuori differiscono come prima: un indice oltre le voci (le GLIB),
un gruppo oltre il 47° o un numero di gruppo casuale (`DumpResourceGroups`,
che scrive oltre `listed[]` sopra il proprio parametro o l'indirizzo di
ritorno), una distanza di 255 o più (`FindInArea` usa D6/D7 del
chiamante come indici dei suoi array locali), un gestore d'uscita preso
dalla memoria casuale (`QuitGame`). Non è emersa nessuna differenza vera.

### Giro con 120 casi

Con 120 casi per funzione (invece dei soliti 48) tre funzioni davano
differenze sempre nello stesso caso; nessuna era una differenza vera della
ricostruzione in C, tutte venivano dal test:

* **`CampFix`: gestore d'incantesimo preso dalla memoria casuale.**
  `CampFix` chiama `SpellHandlers[SP_RESTORATION]` senza argomenti; la
  tabella è BSS, e nel caso 115 la voce valeva `$70006`, un thunk ALV che
  salta a `SetPartyOrderMoving`. Quella funzione legge come parametro una
  word dello stack del chiamante, che Lattice e SAS/C dispongono in modo
  diverso. Nel gioco `InitSpellHandlers` riempie la tabella prima di ogni
  incantesimo, con `SpellRestoration` in quella voce: regola di dominio
  (`DOMAIN`, `domain_camp_fix`), che mette lì l'indirizzo di
  `SpellRestoration` dell'originale (le chiamate attraverso i puntatori
  al codice originale sono intercettate per nome in tutte e due le
  esecuzioni).
* **`PlayModuleSong`: puntatore allo stack sopra un thunk ALV.** Il
  driver musicale (eseguito, non intercettato) usa come richiesta di
  audio.device un puntatore casuale `$70000` e mette in `ioa_Data` la
  mappa dei canali, che sta sullo stack. La regola dei puntatori allo stack
  rimasti in memoria non lo riconosceva, perché leggeva le longword dopo
  aver azzerato i puntatori al codice rilocati del DATA (i bersagli dei
  thunk), e `ioa_Data` ne copre in parte uno: ora legge i valori come sono
  in memoria.
* **`SpellEnergyDrain`: salto a metà di una funzione dell'originale.**
  La funzione chiama un puntatore casuale `$E1602810`, cioè `$602810` con
  gli indirizzi a 24 bit: il mezzo di un'istruzione di una funzione
  dell'originale, che legge i suoi dati attraverso A4 (diverso in A e in
  B) e chiama un thunk lasciando nello stack l'indirizzo di ritorno
  `$E1602816`; il test lo leggeva a 32 bit e falliva con `MemoryError`.
  Ora l'indirizzo di ritorno usato per contare gli argomenti spinti ha 24
  bit, e un `jsr`/`jmp` attraverso `(An)` o `d16(An)` che arriva in
  un'immagine di codice ma non all'ingresso di una funzione né a
  un'etichetta con un nome chiude la parte confrontabile come un salto
  nella memoria casuale (`('fault', 'jump')`), in tutte e due le
  esecuzioni: i puntatori a codice del gioco indicano sempre un ingresso.

Il giro completo con 120 casi (in quattro parti) ha trovato altre quattro
differenze (oltre alle tre funzioni di amiga.lib); una sola era vera:

* **`MakeHuffmanTable`: lunghezze dei codici casuali.** L'originale conta
  le voci di una lunghezza con `ASL.W` (numero di posizioni modulo 64:
  da 16 in su il risultato è 0), il C `1 << (8 - lunghezza)` diventa un
  `BSET` (numero del bit modulo 32); per le lunghezze da 1 a 8 i due danno
  lo stesso numero, per quelle più grandi lo spostamento in C non è
  nemmeno definito. L'unico chiamante, `BuildTextHuffman`, passa le
  lunghezze 3, 4, 5, 6 e 8: la regola di dominio (`domain_huffman`) dà da
  0 a 5 coppie con lunghezze da 1 a 8 e testi nello heap, poi lo 0 finale.
* **`TranslatePlanes4`: budget di passi.** L'originale trasforma i
  quattro piani in un colore e ritorno con `ROXR`/`ROXL`, un bit per
  istruzione; il C lo fa con spostamenti e maschere e usa circa 4,7 volte
  i passi (`TranslatePlanes5` 4,9 volte), più dei 4 concessi: con un numero
  di byte che l'originale traduce appena sotto `MAXSTEPS` la versione C
  finiva i passi. Le due funzioni hanno ora 8 volte i passi dell'originale
  (`B_STEPS`, come `MoveMemLong`).
* **`RunExitHandlers`: gestore d'uscita preso dalla memoria casuale.**
  Come in `CampFix`, un gestore della lista casuale era il thunk ALV di
  `SetPartyOrderMoving`. Il dominio è quello di `QuitGame`
  (`ExitHandlerList` e `ExitCleanupHook` NULL: nessuna istruzione del
  programma li scrive).
* **`SndTick`: differenza vera in `SndUpdateVoice`** (`src/sound_voices.c`,
  eseguita dentro `SndTick`, non intercettata). La fine di un segmento
  dell'inviluppo l'originale la decide dal segno della differenza
  (`cmp.l` e `bmi`: il solo flag N); il C
  `(int32_t)((uint32_t)ticks - (uint32_t)seg_left) >= 0` era compilato da
  SAS/C come confronto con segno (`sub.l` e `blt`, che guarda anche
  l'overflow), diverso quando la differenza trabocca (nel caso trovato
  ticks = `$807815F8`, seg_left = `$4DA70000`). Ora il test usa
  `NEGATIVE32`, che con `NEGATIVE8` e `NEGATIVE16` passa da
  `src/sound_driver.c` a `include/sound_voices.h`. Gli altri confronti dei
  due file con la stessa forma sono compilati con `tst` e `bmi`/`bpl` e
  non cambiano; cambia solo `build/cobj/sound_voices.o`.
