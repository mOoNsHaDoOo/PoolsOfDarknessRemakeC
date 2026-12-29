# Porting su PC (SDL2)

Obiettivo: far girare il gioco su Linux, macOS e Windows senza emulatore,
compilando gli stessi sorgenti `src/*.c` con un compilatore moderno a 64 bit
e sostituendo AmigaOS e l'hardware Amiga con uno strato su SDL2. La build
Amiga (`make`, `make fixed`, `smake`) resta com'è: tutto il codice del
porting sta in `host/` o dentro `#ifdef POD_HOST`, e `make check` deve
continuare a passare con l'eseguibile Amiga invariato.

Il port in C di Champions of Krynn (stesso motore, in `refs/cok`) fa lo
stesso con SDL2 ed è il riferimento per le scelte dello strato host.

## Stato di partenza

* I sorgenti C compilano per x86-64 con `stdint.h`: 106 avvisi in 23 file,
  tutti conversioni tra puntatori e interi a 32 bit (puntatori passati come
  due parole, indirizzi tenuti in `int32_t`, ...).
* Il gioco usa 59 funzioni di AmigaOS: exec 24 (memoria, task, messaggi,
  device, interrupt), dos 16 (file e directory), graphics 10, intuition 9
  (schermi, finestre, puntatore).
* 8 file accedono direttamente ai chip custom (blitter, DMA, registri del
  mouse e del joystick); il gioco disegna da sé nei bitplane in memoria.
* L'hunk DATA è in `asm/data*.asm`; restano in assembler la startup Lattice,
  gli helper aritmetici (`LongMul`, `LongDivS`, ...) e `SndLongDivModU`.
* 57 punti leggono con `getreg()` un registro lasciato dal chiamante.

## Fasi

1. **Compila e linka** (`make host` → `build/host/pod`): definizione
   `POD_HOST`; i tipi interi da `stdint.h`; i 106 casti puntatore/intero
   corretti (sotto `#ifdef POD_HOST` dove la forma originale serve alla
   build Amiga); i dati dell'hunk DATA generati in C da `asm/data*.asm`
   (`tools/gen_hostdata.py`: ogni simbolo con il suo tipo e il valore
   iniziale, i puntatori come indirizzi di simboli); gli helper
   aritmetici in C; `getreg()` sostituito da un valore definito; uno
   strato `host/` con le 59 funzioni di AmigaOS (prima come stub che
   registrano le chiamate). Il programma parte e arriva alla prima
   apertura dello schermo.
2. **Schermo e input**: gli schermi e i bitplane del gioco in memoria,
   convertiti in un'immagine a ogni aggiornamento con la palette di
   `LoadRGB4`; tastiera, mouse e joystick da SDL agli handler di input
   del gioco; il blitter emulato per le operazioni che il gioco usa; i
   timer e il vertical blank.
3. **File e dati**: i file del gioco sono big-endian e i record (personaggi,
   oggetti, partite salvate) contengono puntatori a 32 bit: lettura e
   scrittura passano da funzioni di conversione generate da
   `tools/structs.json`, così i file restano compatibili con la versione
   Amiga.
4. **Suono**: il driver MaxTrax e i campioni su `audio.device` emulato con
   SDL (quattro canali Paula, come nel port di Champions).
5. **Prova**: confronto delle schermate con FS-UAE nelle stesse situazioni,
   poi partita di prova; `POD_FIX_BUGS` vale anche per la build host.

## Regole

* Niente cambia per la build Amiga: dopo ogni passo `make check` passa e
  `build/pod` è identico a prima (salvo i nomi dei simboli).
* Un comportamento host che si discosta dall'originale (puntatori a 64 bit,
  registri non inizializzati, hardware emulato) è commentato nel punto in
  cui succede.
* Nessun dato del gioco nel repository: la build host legge i file del
  gioco da una cartella indicata con `POD_DATA`.

## Fase 1: stato raggiunto

`make host` compila con gcc gli stessi `src/*.c` (C89, `-DPOD_HOST`,
`<stdint.h>` del sistema) più lo strato `host/` (gnu99, SDL2) e il file
dei dati generato, e collega `build/host/pod`, senza nessun avviso con
`-Wall -Wextra` (più `-Wno-unused-parameter`, come `tools/gcc_lint.sh`:
i prototipi tengono i parametri dell'originale anche quando una funzione
non li legge).

```bash
make host                                   # build/host/pod (oggetti in build/host/)
SDL_VIDEODRIVER=dummy POD_DATA=<cartella del gioco> POD_TRACE=1 build/host/pod
```

* `POD_DATA`: l'installazione su disco rigido (`DISK1`, `DISK2`, `DISK3`,
  `SAVE`, come in `build/uae/hd`); un nome AmigaDOS `VOLUME:dir/file` si
  cerca lì senza distinguere maiuscole e minuscole (un volume che non è una
  cartella, `DF0:`, `SYS:`, è la cartella stessa).
* `POD_TRACE=1`: ogni chiamata ad AmigaOS è registrata su stderr.
* `POD_STOP_AT_SCREEN=1`: il programma finisce (codice 0) appena il gioco
  apre il primo schermo, l'obiettivo di questa fase.
* `SDL_VIDEODRIVER=dummy` (o Xvfb) per provarlo senza display.

Il gioco parte, alloca la sua memoria (pool dei record, blocchi), legge
`pod.mx` (che però rifiuta: la firma è letta big-endian, fase 3), apre
`graphics.library` e `intuition.library`, apre i due schermi 320x200 a 5
bitplane con le loro finestre (finestra SDL aperta, ancora vuota), carica
le palette, apre audio, input, timer e console (richieste completate
subito), avvia (finto) il task della musica, alloca l'area delle risorse
(400K), legge il font `pod.fon`, e si ferma in `InitGame` alla prima
stampa di un testo ("Loading...Please Wait"): `FormatCore` legge gli
argomenti come byte dello stack (`&fmt + 1`), cosa che su x86-64 non
esiste (vedi sotto, fase 2).

### Cosa c'è

* `include/pod_lib13.h` (generato da `tools/fd2pragma13.py`): per ogni
  libreria prima i prototipi, poi le `#pragma libcall` dentro
  `#ifndef POD_HOST`; lo stesso per le quattro pragma nei `.c` (icon.library,
  `DevBeginIO`, `SndBeginIO`).  Sull'host sono normali funzioni C di `host/`.
* `host/sasc_host.h` (incluso con `-include`): `__far`, `__chip`,
  `__saveds`, `__asm` e i registri `__d0`...`__a6` vuoti.
* `host/main.c`: `main()` fa il lavoro di `CStartup` (basi delle librerie,
  `dos.library`) e controlla i dati generati (`HostDataCheck`);
  `host/runtime.c`: `RuntimeMain` e `RuntimeExit` in C, il gioco gira su
  uno stack suo (`host/context.c`, fase 6) e `RuntimeExit` torna a `main()` come
  l'originale ricarica lo stack pointer salvato; `StartupCode`, `CStartup`,
  `GetA4`, `CallSavingA4`, `ReturnRestoringA4`, `RuntimeExitTail`,
  `CharmedEffectTail`, `HighlightedEffectTail`; `host/arith.c`: `LongMul`,
  `LongDivS`, `LongModS`, `LongModU`, `LongDivU`, `LongDivModU`,
  `SndLongDivModU` in C (prototipi veri sotto `POD_HOST` in
  `runtime_lib.h` e `sound_voices.h`; li chiamava solo l'assembler).
* `host/memory.c` (AllocMem, FreeMem, AvailMem, CopyMem), `host/exec.c`
  (librerie, task, segnali, porte, device, interrupt, amiga.lib,
  icon.library), `host/dos.c` (file, lock, BPTR), `host/display.c`
  (schermi, finestre, palette, puntatore, blitter di sistema),
  `host/custom.c` (registri finti).  Per ora quasi tutto registra la
  chiamata e restituisce un valore plausibile: nessun messaggio arriva
  mai alle porte, `Wait` ritorna subito, le richieste di I/O sono subito
  completate, i task e gli interrupt del vertical blank non partono,
  `Cause` chiama subito l'interrupt software.
* `tools/gen_hostdata.py` genera `build/host/hostdata.c` da `orig/pod.exe`
  al momento della build (contiene i testi del gioco: non si committa).
  Legge i tipi dei 1856 oggetti `extern` dai sorgenti (pycparser dopo il
  preprocessore, con gli header minimi di `tools/hostgen_inc/`) e i loro
  indirizzi da `tools/names.json`; legge i byte con la disposizione
  dell'originale (int a 16 bit, puntatori a 4 byte, allineamento a word) e
  scrive le definizioni con i tipi C: numeri convertiti dal big-endian,
  puntatori (i long rilocati dell'hunk) come indirizzi dei simboli giusti
  (una funzione, un oggetto, un elemento o un campo dentro un oggetto, la
  tabella dei salti `ALV_` risolta nella funzione), più gli oggetti che
  nessun sorgente nomina ma che i dati puntano (`HostData_xxxxx`).  Gli
  oggetti stanno in un file solo, nell'ordine degli indirizzi
  (`-fno-toplevel-reorder`).  Un nome che l'originale ha dentro un altro
  oggetto (un testo che finisce nel successivo, un elemento di una tabella
  con un altro nome) diventa un simbolo nello stesso posto (`.set`), e
  `HostDataCheck` verifica all'avvio ogni posto e la dimensione di ogni
  oggetto calcolata dal generatore.  Quello che non può convertire lo
  scrive in `build/host/hostdata.log` (elenco sotto).

### Puntatori e interi a 32 bit

Il gioco tiene indirizzi in long, li passa come due word, li allinea e li
confronta come numeri.  La build host tiene **ogni indirizzo che il gioco
vede in una finestra di 2 GB**: l'eseguibile (codice, dati, testi) e
un'area riservata accanto a lui, da cui vengono tutte le allocazioni di
AmigaOS (AllocMem, schermi, porte, richieste) e gli stack del gioco e dei
suoi task (`host/memory.c`).  Il numero a 32 bit di un indirizzo è la sua
distanza dalla base della finestra (all'inizio della fase 6 era
l'indirizzo stesso, con tutto sotto i 2 GB: eseguibile senza PIE e area
`MAP_32BIT`, che c'è solo su Linux; vedi "Fase 6").  I 106 casti segnalati
da gcc su x86-64 sono diventati espliciti: `ADDR_TO_LONG`, `ADDR_TO_ULONG`, `LONG_TO_ADDR`
(`pod_types.h`) dove l'originale usa davvero l'indirizzo come numero,
`intptr_t`/`uintptr_t` per allineamenti e confronti, `BADDR` e
`GADGET_INDEX` con una forma host sotto `#ifdef POD_HOST`.  Con
`-DPOD_HOST` il comando di `tools/gcc_lint.sh` senza `-D__SASC` e senza
`-m32` non dà più avvisi (senza `POD_HOST` restano i 43 di `BADDR` e
`GADGET_INDEX`, che per l'Amiga tengono la forma originale).  Altre forme
host: `VA_ARG_WORD` (una word letta con `va_arg` arriva come `int`) e
`VA_ADDR` (un indirizzo passato a `AddUiGadget` resta un puntatore intero).

`getreg()` sull'host (`HostGetReg`, `pod_regs.h`) dà 0 per ogni registro:
un valore definito.  Quasi sempre l'originale vi legge un valore indefinito
(commentato "sic"); dove il chiamante ve lo lascia davvero
(`BreathWeapon` D3/D4, `CombatBlockNorthWest`, `InFrontArc`, `FindInArea`,
`LoadGameFromWhere` A3, `AddItemToPlayer` D2, ...) la build host avrà
bisogno di codice suo (fase 2).

I registri custom (`CUSTOM_ADDR`, `CIAA_ADDR` in `pod_custom.h`) puntano
sull'host a registri finti in memoria (`host/custom.c`): il gioco li scrive
e rilegge ciò che ha scritto (il blitter non è mai occupato).

### Da fare nelle fasi 2 e 3

Fase 2 (schermo, input, tempo): fatta (sotto, "Fase 2"; i registri audio e
il filtro della CIA A hanno effetto dalla fase 4, "Suono").

Fase 3 (file e record): fatta (sotto, "Fase 3": risorse, record e
salvataggi, oggetti e volumi).

## Fase 2

### Schermo (p2b)

`host/display.c`, `host/custom.c`, `host/display_test.c`; nei sorgenti solo
la forma host di `BlitStart` (`src/blit_start.c`).

* `OpenScreen` dà una `struct DisplayScreen` disposta come la `struct
  Screen` di AmigaOS: bitplane veri nella memoria bassa del gioco
  (`bytes_per_row` × altezza per piano), `Width`/`Height` nella testa, la
  `RastPort` con la `BitMap` (indirizzo a 32 bit), `Mask`, le penne e il
  modo di disegno ai loro offset.  I bitplane tengono i byte dell'Amiga
  (pixel più a sinistra nel bit 7).
* `HostDisplayPresent()` converte lo schermo davanti (l'ultimo aperto o
  portato davanti con `ScreenToFront`) con la palette di `LoadRGB4` in una
  superficie 320x200 e la copia nella finestra SDL ingrandita 3 volte
  (fase 7: finestra ridimensionabile, schermo intero).  La
  chiamano `ScreenToFront` e (fase 2, tempo) il vertical blank.
* `POD_SCREENSHOT=file.bmp`: l'ultimo fotogramma (320x200, un pixel per
  pixel) è salvato alla fine del programma, anche con
  `POD_STOP_AT_SCREEN`; funziona con `SDL_VIDEODRIVER=dummy`.
* `RectFill` (penna, `Mask`, `COMPLEMENT`), `ScrollRaster` (spostamento
  verso 0,0 di dX, dY, lo spazio liberato con la penna di sfondo),
  `SetAPen`, `SetBPen`, `SetDrMd`; `SetPointer` fa un cursore SDL a colori
  dai dati dello sprite (colori 17-19, o quelli di Intuition se il gioco
  non li ha caricati; lo sprite vuoto nasconde il cursore), `ClearPointer`
  torna al cursore di sistema.  `SetRast`, `BltClear`, `Move`/`Draw`/`Text`
  il gioco non li usa.
* Il blitter (`HostBlitterRun`): canali A, B, C, D, minterm, shift, maschere
  della prima e dell'ultima word, modulo, modo discendente, riempimento
  (inclusivo, esclusivo, `FCI`), `BZERO` in DMACONR, i puntatori lasciati
  dove li lascia l'hardware (`BlitPatternRows` continua dal punto in cui
  finisce il blit precedente); le word in memoria sono lette e scritte
  big-endian.  Il modo linea non c'è (il gioco non lo usa).  Le scritture
  nei registri finti non si intercettano: il blit partito scrivendo
  `BLTSIZE` si fa alla chiamata successiva di `OwnBlitter`, `WaitBlit` o
  `DisownBlitter` (il gioco ne chiama sempre una prima di guardare il
  risultato), e `BLTSIZE` torna a 0.  Sull'host `BlitStart` scrive i
  registri uno per uno (i puntatori di `struct BlitRegs` sono da 8 byte, la
  copia per long dell'originale non va).
* `VPOSR`/`VHPOSR` (PAL, 312 righe da 64 µs), DMACON → DMACONR e
  INTENA/INTREQ → INTENAR/INTREQR (bit 15 imposta o cancella) li aggiorna un
  thread ogni millisecondo: il driver audio aspetta la riga successiva in un
  ciclo che legge solo `VHPOSR`, senza nessuna chiamata dove l'host possa
  intervenire.  Il bit 6 di DMACONR resta 0: il gioco legge l'occupato del
  blitter come "bit 6 del byte alto" (`dmaconr.high`), che su una macchina
  little-endian è il byte basso; così le attese finiscono comunque, anche
  quando `dmaconr.high` avrà la sua forma host.
* `POD_TEST_DISPLAY=1` (`host/display_test.c`): apre lo schermo con
  `OpenDisplay` del gioco, disegna con `FillRect`, `ScrollArea`,
  `PlotPixel` (il font di `POD_DATA`), `BlitCopy`, `BlitMasked`,
  `BlitShifted`, `BlitTestOverlap`, `FillPlaneWords`, `BlitPatternRows` e un
  blit discendente con riempimento, controlla ogni risultato nei bitplane,
  il movimento di `VHPOSR`, DMACON → DMACONR e il cursore; il codice di
  uscita è il numero di controlli falliti:

```bash
SDL_VIDEODRIVER=dummy POD_TEST_DISPLAY=1 POD_SCREENSHOT=test.bmp \
    POD_DATA=build/uae/hd build/host/pod
```

Con il gioco vero lo schermo resta nero: il programma si ferma ancora in
`FormatCore` alla prima stampa (parte "argomenti" della fase 2).

### Argomenti (p2a)

Le parti dei sorgenti (`src/`, `include/`) che sull'host leggevano gli
argomenti o i byte in un modo che vale solo sul 68000.  Tutto sotto
`#ifdef POD_HOST` o in macro che per l'Amiga restano identiche: `build/pod`
e gli oggetti di `build/cobj` non cambiano.

* **`FormatCore`**: sull'Amiga riceve l'indirizzo degli argomenti sullo
  stack (`&fmt + 1` o un `va_list`), word da 2 byte e long e puntatori da 4.
  Sull'host chi formatta copia i suoi `...` in una `struct FormatArgs`
  (`format_strings.h`): `FormatPackArgs` legge con `va_arg(…, intptr_t)`
  32 posizioni (sugli ABI a 64 bit ogni argomento intero o puntatore ne
  occupa una, qualunque sia il tipo; word e long si leggono dai byte bassi),
  e `FormatCore` avanza di una posizione per argomento
  (`FORMAT_WORD_SIZE`, `FORMAT_PTR_SIZE`, che sull'Amiga valgono 2 e 4;
  `%g` conta le posizioni, `%ld` modifica il long nella sua posizione).
  Le posizioni oltre l'ultimo argomento contengono quello che c'è sullo
  stack del chiamante e non vengono lette.  `FORMAT_VA(packed, args)` è il
  puntatore agli argomenti di un `va_list` (sull'Amiga il `va_list`
  stesso): lo usano `ConsolePrintf`, `FormatTo`, `DebugPrintf`,
  `PrintFormatted`, `PrintAtColour`, `ShowError`, `FormatText`, `PrintAt`,
  `ShowMessageLine`, `ConsoleAskYesNo` e le `PrintMessage…`, anche dove il
  `va_list` passa come argomento di un `%r`.  Le funzioni dopo `extra`
  (`PrintFormatted`) sono lette con `va_arg`, e un `%r` le passa tutte
  (l'originale passa solo la prima, le altre le trova nel proprio frame).
  `InputNumber` passava `&first_arg` come argomenti del prompt: sull'host
  il parametro va nella prima posizione di una `FormatArgs`.
* **`SliderHandler`** è chiamato tramite `GadgetHandler` con due word che
  sullo stack del 68000 sono il long `arg`: sull'host ha due parametri word
  e ricompone il long.  `GadgetDefaultHandler` è chiamato solo direttamente
  con il long (`ARG`), gli altri gestori leggono due word: vanno bene così.
  Nessuno manda un indirizzo in due word con `GadgetMessage`.  Le
  `FUNCTION_AS` (callback dei file che rendono un byte, una word o un long
  e di cui si guarda solo il byte basso, gestori degli effetti che leggono
  meno argomenti, `SliderArrowRepeat`/`SliderDragKnob` di cui si usa la
  word bassa) funzionano anche con gli argomenti in registri.
* **`AddUiGadget`**: controllate tutte le chiamate (dopo il preprocessore):
  nelle posizioni lette come puntatore ci sono solo puntatori, `NULL`,
  `0L` o `VA_ADDR(...)`, mai uno `0` int.
* **Parametri come struttura**: `InFrontArc` e `FindInArea` passavano
  l'indirizzo del primo parametro come `struct ArcArgs`/`AreaArgs`; sull'host
  riempiono una struttura locale.  Nessun altro punto di `src/` usa
  l'indirizzo di un parametro per leggere quelli dopo (cercati tutti gli
  `&parametro`: gli altri sono variabili di uscita, `&pl` di `TriggerEvent`
  è un `Player **`).
* **Byte alto e byte basso**: `struct WordBytes` (`menu_choice.h`) ha sull'host
  prima il byte basso; `DMACONR_HIGH(reg)` (`pod_custom.h`) sostituisce
  `CUSTOM_CHIPS.dmaconr.high` in `BlitStart` e `BlitPatternRows`.
* **Le richieste di I/O**: i campi dopo il nodo (porta di risposta, device,
  unit, `command`, `error`) stanno sull'host allo stesso posto in
  `PodIOStdReq`, `TimeRequest`, `IOStdRequest` e `PodIOAudio` (`command` a
  56): `PodIOStdReq` ha un nodo di 24 byte e `PodIOAudio` una unit di 8,
  così `host/` può leggere ogni richiesta come `PodIOStdReq` (prima
  `DoIO` vedeva il comando 0 nelle richieste del timer).
* **`getreg()`**: `GETREG_OR(reg, valore)` (`pod_regs.h`) dà sull'host un
  valore scelto dove lo 0 di `HostGetReg` non va bene: `LoadGameFromWhere`
  (A3, un puntatore: l'estensione delle partite salvate),
  `StringStartsWith` e `StringIsPrefix` (D5: una lunghezza diversa da 0,
  come quasi sempre nell'originale; con 0 un testo più corto sarebbe un
  prefisso).  `AddItemToPlayer` (D2, l'oggetto da unire) e
  `ReadDecodeTable` (D2, i byte da leggere) prendono sull'host la forma di
  `POD_FIX_BUGS`.  Gli altri punti (48 in tutto con questi) leggono un
  valore usato solo in casi che il gioco non produce (codici di muro
  diversi da 0, 1, 3 in `CombatBlockNorthWest`/`NorthEast`, direzioni
  oltre 8, nessuna scelta, ...) o salvato e mai letto (A5 nei frame): lo
  0 è un valore definito che basta.

Con questo il gioco supera la prima stampa: carica `always.TLB` e si
ferma in `GlibConvert` con l'errore di intestazione della libreria (la
firma è letta big-endian, fase 3); `ShowError` stampa il messaggio e
`ErrorBuzz` aspetta che `GetTicks` avanzi (timer.device, p2c).

### Tempo e input (p2c)

Tutto in un solo thread (il codice del gioco non è rientrante), in
`host/exec.c`, `host/devices.c` (nuovo) e `host/events.c` (nuovo):

* **Il task della musica** (`AddTask`) è una coroutine con uno stack suo
  da 256K (prima `ucontext`, dalla fase 6 `host/context.c`, come lo stack
  del gioco; i 768 byte di `MUSIC_STACK_SIZE` non bastano sull'host).
  Parte subito, come sull'Amiga (priorità 1), e gira finché si blocca (`DoIO` del timer,
  `WaitIO`, `Wait`); poi riprende quando il contesto principale fa un poll
  e ciò che aspetta è arrivato.  `SetTaskPri(task, -1)` del task su se
  stesso (alla fine di `InitMusicTimer`, prima del `for (;;)`) lo
  parcheggia per sempre, `RemTask` lo toglie.  Niente thread veri per il
  codice del gioco (il thread del raggio di p2b tocca solo i registri
  finti).
* **`HostPoll`** è il cuore: nel contesto principale, a ogni vertical
  blank (50 Hz dal performance counter di SDL; al massimo 5 recuperati
  dopo uno stallo) prende gli eventi SDL, chiama i server
  `AddIntServer(INTB_VERTB)` (il driver della musica) e
  `HostDisplayPresent()` (la finestra ridisegnata, parte p2b);
  poi completa le richieste di I/O scadute e fa girare i task pronti.  Lo
  chiamano le funzioni con cui il gioco aspetta o interroga: `GetMsg`,
  `SetSignal`, `Wait`, `WaitPort`, `WaitIO`, `DoIO`/`TR_GETSYSTIME`, e due
  punti di `src/` sotto `POD_HOST`: `InputPollNop` (`slider.c`: i cicli che
  aspettano solo il mouse, come `while (!GetMouseRelease(...))`) e il ciclo
  di `StopMusicTask` (`open_game_port.c`).  Nelle attese il programma dorme
  fino alla prossima scadenza; nei cicli di attesa attiva del gioco dorme
  1 ms ogni 2000 poll a vuoto.  `SDL_QUIT` (anche il SIGTERM) chiude il
  gioco con codice 0 (`HostExitGame`).
* **Segnali e porte**: segnali veri per processo e task (`AllocSignal`,
  `Signal`, `Wait`, `SetSignal`); le porte hanno la forma di `MsgPort`
  (`struct SndMsgPort`: il driver della musica costruisce le sue), i
  messaggi stanno in una lista dell'host (il nodo di una richiesta ha
  sull'host una forma diversa per ogni struttura), la testa della lista
  della porta è tenuta aggiornata e se il gioco svuota la lista da sé
  (`SndStart`) si svuota anche quella dell'host; `PA_SIGNAL` segnala il
  task della porta.
* **Richieste di I/O**: ogni device ha una base sua e il tipo di una
  richiesta si riconosce dal campo `io_Device`; i campi propri di ogni
  device si leggono con la struttura del gioco (`TimeRequest`,
  `PodIOStdReq`, `IOStdRequest`, `PodIOAudio`: con p2a i campi comuni sono
  agli stessi offset sull'host).  `DoIO`, `SendIO`, `WaitIO`, `CheckIO`, `AbortIO`,
  `BeginIO` come in exec: completata subito tiene `IOF_QUICK` e non si
  risponde; se deve aspettare perde `IOF_QUICK` e alla fine va alla porta.
* **timer.device**: `TR_GETSYSTIME` dall'orologio di SDL (secondi
  dall'ora di avvio), `TR_ADDREQUEST` completata quando il tempo è passato
  (il task della musica gira così 100 volte al secondo).
* **input.device**: `IND_ADDHANDLER`/`IND_REMHANDLER`; il gestore
  (`InputHandlerEntry`) riceve gli `InputEvent` fatti dagli eventi SDL:
  `IECLASS_RAWKEY` con il codice raw della tastiera Amiga (tabella dagli
  scancode SDL, posizione US; `+$80` al rilascio) e i qualificatori
  (shift, caps lock, ctrl, alt, Amiga, tastierino, ripetizione, tasti del
  mouse); `IECLASS_RAWMOUSE` con `IECODE_NOBUTTON` e la posizione assoluta
  in pixel dello schermo (la finestra divisa per la sua scala: il gestore
  del gioco, sotto Intuition, la mette in `MouseX`/`MouseY`) e i tasti
  `IECODE_LBUTTON`/`RBUTTON`.
* **console.device**: `CD_ASKKEYMAP` dà una keymap US (raw `$00-$3F`),
  `CD_SETKEYMAP` la sostituisce (il gioco rimappa il tastierino a
  `$B0+n`); i tasti premuti diventano caratteri con la keymap (shift, caps
  lock, ctrl) o sequenze CSI (frecce `CSI A`...`D`, con shift `CSI T`,
  `CSI S`, `CSI ' ' @`, `CSI ' ' A`; F1-F10 `CSI n ~`; Help `CSI ? ~`) e
  vanno a una `CMD_READ` in attesa, uno alla volta (finché il gioco non ha
  preso il carattere precedente, così l'ordine resta giusto fra le due
  console); `CMD_WRITE` (solo il cursore spento) è ignorata.
* **gameport.device** (mai usato dal gioco): nessun joystick,
  `GPD_READEVENT` non finisce mai (finché `AbortIO`).  Fase 7: il joystick
  di un game controller di SDL.
* **audio.device** (il suono vero è della fase 4, "Suono"): allocazione dei canali
  (`alloc_key`, `io_Unit` dalla mappa), una `CMD_WRITE` finisce quando i
  suoi campioni sarebbero stati suonati (`lunghezza × periodo / 3546895`
  s per ciclo, una dopo l'altra sullo stesso canale; `cycles` 0 mai),
  `CMD_FLUSH`/`CMD_RESET` le finiscono con `IOERR_ABORTED`, `ADCMD_FINISH`
  finisce quella in corso; la base ha versione 34, così
  `SndWaitAudioDma` non aspetta il raster.

**`POD_KEYS`**: input da script, per guidare il gioco anche con
`SDL_VIDEODRIVER=dummy`.  Parole separate da spazi, ognuna 100 ms dopo la
precedente (un tasto resta premuto 40 ms):

| parola | effetto |
|--------|---------|
| `a` `1` `/` `?` | il tasto che scrive quel carattere (con shift se serve) |
| `space` `return` `enter` `esc` `bs` `del` `tab` `up` `down` `left` `right` `help` | un tasto per nome |
| `f1`...`f10`, `kp0`...`kp9`, `kp.`, `kp-` | tasti funzione e tastierino |
| `S-x` `C-x` `A-x` | il tasto `x` con shift, ctrl o alt premuto |
| `t:testo` | i tasti di ogni carattere del testo |
| `w500` | aspetta 500 ms prima della parola successiva |
| `wk` | aspetta che il gioco guardi l'input (poll del mouse o della tastiera, `Wait`), poi 100 ms |
| `m160,100` | sposta il puntatore a x 160, y 100 dello schermo |
| `lc` `rc` | clic del tasto sinistro / destro dove sta il puntatore |
| `ld` `lu` `rd` `ru` | preme / rilascia il tasto sinistro / destro |
| `quit` | chiude la finestra (`SDL_QUIT`) |
| `ws` `ws2000` | aspetta che il fotogramma resti fermo 1500 / 2000 ms (fase 5) |
| `shot:NOME` | salva il fotogramma in `NOME.bmp` (fase 5, `POD_SHOTS`) |

Le parole diventano eventi SDL (`SDL_PushEvent`) che fanno la stessa strada
di quelli veri (gli spostamenti del mouse dello script sono in pixel dello
schermo, campo `which` dell'evento = `0x504F44`).  Esempio:

```bash
SDL_VIDEODRIVER=dummy POD_DATA=build/uae/hd POD_KEYS="wk w500 return wk lc w1000 quit" build/host/pod
```

**Prove**: `tools/host_test_p2c.sh` compila `host/exec.c`,
`host/devices.c`, `host/events.c` e `host/memory.c` senza il gioco con
`host/tests/p2c_test.c` e prova, ognuno in un processo suo: la durata di
`TR_ADDREQUEST` e la risposta di `SendIO`, 25 vertical blank in 500 ms, un
task come quello della musica (100 tick al secondo, fermato come fa
`StopMusicTask`), segnali e porte (un task che aspetta un segnale), i tasti
di `POD_KEYS` attraverso console.device con il tastierino rimappato, il
mouse e i tasti attraverso il gestore di input.device, le scritture di
audio.device (due cicli, `cycles` 0 e `CMD_FLUSH`), `quit`.

Con p2a e p2b il gioco arriva al primo `ShowError` di `GlibConvert` (file
big-endian, fase 3): il messaggio è sullo schermo, `ErrorBuzz` finisce
(`GetTicks` avanza), il gioco aspetta un tasto o un clic, e con `POD_KEYS`
va avanti d'errore in errore fino al crash di `UnpackLZ` (fase 3).  Il
task della musica gira a ~100 Hz, la CPU è quasi ferma nelle attese,
`SDL_QUIT` (anche SIGINT/SIGTERM) chiude con codice 0 e `POD_SCREENSHOT`
viene salvato.

Il suono è della fase 4 ("Suono"); il joystick e le tastiere non US della
fase 7 ("Finestra, tastiera, controller e suono").

## Fase 3

### Risorse (p3a)

I dati del gioco in sola lettura (archivi GLIB, immagini, palette, font,
campioni, modulo musicale, script ECL, mappe, muri) restano anche in
memoria nell'ordine big-endian del file, com'erano sull'Amiga: ciò che il
gioco riscrive in un archivio (`GlibInsertItem`, `GlibResizeItem`, la
correzione degli offset in `GlibConvert`) resta uguale a quello
dell'Amiga.  Le word e i long si convertono nel punto in cui il gioco li
legge o li scrive, con le macro di `include/pod_endian.h` (incluso da
`pod_types.h`), che sull'Amiga sono l'espressione stessa o niente:

* `BE16(x)`, `BE16U(x)`, `BE32(x)`, `BE32U(x)`: il valore letto dai dati
  nell'ordine della CPU (e viceversa); `BE_SWAP16(v);`, `BE_SWAP32(v);`
  girano sul posto una variabile copiata dai dati con `MoveMem`/`FileRead`
  (o da ricopiarci); `BE_GET16`, `BE_GET32`, `BE_PUT16`, `BE_PUT32` per un
  indirizzo qualunque (anche non allineato sull'host).
* **GLIB** (`glib_*.c`, `load_glib_file.c`): `GLIB_HEADER_SWAP(header)`
  (`glib_count.h`, `GlibHeaderSwap` sull'host) dopo ogni copia della
  testata e prima di ricopiarla; gli offset delle voci, la tabella degli
  id della voce 0 (`GlibFindId`, `GlibFileHasEntry`), la word di spazio
  in più dei dati compressi (`GlibUnpackEntry`).  Gli spacchettatori (LZ,
  PackBits, Huffman, LZW) e le tabelle di Huffman dei testi lavorano a
  byte: nessuna modifica.
* **Immagini** (`image_draw.c`): `ImageHeader` gira `height`, `y_origin`,
  `x_origin` della `ImageInfo` copiata (lo usano disegno, maschere,
  specchio, colori, puntatore); le due word di `ReadImageSize`; `dy`, `dx`
  delle parti di un'immagine composta.  `LoadImagePalette` (mai chiamata)
  rimette a posto il byte dei flag, che `ImageHeader` ha scambiato come
  parte della word `height`.  Palette, piani, RLE e font sono byte.
* **Campioni** (`SOUNDS.GLB`, `gadget_handlers.h`): la `struct Sample`
  ha sull'host il long `length` in byte (sull'host sarebbe allineato a 4,
  i dati del file lo hanno al byte 2): `SAMPLE_LENGTH(s)`; `rate` con
  `BE16U`.
* **Modulo musicale** (`pod.mx`, `MusicLoadPerf`): firma `MXTX`, tempo e
  flag, numero di partiture e di patch, eventi di ogni partitura; il
  record di ogni patch girato da `SND_PATCH_SWAP`.  Gli eventi
  (`delta`, `duration`) e i punti degli inviluppi (`time`, `level`)
  restano big-endian in memoria e si leggono con `BE16U` in `SndTick` e
  in `sound_voices.c` (gli altri campi sono byte).  La libreria di
  canzoni `.SLB` (mai caricata dal gioco): offset e testate con `BE16U`.
* **Script ECL, mappe GEO, muri WALLDEF, ITEMS.DAT**: solo byte (le word
  degli operandi ECL e delle variabili sono composte byte per byte,
  little-endian, dall'interprete stesso): nessuna modifica.
* `ITEM.DAT` (`ItemDataBlock`, `struct ItemRecord` con `weight` e `value`
  a 16 bit) resta big-endian: è un record di oggetto nel formato del file
  che il gioco copia in un `Item` (`CopyBytes` in `ecl_combat.c`,
  `ecl_encounter_shop.c`, `starting_items.c`, anche il record di
  `MakeRandomScroll`) e scrive come riempitivo in `vault.c` e
  `write_save_game.c`: la conversione va con quella degli `Item` (parte
  record e salvataggi).

Con questo il gioco fa sull'host quello che fa in FS-UAE: la schermata
"Loading...", il titolo SSI con la dissolvenza, le nove immagini
dell'introduzione con i testi, (Esc) la schermata della versione con PLAY
DEMO QUIT, il menu del party (ADD/CREATE CHARACTER, LOAD SAVED GAME, ...),
la scelta della partita salvata; la DEMO carica ECL, GEO, WALLDEF, cornici,
cielo e terreno, immagini e ritratti e mostra i testi della storia.  Il
modulo `pod.mx` è caricato (partiture e strumenti) e la musica gira (il
suono è della fase 4, "Suono").  Si ferma dove servono i record: caricando una partita
(`SavGamA.pty`: "out of dynamic memory", `Player.items` letto come
puntatore) e nei valori dei personaggi della demo (CA e PF sbagliati).

```bash
SDL_VIDEODRIVER=dummy POD_DATA=build/uae/hd POD_SCREENSHOT=menu.bmp \
    POD_KEYS="w3000 esc w4000 p w3000 quit" build/host/pod     # menu del party
SDL_VIDEODRIVER=dummy POD_DATA=build/uae/hd POD_SCREENSHOT=demo.bmp \
    POD_KEYS="w3000 esc w4000 d w20000 quit" build/host/pod    # la demo
```

### Record e salvataggi (p3b)

I record che stanno sia nei file sia in memoria: personaggi (`.pc`),
partite salvate (`.pty`), il caveau (`Vault?.DAT`), i personaggi
importati, `ITEM.DAT`, i mostri.  I file restano quelli dell'Amiga
(big-endian, int a 16 bit, puntatori da 4 byte, allineamento a word): un
file scritto dalla build host è quello che scrive l'Amiga.

* **Convertitori generati**: `tools/gen_records.py` legge le strutture C
  di `include/` (pycparser, con i tipi di `tools/gen_hostdata.py`), le
  scompone in numeri, puntatori e sequenze di byte e scrive al momento
  della build `build/host/records_table.c` (non si committa, non contiene
  dati del gioco): per ogni campo la posizione nel file, quella in memoria
  (un `offsetof`, quindi la dà il compilatore), le due dimensioni e il
  tipo; ogni posizione in memoria calcolata dal generatore è verificata
  dal compilatore, e le dimensioni di `Player`, `Item`, `Effect` sono
  confrontate con `tools/structs.json`.  Record: `Player` (404 byte nel
  file, 480 in memoria), `Item` (70/88), `ItemDisk` (la parte di `Item`
  da `type` in poi, `ITEM_DISK_SIZE`: 20/24), `Effect` (10/16),
  `ImportRecord` (340/368), `ItemRecord` (20/20), `Word`, `Long`.
  `host/records.c` converte: i numeri dal big-endian nel campo host della
  loro dimensione (`ULONG` diventa 8 byte), i puntatori come il valore a
  32 bit del file (nei file dei personaggi `Player.items` è il numero di
  oggetti e `Player.effects` "ci sono effetti": restano numeri, letti come
  `LONG_TO_ADDR` e riscritti come `ADDR_TO_ULONG`, quindi invariati;
  scritto, un puntatore vero è il suo numero a 32 bit nella finestra della
  memoria del gioco, fase 6).
* **Nei sorgenti** (`include/pod_records.h`, per l'Amiga le chiamate
  originali): `FILE_READ_RECORD(file, p, lunghezza, Record)` e
  `FILE_WRITE_RECORD` al posto di `FileRead`/`FileWrite` di un record
  (sull'host restituiscono la lunghezza del chiamante quando il record del
  file è passato tutto, così i confronti dell'originale restano);
  `FILE_READ_RECORDS`/`FILE_WRITE_RECORDS` per gli array di numeri o di
  `ItemRecord` (scambiati sul posto; la scrittura passa da una copia);
  `RECORD_FROM_PC` per il record dei mostri, che è nell'ordine dei byte
  del PC (sull'host il convertitore lo legge little-endian e gli
  `SwapWord`/`SwapLong` di `ReadMonsterRecord` sono solo per l'Amiga);
  `RECORD_OFFSET(Player, name)` per la posizione di un campo nel file
  (`ReadCharFileName`).  Usati in `read_character_file.c`,
  `import_character.c` (`WriteCharacterFile`), `read_import_character.c`,
  `read_import_party.c`, `read_save_game.c`, `write_save_game.c`,
  `vault.c`, `reset_game_state.c` (`ITEM.DAT` è convertito alla lettura:
  in memoria `ItemDataBlock` è nell'ordine dell'host, e il riempimento
  delle partite e del caveau, scritto da lì, torna big-endian),
  `read_monster_record.c`, `scan_character_files.c`.
* **In memoria**: `PLAYER_SIZE`, `ITEM_SIZE`, `EFFECT_SIZE`,
  `TEXT_LINE_SIZE` (`pod_shared.h`) sono sull'host `sizeof` della
  struttura: `MoveMem`, `SetMem`, `ClearMem`, `CopyBytes`,
  `PoolAlloc`/`PoolFree` copiano e puliscono il record intero.
* Una lettura corta lascia nel record i campi letti per intero
  (sull'Amiga anche i byte di un campo letto a metà): il gioco la tratta
  comunque come un errore.

**Prova**: `POD_TEST_RECORDS=1` (`host/records_test.c`, eseguito da
`RuntimeMain` al posto di `GameMain` con `HostTestEntry`, dopo
`AllocGameMemory`) legge con le funzioni del gioco `ITEMS.DAT`,
`ITEM.DAT`, `HOPE.pc`, `SAVGAMA.PTY` (6 personaggi), `VaultA.DAT`, li
riscrive come `T_*`, li rilegge e li riscrive come `T2_*`; riempie un
caveau (soldi, oggetti, un fascio di due oggetti) in `T_VaultX.DAT`;
costruisce un personaggio da importare (nessun file di importazione è
disponibile), ne controlla i numeri alle posizioni del record Amiga e lo
legge con `ReadImportCharacter`; legge il nome di un personaggio come la
lista del menu.  `tools/check_records.py` confronta poi campo per campo,
con la disposizione di `tools/structs.json`, i file scritti con quelli
originali (i puntatori solo come zero o non zero, il riempimento no):

```bash
cp -r build/uae/hd /tmp/pod      # una copia: il test scrive in SAVE
SDL_VIDEODRIVER=dummy POD_TEST_RECORDS=1 POD_DATA=/tmp/pod build/host/pod
python3 tools/check_records.py /tmp/pod/SAVE
```

Risultato: 0 controlli falliti; `HOPE.pc`, `SAVGAMA.PTY` (con i valori
ricalcolati da `RecalcStats` dopo la lettura) e `VaultA.DAT` riscritti
sono uguali agli originali in ogni campo, e byte per byte salvo gli
indirizzi e il riempimento; `T_*` e `T2_*` sono uguali.

`POD_TEST_MONSTER=n` (con `POD_TEST_RECORDS`) apre anche lo schermo e le
risorse come `GameMain` e legge i mostri da 1 a n di `MONCHA.GLB` (ordine
dei byte del PC): nomi, punti esperienza, dadi vita, armatura plausibili.

**Nel gioco** (dopo la fase 3, risorse): dal menu del party "Load saved
game" carica la partita A (6 personaggi, armatura e punti ferita come
nell'originale; la scheda del personaggio è giusta), "Save current game"
la salva in B e `tools/check_records.py SAVGAMA.PTY SavGamB.pty` non trova
differenze; "Create character" crea e salva `TESTER.pc` (404 byte più
gli oggetti iniziali), "Add character" lo elenca con `HOPE` (nomi letti dai
file) e li aggiunge al party.  Per esempio:

```bash
SDL_VIDEODRIVER=dummy POD_DATA=/tmp/pod POD_SCREENSHOT=party.bmp \
    POD_KEYS="w3000 esc w4000 p w3000 l w2000 p w2000 a w6000 s w3000 b w6000 quit" \
    build/host/pod                                  # carica A, salva in B
```

Resta: nessun file di importazione vero (dai giochi precedenti) è stato
provato, solo quello costruito dal test.

### Oggetti e volumi (p3c)

`tools/gen_hostdata.py`, `host/dos.c`, `host/objects_test.c` (nuovo); nei
sorgenti solo `init_game.c` (sotto `POD_HOST`).

* **Gli oggetti in fila come nell'originale.**  Il gioco legge e scrive
  oltre la fine di un oggetto nel successivo: gruppi di variabili salvati o
  puliti insieme (`FileRead(&PartyX, POSITION_SIZE)`: 5 byte con un nome e
  uno senza; `ClearMem(&CurrentWallSet, 4)`), tabelle lette un elemento
  oltre (`DiseaseEffects[4]` è `CombatEndEffects[0]`, `KeypadDigitKeys[8]`
  il tasto 9 del tastierino).  Prima ogni oggetto era una definizione C a
  sé, e gcc lo allineava e separava i dati inizializzati dai BSS.  Ora il
  generatore mette gli oggetti in **run**: strutture `packed`
  (`HostRun_<indirizzo>`) con gli oggetti nell'ordine e alle distanze
  dell'originale, i byte senza nome fra uno e l'altro (fino a 256, con il
  loro valore), e ogni nome è un simbolo al suo posto nella run (`.set`,
  come già i nomi dentro un altro oggetto).  Ciò che sull'host cresce
  (puntatori da 8 byte, `int`, strutture con puntatori) sposta quello che
  segue; una run si interrompe prima di un oggetto con puntatori che non
  sarebbe allineato a 8 byte (38 punti, elencati in `hostdata.log` come
  "not right after": nessuna delle letture oltre la fine trovate nei
  sorgenti li attraversa).  I numeri e i byte di fila restano allineati
  come nell'originale.  `HostDataCheck` verifica il posto di ogni nome
  con `offsetof` nella sua run.
* **Byte con due nomi.**  Dove un oggetto comincia dentro un altro e va
  oltre la sua fine, i byte in comune ci sono una volta sola, di uno dei
  due (`overlap_rule`): l'oggetto prima si ferma dove comincia il secondo
  se fin lì sono solo numeri (`MenuEntries[38..39]` sono i primi byte di
  `SpellTargets[0]`, `DirDY[5..7]` di `CombatTileInfo[0]`,
  `DeployMasks` finisce in `CombatantPos[0]`, `CombatOccupancy` in
  `Bodies[0]`, `BlowsHit[2]` è `BlowsTried[0]`); altrimenti i primi
  elementi della tabella dopo sono quelli dell'oggetto prima
  (`SpellNames[0]` è `JournalQuestions[20].word[2]`, `SpellTable[0]` la fine
  di `SpellNames`, `BlowsHit[0]` e `CombatantViewX[0]` l'ultimo byte dei
  puntatori `SavedAttackTarget` e `CombatIconPic`).  Così
  `FirstSpellTarget` è `SpellTargets[1]` (prima erano due oggetti: i
  bersagli degli incantesimi fuori dal combattimento si perdevano),
  `AttacksLeft` è `BlowsHit[1]` e `WeaponShape` è `BlowsTried[1]` come
  nell'originale.  Una tabella di numeri che finisce a metà di un elemento
  dentro l'oggetto dopo ha un elemento in più (`KeypadDigitKeys[9]`,
  `ShopItems[170]`).  In `hostdata.log` restano i casi in cui i byte in
  comune hanno sull'host una forma diversa (un byte dentro un puntatore o
  un numero: sono elementi `[0]` che il gioco non usa, o `SpellTable[0]`)
  e `ScreenSetups`, le cui strutture `NewScreen`/`NewWindow` tenute come
  byte hanno i puntatori a 0: l'host ne legge solo dimensioni, profondità
  e schermo.
* **Puntatori puliti come byte**: `InitGame` puliva `MapIconSets[0]` e
  `BackdropPicture` + `SkyGroundPicture` con 4 e 8 byte; sull'host sono
  assegnati a `NULL`.  Gli altri `SetMem`/`ClearMem`/`MoveMem` con una
  dimensione numerica su un oggetto globale sono byte o numeri di fila
  (le run li tengono) o record della parte p3b.
* **La lista dei device di dos** (`HostDosListInit`, chiamata da
  `HostExecInit`): `DF0:` con un disco che ha il nome della cartella di
  `POD_DATA`, `DF1:` vuoto, un volume per ogni cartella di `POD_DATA`
  (`DISK1`, `DISK2`, `DISK3`, `SAVE`, ...) in una partizione sua (`DH0:`,
  `DH1:`, ...) e l'assign `SYS:` su `DF0:`, come un Amiga con il gioco sul
  disco rigido.  `IsVolumeMounted("DF0")` è 1, `"DF1"` 0 (`TryLoadFile` non
  prova `DF1:`), `VolumeDeviceName` trova i volumi e `SYS:`.
* **Richieste dei dischi**: il gioco installato sul disco rigido cerca i
  file in `DISK1/`...`SAVE/` (`UseDiskVolumes`), che sull'host ci sono
  tutti: nessuna richiesta di cambiare disco, `RequestSaveDisk` trova
  subito `SAVE/` e `CheckSaveDisk` vede il disco scrivibile (`Info`).  Se un
  file manca il gioco fa quello che fa l'originale: prova `DF0:` (la stessa
  cartella), salta `DF1:` vuoto e chiede il disco (Q esce, C rinuncia).
* **Prova**: `POD_TEST_OBJECTS=1` (`host/objects_test.c`) controlla i
  posti degli oggetti sopra (nomi doppi, letture oltre la fine, gruppi) e
  la lista dei device; il codice di uscita è il numero di controlli
  falliti:

```bash
SDL_VIDEODRIVER=dummy POD_TEST_OBJECTS=1 POD_DATA=build/uae/hd build/host/pod
```

Con le parti risorse e record il gioco fa sull'host le stesse cose di
prima dell'unione (menu, demo, partita A caricata e salvata).

## Fase 4

### Suono

`host/audio.c` (nuovo), `host/devices.c`, `host/custom.c`,
`host/sound_test.c` (nuovo); nei sorgenti solo la forma host di `struct
AudioRegs` (`AUDxLC` è un `uint32_t`, con `AUDIO_LOCATION` in
`sound_tone.h` e `sound_tone.c`) e un `HostPoll` nell'attesa della fine
della canzone di `PlaySound(SOUND_WAIT)` (`play_sound.c`), che sull'Amiga
aspetta un flag scritto dall'interrupt.

Il gioco suona in due modi: direttamente sui registri (`SoundTone`,
`ErrorBuzz`, `SoundStopAll` in `sound_tone.c`) e con audio.device (il
driver MaxTrax della musica, `sound_driver.c` e `sound_voices.c`, e i
campioni di `PlaySample`).  Nessun interrupt audio del gioco
(`SetIntVector`): il driver lavora nel vertical blank e con richieste
`IOF_QUICK`.

* **Paula** (`host/audio.c`): quattro canali che leggono byte con segno
  dalla memoria del gioco come l'hardware: all'accensione del DMA il canale
  prende `AUDxLC` e `AUDxLEN` (word; 0 = 65536), suona un byte ogni
  `AUDxPER` cicli del clock PAL (3546895 Hz; sotto 124 vale 124, il DMA
  non va più veloce) al volume `AUDxVOL` (0..64) letto in quel momento, e
  alla fine del blocco riprende `AUDxLC` e `AUDxLEN`.  I bit audio di
  DMACON li prende `HostCustomAudioDma` (`host/custom.c`, con uno spinlock
  verso il thread del raggio); un canale spento e riacceso fra due
  sguardi riparte da `AUDxLC`.
* **audio.device**: `CMD_WRITE` va nella coda del canale (il bit più basso
  di `io_Unit`); quando tocca a lei scrive `AUDxLC`/`AUDxLEN` (e con
  `ADIOF_PERVOL` periodo e volume) e accende il DMA, come il device vero.
  Alla fine di ogni blocco Paula chiede al device il seguente (un altro
  ciclo, la scrittura dopo, o DMA spento): sull'Amiga lo fa l'interrupt
  audio del device, qui il codice host, senza buchi fra un blocco e
  l'altro e senza codice del gioco.  Una scrittura finita (`cycles`
  esauriti) risponde alla sua porta dopo il rendering di quei campioni;
  `cycles` 0 suona finché `CMD_FLUSH`/`CMD_RESET` (abortita) o
  `ADCMD_FINISH`.  `ADCMD_PERVOL` scrive periodo e volume nei registri;
  `CMD_READ` dà in `ioa_Data` la scrittura che suona (o NULL:
  `SndCheckSample`).  `AbortIO` e `CloseDevice` tolgono le scritture dalla
  coda.  Come sull'Amiga, se il gioco spegne il DMA di un canale del
  device (`SoundStopAll`) la scrittura resta in attesa finché non la si
  toglie.
* **Sincronia**: tutto nel contesto principale (o nel task della musica,
  quando manda un comando), mai nel thread audio di SDL.
  `HostAudioUpdate` fa il rendering dall'ultimo punto all'ora attuale a
  ogni `HostPoll` (da `HostDevicesPoll`) e prima di ogni comando di
  audio.device, così un comando cambia il suono al campione giusto; le
  scritture del gioco nei registri si vedono al poll successivo (al più
  qualche ms).  `HostDevicesNextDue` tiene conto della fine prevista delle
  scritture (`WaitIO` di `PlaySample` dorme il giusto).
* **Uscita**: 44100 Hz, stereo, S16, con `SDL_QueueAudio`, circa
  `POD_AUDIO_MS` (50) ms di latenza; una frame per volta, la media del
  gradino di Paula sulla durata della frame (filtro a box contro
  l'aliasing).  Canali 0 e 3 a sinistra, 1 e 2 a destra (`POD_STEREO=0..100`
  è la separazione, 100 di base come sull'Amiga, 0 mono).  Filtri come un
  A500: passa basso fisso a 4,4 kHz (un polo) e il filtro "LED", due poli
  Butterworth a 3,3 kHz acceso dal bit 1 di CIA A PRA (attivo basso; il
  driver lo cambia con `SetAudioFilter`, il modulo lo vuole acceso);
  `POD_FILTER=a1200` solo il LED, `POD_FILTER=off` niente.  La coda segue
  l'orologio della scheda audio ripetendo o saltando una frame ogni 256 al
  più; se si svuota (il gioco non fa poll per più della latenza) riparte
  con la sua latenza, e le frame del buco sono calcolate (l'emulazione
  resta in orario) ma non suonate.  `POD_MUTE=1`: niente SDL audio.
  `POD_WAV=file.wav` registra tutto ciò che è calcolato (16 bit stereo a
  44100 Hz, con l'orologio dell'host: va anche con `SDL_AUDIODRIVER=dummy`,
  che consuma la coda circa il 5% più in fretta del tempo vero, quindi lì
  la coda si svuota ogni tanto).  Con `POD_TRACE=1` alla fine: svuotamenti,
  frame saltate o ripetute, il tempo più lungo senza aggiornamento (15-20 ms
  nell'introduzione e nella demo).
* **Prove**: `POD_TEST_SOUND=1` (`host/sound_test.c`, nel contesto del
  gioco dopo l'inizializzazione di `GameMain`): il ronzio d'errore (i
  registri), il silenzio dopo, gli 11 campioni di `SOUNDS.GLB` con
  `PlaySound(3..13)` (ognuno dura quanto vuole lunghezza × periodo, entro
  pochi ms) e le 8 canzoni di `POD.MX` con `PlaySound(14..21)`
  (`POD_TEST_SOUND_SECONDS`, 6 di base): tutto deve sentirsi; il codice
  di uscita è il numero di controlli falliti.  `tools/host_test_p2c.sh`
  prova ora audio.device con Paula (due cicli in 200 ms, `CMD_READ`,
  `ADCMD_PERVOL`, il livello dell'uscita, `CMD_FLUSH`).

```bash
SDL_VIDEODRIVER=dummy POD_TEST_SOUND=1 POD_WAV=suoni.wav POD_DATA=build/uae/hd build/host/pod
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy POD_WAV=intro.wav POD_DATA=build/uae/hd \
    POD_KEYS="w70000 quit" build/host/pod                       # la musica dell'introduzione
UAE_WAV=uae.wav tools/uae_hd.sh build/uae/hd out 90 30           # la stessa in FS-UAE
python3 tools/audio_compare.py uae.wav intro.wav
```

**Confronto con l'originale**: `tools/uae_hd.sh` con `UAE_WAV` registra il
suono di FS-UAE (A500, Kickstart 1.3) con il driver "wave" di OpenAL, e
`tools/audio_compare.py` confronta due registrazioni.  La musica
dell'introduzione sull'host e in FS-UAE: stesse note allo stesso tempo
(gli attacchi allineati con lo stesso ritardo per 40 s e di nuovo da 54 s;
fra 40 e 54 s note lunghe con pochi attacchi), rapporto di tempo 1,0000,
intonazione uguale entro 0,26% (la risoluzione del confronto è 0,13%),
spettro a bande uguale entro 1-1,5 dB fino a 8 kHz (gli stessi filtri);
l'host è circa 3 dB più forte (scala dell'uscita diversa) e nessun
campione satura.  Nella demo, in combattimento, si sentono gli effetti
degli incantesimi (`PlaySample` sui canali 0 e 1).

Resta: la scelta del volume generale, l'audio con `SDL_AUDIODRIVER` veri non è
provato qui (nessuna scheda audio nel contenitore).

## Fase 5

### Schermate dei menu e dei personaggi (p5a)

`host/display.c`, `host/events.c`, `host/dos.c`; `tools/screen_compare.py`,
`tools/uae_keys.py` (nuovi), `tools/uae_hd.sh`; nei sorgenti solo
`InitGadgets` (`gadget_handlers.c`, sotto `POD_HOST`).

**Fotogrammi dell'host**:

* `POD_KEYS` ha due parole nuove: `shot:NOME` salva il fotogramma di quel
  momento in `NOME.bmp` (320x200, nella cartella di `POD_SHOTS` o di
  `POD_SHOTDIR`, altrimenti in quella corrente); `ws` / `ws2000` aspetta che
  il fotogramma resti uguale per 1500 / 2000 ms (al massimo 60 s).
* `POD_SHOTS=cartella:ms` salva ogni `ms` millisecondi il fotogramma, se è
  cambiato, come `shot_NNNNNNN.bmp` (i millisecondi dall'avvio): per le
  schermate a tempo come l'introduzione.

**Gli stessi tasti in FS-UAE**: `tools/uae_hd.sh HD OUT SECONDI 0 "parole"`
batte le stesse parole di `POD_KEYS` nell'emulatore (`tools/uae_keys.py`,
estensione XTEST del server X con ctypes; `shot:NOME` salva `OUT/NOME.png`,
`ws` confronta lo schermo X finché è fermo, `wk` aspetta 1 s; il mouse è
guidato dalla parte p6a, sotto).  Nella configurazione di FS-UAE ora c'è `joystick_port_1 = none`:
altrimenti i tasti cursore muovono il joystick emulato e il gioco non li
vede.  L'emulatore è molto più lento dell'host a caricare (la partita A
20-60 s, le icone dell'editor 10-20 s): nello script servono attese lunghe
(`w60000 ws`), che sull'host costano solo tempo.

**Confronto**: `tools/screen_compare.py` legge un fotogramma dell'host
(320x200) o una foto di FS-UAE (lo schermo 800x620 di Xvfb: l'immagine
Amiga è ingrandita di 32/15 con il pixel 0,0 a 58,6, 37,0, misurati con
`--calibrate` sul titolo SSI; ogni pixel si legge al centro), confronta i
colori con una tolleranza di 16/255 (l'emulatore sfuma un poco i bordi) e
stampa la percentuale di pixel diversi e il riquadro che li contiene; `-o`
scrive host | FS-UAE | differenze.  Il puntatore, che FS-UAE disegna come
sprite nell'angolo in alto a sinistra e l'host come cursore SDL fuori dal
fotogramma, non si confronta (`--no-mask` lo include, `--mask` aggiunge
riquadri).  `--dirs A B` confronta i nomi presenti in tutte e due le
cartelle, `--match A B` cerca per ogni schermata di A la più simile di B
(per le schermate a tempo).

```bash
K="esc ws shot:version p w4000 ws3000 shot:party l w4000 ws3000 p w4000 ws3000 a w60000 ws shot:loaded"
SDL_VIDEODRIVER=dummy POD_DATA=hd POD_SHOTDIR=h POD_KEYS="w3000 $K w500 quit" build/host/pod
DISPLAY_NUM=81 tools/uae_hd.sh hd2 u 900 0 "w60000 $K"   # hd2: un'altra copia della cartella
python3 tools/screen_compare.py --dirs h u -o diff
SDL_VIDEODRIVER=dummy POD_DATA=hd POD_SHOTS=hi:100 POD_KEYS="w110000 quit" build/host/pod
tools/uae_hd.sh hd2 ui 150 1 && python3 tools/screen_compare.py --match hi ui
```

**Risultato** (build Amiga del C in FS-UAE contro l'host; 0% salvo dove
detto):

* "Loading...", il titolo SSI e le nove immagini dell'introduzione con i
  testi (e il ritorno al titolo): identici.  Sull'host "Loading..." resta
  sullo schermo 40 ms invece di una decina di secondi.
* La schermata della versione (PLAY DEMO QUIT), il menu del party vuoto e
  pieno, "Load from where?", "Load which game", la partita A caricata, la
  scelta di un personaggio con i tasti cursore, la scheda (CLARISSA), i suoi
  oggetti, gli incantesimi in memoria, "Modify character" (togliere e
  aggiungere punti, tenere le modifiche), "Save which game", la partita
  salvata in B, "Quit game?", "Game not saved. Quit anyway?": identici.
  L'uscita: FS-UAE torna alla CLI, l'host finisce con codice 0.
* Creazione: la scelta di razza, classe, allineamento e sesso è identica;
  le caratteristiche tirate, l'età e quindi i punti ferita sono casuali
  (diversi a ogni partita anche sull'Amiga): differiscono solo quei numeri.
  Nome, editor dell'icona, scelta del corpo, "Save TESTER?", poi "Add
  character" (con "Add from where?"), "Remove character" ("Update ...?"),
  "Delete character" con le due domande: uguali salvo i numeri casuali e le
  icone animate dell'editor (fotogrammi diversi).
* Il caveau non è nei menu: lo apre uno script ECL in città (parte p5b).
* Una differenza della ricostruzione, non dell'host (corretta dopo, nel
  generatore): nella scelta del corpo e della testa dell'editor dell'icona
  la build Amiga del C mostrava "E" invece di "EXIT".  `BodyExitText` e
  `HeadExitText` erano solo `$45` alla fine di `asm/m1cba4.asm` e
  `asm/m1c62c.asm`: nell'originale il testo continua nel codice del modulo
  dopo (`moveq #$69,d4`, `moveq #0,d2` = "xit", 0), nella build del C
  l'assemblatore mette due byte 0 di allineamento fra i moduli
  (`Done\0E\0\0xit\0`).  Ora `tools/modules.py` (`emit_text_tail`) copia
  alla fine di un modulo di codice i byte che l'originale legge oltre la
  sua fine, fino allo zero: `build/pod` ha `Done\0Exit\0`.  L'host, che
  tiene i byte dell'originale, e `orig/pod.exe` in FS-UAE davano già la
  stessa schermata (0%).

**Corretti**:

* `InitGadgets` riservava `MaxGadgets << 5` byte, 32 per gadget come
  sull'Amiga; sull'host una `Gadget` ne ha 48 (puntatori da 8 byte): i
  gadget oltre il ventiseiesimo (la creazione ne ha di più) scrivevano nel
  blocco successivo, e alla fine del gioco ("Exit from game" dopo la
  creazione di un personaggio) `FreeAllBlocks` seguiva un puntatore
  rovinato e il programma cadeva.  Sull'host ora riserva
  `MaxGadgets * sizeof(Gadget)`.
* L'ordine dei file (`ExNext`, `host/dos.c`): l'host dava quello di
  `readdir`, che dipende dal file system; il disco rigido a cartella di
  FS-UAE dà i nomi in ordine alfabetico inverso (provato con cinque
  personaggi `AAA`...`ZZZ` creati in un altro ordine), e l'host ora fa lo
  stesso (`scandir`).  Le liste "Add character" e "Delete character" sono
  così uguali.  Su un vero disco AmigaDOS l'ordine sarebbe quello della
  tabella di hash.

### Gioco e demo (p5b)

`host/main.c`; nei sorgenti `TimerSeed` (`blitter.c`), `MonsterTurn`
(`monster_turn.c`) e `AttackTarget` (`resolve_attack.c`), sotto `POD_HOST`
o in macro che per l'Amiga restano l'espressione originale.

**Gli stessi numeri casuali**: `POD_SEED=n` (`HostSeed`, `host/main.c`) fa
rendere a `TimerSeed` il numero `n` invece dell'ora di avvio.  Per FS-UAE
basta una copia di `build/pod` in cui `TimerSeed` (`move.l ...,d0; asl.l
#8,d0; asl.l #2,d0; add.l ...,d0; rts`) diventa `move.l #n,d0; rts` (otto
byte, nessuna rilocazione).  Con lo stesso seme le due build fanno le
stesse scelte: la stessa domanda del diario, gli stessi combattimenti della
demo colpo per colpo (il gioco non consuma numeri casuali col passare del
tempo).

**Risultato** (build Amiga del C in FS-UAE contro l'host, con
`tools/screen_compare.py`; 0% salvo dove detto; nell'esplorazione il
puntatore è largo 16 pixel ed esce dal riquadro mascherato: 0,089%,
riquadro 10,0-16,8):

```bash
G="esc ws p w4000 ws3000 l w4000 ws3000 p w4000 ws3000 a w60000 ws shot:party b w25000 \
   x return w30000 ws n w8000 ws return w20000 ws return w8000 ws shot:e0 up w3000 ws shot:e1 \
   left w3000 ws shot:e2 a w3000 ws shot:area esc w3000 ws e w10000 ws shot:camp"
SDL_VIDEODRIVER=dummy POD_SEED=0x1234 POD_DATA=hd POD_SHOTDIR=h POD_KEYS="w3000 $G w500 quit" \
    build/host/pod
DISPLAY_NUM=82 tools/uae_hd.sh hd2 u 1500 0 "w60000 $G"   # hd2/pod: build/pod con il seme
python3 tools/screen_compare.py --dirs h u -o diff
```

* Partita A, "Begin Adventuring", la domanda del diario (con lo stesso
  seme), il saluto del capitano del porto, la vista 3D in città (muri,
  cielo, terreno, porte, il mare oltre la diga) dopo una serie fissa di
  passi e svolte, la mappa dell'area, il campo (VIEW, MAGIC, ALT), la scelta
  di un personaggio, gli incantesimi da memorizzare, la scheda e gli
  oggetti: identici.
* Il giro della città con la guida (sì alla domanda), il tempio di Sune
  (il menu, la lista delle cure), le strade fino alla porta della città, il
  parco, LOOK, SEARCH, CAST e VIEW nell'esplorazione: identici; durante il
  giro alcune foto differiscono solo perché il testo della guida si stava
  ancora scrivendo (gli invii arrivano in momenti diversi), le posizioni
  dopo il giro sono le stesse.
* La demo (con lo stesso seme): tutte le schermate del primo giro hanno
  una gemella sull'host: storia, immagini, viste 3D, il combattimento con i
  ragni (icone, mappa, cursore, pannello, messaggi, "Delayed blast
  fireball", "Destruction" e le altre animazioni degli incantesimi), la
  fine del combattimento e il ritorno al titolo.  Le sole differenze sono
  fotogrammi presi a metà di un'animazione o di una dissolvenza (l'emulatore
  carica i file molto più lentamente, quindi i tempi non coincidono).
* Botteghe e combattimenti fuori dalla demo non sono stati raggiunti (le
  botteghe sono nei bassifondi, un'altra area).

**Corretti** (l'host cadeva nella demo; l'Amiga legge la memoria bassa e va
avanti):

* `MonsterTurn`: dopo tre passi bloccati `MonsterMove` lascia il bersaglio
  a `NULL` e il test seguente lo legge (già annotato come "sic"); sull'host
  `TARGET_GONE` vede il `NULL` (il risultato è comunque `NULL`).
* `AttackTarget`: un mostro senz'arma legge il tipo dell'arma pronta da un
  puntatore `NULL` (il byte di un vettore d'eccezione del 68000);
  sull'host `WEAPON_TYPE_IS` lo prende come "nessuna fionda".

Con `POD_SEED` la demo gira sull'host per 25 minuti con semi diversi senza
cadere.

### Il mouse in FS-UAE (p6a)

Solo `tools/uae_keys.py`: nessuna differenza da correggere, né nell'host né
nei sorgenti.

**Il mouse**: le parole `m160,100`, `lc`, `rc`, `ld`, `lu`, `rd`, `ru` di
`POD_KEYS` ora guidano anche il mouse dell'Amiga in FS-UAE.  Con l'input non
catturato (`automatic_input_grab = 0`) FS-UAE passa al mouse dell'Amiga gli
spostamenti del puntatore X dentro la sua finestra (768x576 a 16,22 dello
schermo di Xvfb) come movimenti relativi, un conteggio per pixel X
(`mouse_speed` 100); Intuition sposta il suo puntatore di un pixel lowres
ogni due conteggi, in orizzontale e in verticale (`PointerTicks` 1, senza
accelerazione in `devs/system-configuration`), e lo ferma ai bordi dello
schermo.  Quindi la prima parola `m` porta il puntatore X in basso a destra
della finestra e poi a 24,30, il che lascia il puntatore dell'Amiga a 0,0;
da lì il pixel x,y dello schermo è il punto X 24+2x, 30+2y.  Il puntatore X
si muove a passi di 16 pixel ogni 25 ms (FS-UAE taglia un movimento a
-128..127 e i contatori dell'Amiga sono di 8 bit per fotogramma).  I tasti
con l'estensione XTEST (`XTestFakeButtonEvent`), premuti 40 ms come
sull'host.  Provato al pixel: nella creazione il pulsante FEMALE risponde da
x 12 e da y 172 a 179 sia sull'host sia in FS-UAE (clic a 11/12, 171/172,
179/180).

Nelle foto il puntatore di FS-UAE è uno sprite (la freccia o lo scudo, a
seconda del gadget sotto) e quello dell'host è fuori dal fotogramma: prima di
`shot:` lo script lo riporta a `m0,0`, nel riquadro che
`tools/screen_compare.py` non confronta.  L'emulatore carica i file molto
più lentamente: un clic che arriva mentre il gioco legge il disco, prima
che abbia disegnato il menu seguente, va perso o tocca il menu sbagliato
(il gioco tiene un solo clic per tasto), e `ws` in FS-UAE può finire
durante una lettura che non cambia lo schermo.  Negli script quindi `lc w4000 ws3000` dopo ogni clic, `w10000`
nelle scelte del corpo e della testa, attese fisse nell'editor dell'icona
(le icone sono animate e lo schermo non è mai fermo).  Con `POD_SEED` e il
`TimerSeed` modificato in FS-UAE (parte p5b) anche le caratteristiche tirate
sono le stesse.

**Risultato** (build Amiga del C in FS-UAE con il seme 0x1234 contro l'host
con `POD_SEED=0x1234`, tutto con il mouse salvo il nome e la domanda del
diario; tutte 0%):

* Creazione con scelte non predefinite (DWARF, THIEF, CHAOTIC EVIL,
  FEMALE), REROLL STATS, MODIFY (NEXT, SUB, ADD, KEEP), DONE, il nome.
* L'editor dell'icona: TALL, i colori (2ND BODY, 1ST HEAD, la tavolozza),
  le frecce dei due cursori (WEAPON, HEAD) e il trascinamento della
  manopola, BODY PICK e HEAD PICK (scelta di un'icona, DONE, EXIT: la
  scritta EXIT è ora identica a quella dell'originale, anche con
  `orig/pod.exe` in FS-UAE), DONE, "Save MOUSE?" YES.
* Menu del party: ADD CHARACTER, "Add from where?" POOLS, la lista di 31
  personaggi con la barra di scorrimento (freccia, trascinamento della
  manopola, clic sulla barra), un clic e un doppio clic su una voce, ADD,
  EXIT; il clic su un membro del party (la scheda), ITEMS, RDY, EXIT,
  TRADE; LOAD SAVED GAME, "Load anyway?" YES, POOLS, la partita A.
* BEGIN ADVENTURING e il movimento con il mouse nella vista 3D (al centro
  avanti, a sinistra e a destra si gira, in basso dietro-front), AREA due
  volte, il clic su un personaggio della lista, VIEW, EXIT, ENCAMP.

```bash
# m, lc... come sull'host; hd2/pod: build/pod con il seme (parte p5b)
K="esc ws p w4000 ws3000 c ws m16,43 lc ws m165,79 lc ws m40,111 lc ws m40,139 lc ws \
   m40,175 lc ws m0,0 ws shot:c2 m20,191 lc ws m60,191 lc ws m0,0 shot:c4"
SDL_VIDEODRIVER=dummy POD_SEED=0x1234 POD_DATA=hd POD_SHOTDIR=h POD_KEYS="w3000 $K w500 quit" \
    build/host/pod
DISPLAY_NUM=83 tools/uae_hd.sh hd2 u 900 0 "w60000 $K"
python3 tools/screen_compare.py --dirs h u -o diff
```

Resta: il mouse nel combattimento (la mappa del bersaglio) e nelle botteghe,
non raggiunti con il mouse.

### Botteghe, templi, combattimento e salvataggi (p6b)

`tools/gen_hostdata.py` (correzione dell'host); nessun sorgente del gioco.
Tutto con i tasti, `POD_SEED=0x1234` e la copia di `build/pod` con il
seme in FS-UAE (p5b).
Le partite B-E di `SAVE/` portano dove serve:

* **C**: il saggio con HEAL TRAIN STORAGE REST MOVE ON (tempio, scuola,
  deposito, riposo); **E**: in città, un passo avanti e un mercante
  (BUY VIEW POOL APPRAISE); **D**: la mappa del mondo, dove un
  riposo di tre giorni (`e r d a a a r`) porta un combattimento con i
  giganti; **B**: un sotterraneo (non usato).

**Risultato** (0% salvo dove detto):

* Partita C: il menu del saggio, la lista delle cure, "Cast cure anyway?",
  la scheda e gli oggetti da VIEW, il deposito (VIEW, POOL), TRAIN (il
  menu del party con "Train character"), il campo e il tempo di riposo,
  MOVE ON con le destinazioni: 24 schermate identiche.
* Mercante della partita E: la lista delle merci, l'acquisto, la vendita
  (con la sua domanda), l'identificazione a pagamento, la stima delle
  gemme (APPRAISE, GEMS, il valore e la vendita), POOL, SHARE, l'uscita:
  identici dopo la correzione qui sotto.
* Combattimento della partita D: il campo, il tempo di riposo, la mappa
  del combattimento, VIEW, AIM (anche il cursore spostato), CAST (gli
  incantesimi in memoria), USE (gli oggetti), GUARD, SPEED, poi QUICK per
  tutti (nove round, Wally cade): i menu di ogni personaggio, "Continue
  battle?" alla fine, "The party has won" con l'esperienza, il tesoro
  (VIEW, TAKE, POOL e l'avviso del tesoro lasciato): identici.  Diverso
  solo il messaggio dell'incontro, che sull'host passa
  prima della foto; durante le mosse dei mostri non si fotografa
  (l'emulatore impiega una decina di minuti per il combattimento).
* Salvare dal campo (SAVE, F, "Quit game?" no) e ricaricare (LOAD, POOLS,
  F, la partita ricaricata e di nuovo in gioco): identici, salvo una foto
  presa mentre l'emulatore leggeva ancora la cartella.  I due
  `SavGamF.pty` differiscono solo nei campi puntatore dei personaggi
  (indirizzi di memoria, diversi anche fra due Amiga) e nei 412 byte di
  riempimento finali, che `WriteSaveGame` copia da `ItemDataBlock` senza
  che nessuno li rilegga; `VaultF.DAT` è identico.

**Corretto**: dopo il primo acquisto il mercante mostrava "Pooled funds:
1" e il menu con TAKE e SHARE.  Le `MemPool` hanno la mappa dei blocchi
liberi dentro la struttura (`used[1]`) e sull'Amiga i byte dopo, fino al
simbolo seguente (348 per `ItemPool`), sono suoi; `gen_hostdata.py` dava
sull'host solo la struttura (24 byte), e la mappa di `ItemPool` (448
blocchi, 56 byte) e di `EffectPool` (400) scriveva nei simboli seguenti:
il primo bit di un oggetto nuovo finiva in `PooledMoney[0]`.  Ora una
struttura che finisce con un vettore di un elemento si porta dietro i byte
dell'originale fino al simbolo seguente (`tail`), in coda alla sua run.

Note sul metodo: le parole `ws` non bastano dove l'Amiga lavora a lungo
senza fermare lo schermo (i caricamenti, i turni dei mostri, la lista dei
salvataggi): servono attese fisse lunghe (`w25000 ws3000`), che sull'host
costano solo tempo, altrimenti i tasti arrivano in un altro menu.  Con l'host
rallentato (sotto gdb, o con `POD_SHOTS` ogni 250 ms) alcuni tasti dello
script sono andati persi (il riposo di un giorno invece di tre): con le
attese normali tre prove di fila danno le stesse schermate.

```bash
# il combattimento (le prove avevano anche VIEW, AIM, CAST, USE prima di GUARD)
L="esc ws p w4000 ws3000 l w4000 ws3000 p w4000 ws3000"
K="$L d w60000 ws b w25000 x return w30000 ws e w5000 ws r w3000 ws d w500 a w500 a w500 \
   a w500 ws r w25000 ws3000 shot:fight s w3000 ws f w2000 ws esc w3000 ws g w25000 ws3000 \
   q w25000 ws3000 q w25000 ws3000 q w25000 ws3000 q w25000 ws3000 q w200000 ws3000 \
   q w600000 ws3000 shot:end n w30000 ws3000 shot:won return w30000 ws3000 shot:treasure"
SDL_VIDEODRIVER=dummy POD_SEED=0x1234 POD_DATA=hd POD_SHOTDIR=h POD_KEYS="w3000 $K w500 quit" \
    build/host/pod
DISPLAY_NUM=84 tools/uae_hd.sh hd2 u 3000 0 "w60000 $K"   # hd2/pod: build/pod con il seme
python3 tools/screen_compare.py --dirs h u -o diff
```

Resta: la fuga dal combattimento, il mouse nelle botteghe.

## Fase 6 (macOS e Windows)

### Indirizzi, contesti e macOS

`include/pod_types.h`, `host/memory.c`, `host/sysmem.c` e `host/sysmem.h`
(nuovi), `host/context.c` (nuovo), `host/runtime.c`, `host/exec.c`,
`host/records.c`, `tools/gen_hostdata.py`, il `Makefile`; nei sorgenti le
chiamate dei gestori e delle callback dei gadget (`src/gadget_handlers.c`,
`wait_gadget_event.c`, `draw_gadgets.c`, `slider.c`, con macro che per
l'Amiga sono l'espressione originale).

Fino alla fase 5 la build host funzionava perché tutta la memoria del
gioco stava sotto i 2 GB: eseguibile senza PIE e area `MAP_32BIT`.  Su
macOS arm64 il PIE è obbligatorio e l'immagine sta sopra i 4 GB (dopo
`__PAGEZERO`); su Windows x64 l'eseguibile parte da 0x140000000 (o da un
indirizzo casuale con ASLR); nessuno dei due ha `MAP_32BIT`.

* **La finestra**: ogni indirizzo che il gioco vede sta in una finestra di
  2 GB che non comincia per forza da 0.  `ADDR_TO_LONG(p)` è sull'host la
  distanza di `p` dalla base della finestra (`HostAddrToLong`: `NULL` dà
  0, un indirizzo fuori dalla finestra ferma il programma con un
  messaggio), `LONG_TO_ADDR(tipo, n)` la base più `n` (0 dà `NULL`); per
  l'Amiga restano i casti di prima.  La base è un multiplo di 64 KB (la
  granularità di `VirtualAlloc`) sotto tutto: le distanze sono positive,
  mai 0, e allineate come gli indirizzi, quindi allineamenti, confronti
  con segno, sottrazioni (`GlibReadItem`), le due word di un puntatore e i
  long passati al driver della musica (`SndCommandArg`) funzionano come
  prima.  Ogni numero a 32 bit va in un indirizzo e torna uguale: i
  puntatori dei record (`host/records.c`) si leggono con `LONG_TO_ADDR` e
  si scrivono con `ADDR_TO_ULONG`, così il numero di oggetti tenuto in
  `Player.items` di un file di personaggio o un puntatore vecchio di una
  partita salvata ripassano invariati.  Gli altri usi controllati: `BADDR`
  (sull'host numeri di `host/dos.c`), `GADGET_INDEX` (sottrazione di
  puntatori), `VA_ADDR` (puntatore intero), il blitter e Paula (`BLTxPT`,
  `AUDxLC` scritti e riletti con le due macro), `CheckIO`, `AddTask`, il
  gestore di input (il valore reso torna con `LONG_TO_ADDR`), gli
  allineamenti con `uintptr_t` (indirizzi veri).  `LONG` e `ULONG` sono
  sull'host `int32_t` e `uint32_t` (prima `long`: 8 byte su Linux e macOS,
  4 su Windows): una sola disposizione delle strutture e l'aritmetica a 32
  bit dell'Amiga (cambia solo `Player.experience` e i dati `LONG` di
  `hostdata.c`, che ora hanno la dimensione dell'originale).
* **Cosa c'è nella finestra**: l'immagine dell'eseguibile (codice, dati, i
  testi e le funzioni di cui il gioco tiene l'indirizzo) e l'area di 256 MB
  di `host/memory.c` (stack del gioco e dei task, tutte le allocazioni di
  AmigaOS).  `host/sysmem.c` trova l'immagine (Linux: `__executable_start`
  e `_end` del linker; macOS: i segmenti dell'eseguibile, dall'intestazione
  Mach-O `_mh_execute_header`, fase 7; Windows: `GetModuleHandleW(NULL)` e `SizeOfImage`) e riserva l'area
  a un indirizzo scelto (`mmap` con `MAP_FIXED_NOREPLACE` su Linux, `mmap`
  con l'indirizzo come suggerimento su macOS, `VirtualAlloc` su Windows),
  prima 64 MB sotto l'immagine e poi sempre più in basso a passi di 16 MB,
  poi sopra; si prende il primo posto libero in cui immagine e area stanno
  in 2 GB, altrimenti il programma si ferma con un messaggio.
  `host/sysmem.c` include solo intestazioni di sistema (`<windows.h>` non
  si può mescolare con i nomi del gioco).  Con `POD_TRACE=1` la prima riga
  dice dove sono immagine, area e base.
* **I contesti** (`host/context.c`): al posto di `ucontext` (deprecato su
  macOS, assente su Windows) un cambio di contesto nostro, in assembler
  dentro il file C: salva sullo stack che lascia i registri che una
  chiamata deve conservare, ne tiene lo stack pointer e prende quello
  dell'altro (`HostContextMake`, `HostContextSwitch`).  x86-64 System V:
  rbx, rbp, r12-r15, MXCSR, control word x87.  Win64: in più rdi, rsi,
  xmm6-xmm15 e i campi del TEB che descrivono lo stack del thread (base,
  limite, `DeallocationStack`), che seguono lo stack del contesto: le sonde
  dello stack e il dispatcher delle eccezioni guardano lì.  AArch64:
  x19-x29, lr, sp, d8-d15, FPCR; x18 non si tocca (è del sistema su macOS).
  Un contesto nuovo parte da un piccolo stub che azzera il frame pointer
  (fine del backtrace) e ferma il programma se la funzione d'ingresso
  ritorna.  Gli stack vengono dall'area.  Linux usa lo stesso codice (la
  versione System V è provata da tutte le prove dell'host).
* **I gadget**: `GadgetHandler` e `GadgetCallback` erano tipi con `...`,
  mentre i gestori e le callback sono definiti con parametri fissi.  Su
  macOS arm64 gli argomenti variabili vanno sullo stack e quelli fissi nei
  registri: le chiamate attraverso quei tipi non sarebbero arrivate.
  Sull'host i due tipi hanno ora i parametri fissi (il messaggio o
  l'indice e due word) e le 32 chiamate passano per `GADGET_HANDLERn` e
  `GADGET_CALLBACKn` (n argomenti; sull'host le word mancanti sono 0, sulle
  altre piattaforme erano un valore indefinito, sull'Amiga ciò che c'era
  sullo stack).
* **Il generatore dei dati**: i nomi dentro le run (`.set` in
  `hostdata.c`) passano per `SYM("nome")`, che aggiunge il prefisso dei
  simboli C dell'assemblatore (`__USER_LABEL_PREFIX__`: `_` su macOS, niente
  su Linux e Windows).

**Linux**: `make host` resta senza PIE (le stesse schermate di prima, la
finestra parte da sotto 0x400000); `make host HOST_PIE=1` fa un PIE in
`build/host-pie` (immagine a 0x55..., area sotto di lei, tutto sopra i 4 GB:
quello che succede su macOS).  Prove fatte con le due build:
`POD_TEST_DISPLAY`, `POD_TEST_OBJECTS`, `POD_TEST_SOUND`, `POD_TEST_RECORDS`
con `tools/check_records.py` (0 differenze), `tools/host_test_p2c.sh` (con
`HOST_PIE_FLAGS="-fpie -pie"` per il PIE), le schermate degli script di p5a,
p5b e p6a (party, partita A caricata, esplorazione, mappa, campo,
creazione col mouse) e della demo con `POD_SEED`, confrontate byte per
byte con quelle della build di prima: identiche.  Nella demo, presa ogni
250 ms per 4 minuti, le foto senza una gemella identica nell'altra serie
sono tante quante fra due esecuzioni della build di prima (animazioni
prese in momenti diversi); due demo di 10 minuti con altri semi (PIE e no)
finiscono senza errori.  "Load saved game" A e "Save current game" in B:
`tools/check_records.py` non trova differenze.  `make host` resta senza
PIE (la configurazione confrontata con FS-UAE nelle fasi 2-5); il PIE si
prova con `HOST_PIE=1`.

**macOS** (non provato: qui non c'è un Mac né l'SDK):

```bash
brew install sdl2 python && pip3 install pycparser
make mac                                    # build/mac/pod, clang, sempre PIE
SDL_VIDEODRIVER=dummy POD_TEST_OBJECTS=1 POD_DATA=<cartella del gioco> build/mac/pod
POD_DATA=<cartella del gioco> build/mac/pod
```

`make mac` è `make host HOST_MAC=1 HOST_CC=clang` con `sdl2-config` di
Homebrew; clang non ha `-fno-toplevel-reorder` (tiene comunque l'ordine
delle definizioni, e `HostDataCheck` controlla i posti all'avvio).  Provato
quanto si può qui: `make mac` con il clang di Linux (PIE, senza
`-fno-toplevel-reorder`) passa tutte le prove `POD_TEST_*`; `src/*.c`,
`hostdata.c`, `records_table.c` e i file host di questa parte compilano
senza errori con `clang --target=arm64-apple-macos11 -fsyntax-only` (con
le sole intestazioni del compilatore e piccole intestazioni sostitutive per
la libreria C); `host/context.c` e `host/sysmem.c` si assemblano per
`arm64-apple-macos11`, `x86_64-apple-macos11` e `aarch64-linux-gnu`
(`host/sysmem.c` con intestazioni Mach-O sostitutive scritte a mano).  Da
provare su un Mac: il cambio di contesto AArch64, il posto dell'area
(il suggerimento di `mmap`), il resto dello strato host con l'SDK vero, il
suono e la finestra.

**Windows**: il ramo di `host/sysmem.c` e il cambio di contesto Win64 sono
provati sotto wine con programmi di prova a parte (200000 cambi fra due
contesti, `alloca` di 200 KB con le sonde dello stack sullo stack nuovo,
un'eccezione e un accesso a `NULL` presi da un gestore vettoriale mentre
gira il contesto, xmm6 conservato, il TEB rimesso a posto; l'area riservata
sotto l'immagine a 0x140000000).  La build completa è della parte che segue.

### Windows (mingw-w64, prove sotto wine)

Il `Makefile` (`make win`), `host/platform.h` (nuovo), `host/dos.c`,
`host/main.c`, `host/display.c`, `tools/host_test_p2c.sh`; nei sorgenti `src/disk_requests.c`,
`include/pod_libc.h` e `include/pod_regs.h` (forme host o espressioni che
per l'Amiga danno lo stesso codice).

```bash
make win          # build/win/pod.exe e build/win/SDL2.dll (oggetti in build/win/)
make win SDL2_MINGW=<SDL2-2.x.y/x86_64-w64-mingw32 del pacchetto "devel mingw" di SDL2>
SDL_VIDEODRIVER=dummy POD_DATA='Z:\percorso\della\copia' wine64 build/win/pod.exe
WINE=/usr/lib/wine/wine64 tools/host_test_p2c.sh win
```

* **La build**: `x86_64-w64-mingw32-gcc` con gli stessi avvisi della build
  Linux (nessuno), gli stessi `src/*.c` e `host/*.c`; `hostdata.c` e
  `records_table.c` sono rigenerati in `build/win/` (con `LONG` a 32 bit
  sono uguali a quelli di Linux).  Si collega con `-lmingw32 -lSDL2main
  -lSDL2`, sottosistema console (`stdout` e `stderr` restano visibili per
  le tracce e le prove); `SDL2.dll` è copiata accanto a `pod.exe` durante
  la build e non va nel repository, il pacchetto di SDL2 si indica con
  `SDL2_MINGW` (di default l'ultimo in `/home/user/sdl2-mingw`).
* **La memoria**: l'eseguibile resta all'indirizzo di default (0x140000000)
  con ASLR (`DYNAMIC_BASE`, `HIGH_ENTROPY_VA`): la finestra di 2 GB della
  parte precedente si adatta a qualunque posto dell'immagine, quindi non
  serve un `--image-base` basso né togliere l'ASLR, che dipenderebbero da
  cosa il sistema ha già caricato là.  Sotto wine: programma a
  0x140000000, area a 0x12c000000, finestra da 0x12bff0000.
* **POSIX** (`host/platform.h`): `mkdir` con un argomento solo, `O_BINARY`
  in ogni `open` (`fopen` erano già `"rb"` e `"wb"`), `access`/`W_OK` da
  `<io.h>`; `POD_DATA` può usare `\` (`Z:\home\...`) o `/`: `host/dos.c`
  cerca l'ultimo separatore con `HOST_IS_SEP`.  L'elenco di `ExNext`
  (cartella in ordine alfabetico inverso, senza i nomi nascosti) è ora
  fatto in `host/dos.c` con `readdir` e `qsort`, su ogni sistema (Windows
  non ha `scandir`).  Thread, mutex, tempo e attese erano già di SDL
  (`custom.c`, `events.c`); segnali non ce ne sono; `getenv` funziona.
* **`long` a 32 bit (LLP64)**: controllati tutti i `long`, `%ld` e
  `unsigned long` di `host/` e `include/`: le tracce passano per casti
  espliciti, `LONG`/`ULONG` sono `int32_t`/`uint32_t` (parte precedente).
  Corretti: `getreg()` (`HostGetReg` rende un `long`, che a volte il gioco
  prende come puntatore) passa per `intptr_t`; `strlen` di `pod_libc.h` ha
  sull'host il `size_t` del sistema; `POD_SEED` letto con `strtoll`
  (`strtol` si ferma a 0x7fffffff); in `CheckSaveDisk` l'allineamento
  `& ~3UL` (0xfffffffc a 32 bit, esteso con zeri a 64) toglieva la metà alta
  dell'indirizzo del buffer sullo stack del gioco, che su Windows sta sopra
  i 4 GB: il programma cadeva in `Info` all'apertura del menu del party.
  Ora `& ~(uintptr_t)3` (sull'Amiga la stessa costante).  Gli altri
  allineamenti di `src/` usano `~3L` e `~1L`, con segno, che si estendono
  bene.
* `POD_SHOTS=cartella:ms`: i due punti separano l'intervallo solo se
  dopo ci sono cifre (`POD_SHOTS='Z:\foto:2000'`, `POD_SHOTS='Z:\foto'`).

**Risultato** (wine 9, `SDL_VIDEODRIVER=dummy`, `SDL_AUDIODRIVER=dummy`,
`POD_MUTE=1`, ogni prova su una copia nuova di `build/uae/hd`, `POD_DATA`
sia con `/home/...` sia con `Z:\home\...`):

* `POD_TEST_OBJECTS`, `POD_TEST_DISPLAY`, `POD_TEST_RECORDS`,
  `POD_TEST_SOUND`: codice 0, stesso testo che su Linux (salvo le durate
  misurate dei campioni); `tools/host_test_p2c.sh win`: 0 falliti.
* I file scritti da `POD_TEST_RECORDS` su Windows e su Linux:
  `tools/check_records.py` campo per campo, nessuna differenza (i byte
  diversi sono solo i campi puntatore).
* Gli stessi script `POD_SEED=0x1234 POD_KEYS` su Linux e su Windows,
  foto confrontate pixel per pixel, tutte identiche: partita A, party,
  esplorazione, mappa, campo (p5b); creazione col mouse (p6a); il mercante
  della partita E (sì, BUY con l'acquisto, VIEW, APPRAISE, POOL); il
  combattimento della partita D fino a tesoro (p6b, una ventina di minuti);
  SAVE dal campo in F.
* Salvataggi incrociati: `SavGamF.pty` di Windows e di Linux senza
  differenze per `tools/check_records.py`, `VaultF.DAT` identico; la
  partita F salvata da Windows caricata su Linux e quella di Linux caricata
  su Windows danno le stesse schermate di ognuna caricata dalla sua build
  (salvo il cursore lampeggiante della domanda del diario, preso in
  momenti diversi).
* La demo con `POD_SEED=0x4321` per 6 minuti, una foto ogni 2 s
  (`POD_SHOTS`) e `POD_WAV`, insieme su Linux e su Windows: nessun errore;
  66 foto di Linux su 82 hanno una gemella identica fra quelle di Windows,
  63 su 82 fra due esecuzioni su Linux (le altre sono animazioni prese in
  momenti diversi).  `tools/audio_compare.py` sui due WAV: rapporto di
  tempo 1,0001, stessa altezza, spettro entro 0,4 dB.

Resta da provare su un Windows vero: la finestra e il suono (sotto wine
solo i driver `dummy` di SDL), la tastiera e il mouse reali.

## Fase 7 (rifinitura)

### Finestra, tastiera, controller e suono (r1)

Ciò che il giocatore vede e tocca: `host/display.c`, `host/events.c`,
`host/audio.c`, `host/devices.c` (console e gameport), con le prove in
`host/display_test.c` e `host/tests/p2c_test.c`.  Il comportamento di
default resta scriptabile: le foto (`POD_SCREENSHOT`, `POD_SHOTS`,
`shot:`) sono sempre il fotogramma 320x200 del gioco, non la finestra
ingrandita, e i tasti di `POD_KEYS` si leggono per posizione come prima.

**Finestra** (`host/display.c`):

* Ridimensionabile; il fotogramma è disegnato con un `SDL_Renderer` (una
  texture 320x200 ingrandita senza filtro, pixel più vicino; se il renderer
  non c'è, con `SDL_BlitScaled` nella superficie della finestra) nel
  rettangolo più grande con le sue proporzioni, centrato, con bande nere.
* `POD_ASPECT=square` (default: un pixel dell'Amiga è un quadrato del PC,
  i pixel restano tutti uguali) o `amiga` (320x200 riempie un'immagine 4:3
  come su un monitor NTSC: il pixel è 1,2 volte più alto che largo; con un
  ingrandimento non intero alcune righe sono più alte di altre).
* `POD_INTEGER=1`: solo ingrandimenti interi (con `amiga` ogni pixel è
  n × round(1,2 n), cioè 4×5 su 1920x1080); se la finestra è più piccola
  del fotogramma, quello che ci sta.
* `POD_SCALE=n`: la finestra n volte il fotogramma all'avvio; senza, il
  più grande multiplo intero che sta nell'area utile del desktop con 40
  pixel per la barra del titolo (5 su 1920x1080, 3 su 1024x768).
* `POD_FULLSCREEN=1`: schermo intero all'avvio (`SDL_WINDOW_FULLSCREEN_DESKTOP`,
  la risoluzione del desktop non cambia); **F11** e **Alt+Invio**
  passano da finestra a schermo intero e ritorno.  F11 prima era il tasto
  Help dell'Amiga: il gioco non lo usa (`GetKey` dà 0 per `CSI ? ~`).
* Il mouse: le posizioni della finestra tornano ai pixel del fotogramma
  attraverso lo stesso rettangolo (`HostDisplayWindowToScreen`), le bande
  nere vanno al bordo più vicino.  Il puntatore resta quello di prima: il
  cursore SDL fatto dallo sprite di `SetPointer` (sprite vuoto = nessun
  cursore, `ClearPointer` = cursore di sistema, come l'Amiga mostra e
  nasconde lo sprite 0), ora ingrandito come l'immagine (rifatto quando la
  finestra cambia misura).
* Il titolo della finestra mostra per 2 s il volume cambiato ("volume
  60%") e "muted" finché il suono è spento.

**Tastiera** (`host/events.c`, `host/devices.c`): il gioco legge i
caratteri dalla console (`GetKey`) e dall'input handler solo lo shift.  I
tasti vanno all'input handler per posizione (il codice raw del tasto
Amiga nello stesso posto, tastiera US), ma i **caratteri** seguono la
tastiera dell'utente: per un tasto del blocco principale (raw `$00-$3A`,
non il tastierino) la console riceve il carattere dell'evento
`SDL_TEXTINPUT` di SDL invece di quello della keymap US, così su AZERTY,
QWERTZ o italiana si ottiene la lettera (o il simbolo, anche con AltGr)
che si preme; solo l'ASCII stampabile (il gioco non ha altro).  Restano
per posizione: Ctrl senza AltGr (Ctrl-C), il tastierino (rimappato dal
gioco per i movimenti), frecce, tasti funzione, Esc, Invio, spazio, e i
tasti di `POD_KEYS` (campo `windowID` degli eventi dello script).  Il
testo di un tasto letto per posizione è scartato (il tastierino non
scrive anche la cifra).  Finché SDL non ha dato nessun testo (un sistema
che non lo manda) un tasto senza testo dopo 100 ms dà il carattere US;
dopo, un tasto senza testo (un tasto morto) non scrive niente.  Le
lettere accentate composte non arrivano (non sono ASCII).
`POD_KEYMAP=us`: tutto per posizione, come prima.  Scelta: la keymap
posizionale tiene i tasti del gioco (tastierino, frecce) dove stanno sulla
tastiera dell'Amiga, il testo di SDL dà i caratteri giusti dei nomi e
delle risposte senza tabelle per ogni tastiera.

**Tasti dell'host** (non arrivano al gioco, che non li usa): F11 e
Alt+Invio schermo intero, **PagSu**/**PagGiù** volume ±10, **F12** suono
spento/acceso.

**Game controller** (`SDL_GameController`, aggiunto e tolto a caldo;
`POD_JOYSTICK=0`: il sottosistema non parte): il gioco non apre mai il
joystick (`OpenGamePort` non è chiamata, docs/UNUSED.md), quindi il
controller fa mouse e tasti:

| controller | gioco |
|---|---|
| stick sinistro (o destro) | puntatore (fino a 6 pixel per vertical blank, risposta quadratica, zona morta 8000) |
| A / B | tasto sinistro / destro del mouse |
| croce | frecce (ripetute dopo 400 ms, ogni 100 ms) |
| X, Start | Invio |
| Y, Back | Esc |

Lo stick sposta anche il cursore dell'host (`SDL_WarpMouseInWindow`, solo
con la finestra attiva), perché il puntatore che si vede è il cursore SDL.
`gameport.device` ora c'è davvero: `GPD_SETCTYPE`/`GPD_ASKCTYPE`,
`GPD_SETTRIGGER`/`GPD_ASKTRIGGER`, `CMD_CLEAR`; con un tipo joystick
impostato dal gioco (`GPCT_ABSJOYSTICK` come in `OpenGamePort`) la croce
(o lo stick sinistro) e A diventano il joystick: `GPD_READEVENT` finisce
al cambio successivo di direzione o tasto voluto dal trigger, con una
`struct JoyEvent` (`IECLASS_RAWMOUSE`, `IECODE_LBUTTON` e rilascio,
x/y −1, 0, 1), e non vanno più a mouse e frecce.  Il timeout del trigger
è venuto nella fase 8 (g3).

**Suono** (`host/audio.c`): `POD_VOLUME=0..100` (default 100) è il volume
dell'uscita SDL, non di `POD_WAV` (che resta il suono dell'Amiga, per i
confronti); l'ampiezza è (volume/100)², così 50 suona circa la metà
(−12 dB); il guadagno arriva al valore nuovo in circa 10 ms (nessun
clic); spento, l'emulazione continua.  `POD_FOCUS_MUTE=1`: niente suono
mentre la finestra non ha il focus (non è il default: non serve
all'emulazione).

**Finestra ridotta a icona**: il gioco si ferma (`POD_PAUSE=0`: no).
L'orologio dell'host si ferma con lui (`counter_start` avanza del tempo
della pausa), quindi per il gioco non passa tempo: vertical blank,
`TR_ADDREQUEST`, musica e `TR_GETSYSTIME` riprendono da dove erano, il
dispositivo audio è in pausa e riparte con la coda che aveva.  Innocuo
per i tempi del gioco; l'ora di `TR_GETSYSTIME` resta indietro della
durata della pausa (il gioco la usa solo per il seme).

**Correzioni**: `POD_TEST_DISPLAY` lasciava acceso il DMA del canale audio
1 (prova di DMACON).  Il sottosistema dei controller parte prima che
l'orologio cominci: sotto wine ci mette quasi 100 ms, e partito dopo
faceva recuperare al primo poll i vertical blank di quel tempo (la prova
`vblank` ne contava 28 invece di 25).

**Prove**:

* `tools/host_test_p2c.sh` (anche `win`): oltre alle prove di prima,
  `layout` (tasti con il loro `SDL_TEXTINPUT`: AZERTY, shift, AltGr, un
  tasto morto, Ctrl-C, il tastierino, lo spazio, il carattere US prima
  che arrivi testo), `keymap_us`, `pad` (croce, A, X, lo stick che sposta
  il puntatore), `gameport` (`GPD_READEVENT` dal controller), `pause` (400
  ms da ridotta a icona: il gioco ne vede meno di 100), `host_keys`
  (volume, muto, F11: niente al gioco); eventi SDL iniettati con
  `SDL_PushEvent`.
* `POD_TEST_DISPLAY=1` prova anche la finestra (driver dummy) a sei
  misure: immagine centrata, proporzioni di `POD_ASPECT`, multipli interi
  con `POD_INTEGER=1`, il viaggio pixel → finestra → pixel, i pixel letti
  dal renderer uguali a quelli del fotogramma, le bande nere; da provare
  con le quattro combinazioni:

```bash
for a in "" POD_ASPECT=amiga POD_INTEGER=1 "POD_INTEGER=1 POD_ASPECT=amiga"; do
    env $a SDL_VIDEODRIVER=dummy POD_TEST_DISPLAY=1 POD_DATA=hd build/host/pod
done
```

* Su un X vero (Xvfb con `SDL_VIDEODRIVER=x11`, clic di `xdotool`): con la
  finestra portata a 1000x700 i clic al centro e negli angoli arrivano al
  gioco a 160,100, 0,0 e 319,199; F11 porta a 1280x1024 (immagine
  1280x800 a 0,112) e il clic al centro dà ancora 160,100; Alt+Invio
  torna alla finestra.  Gli eventi `SDL_TEXTINPUT` arrivano subito dopo il
  tasto e la console usa il loro carattere (la tastiera di Xvfb qui non si
  lascia cambiare in AZERTY: la parte della tastiera è provata con gli
  eventi iniettati).
* Suono con `SDL_AUDIODRIVER=disk`: con `POD_VOLUME=50` il file del driver
  ha RMS e picco 0,25 volte quelli con 100, il WAV di `POD_WAV` è uguale.
* Gli script `POD_SEED=0x1234 POD_KEYS` della partita A (p5b) e della
  creazione col mouse (p6a, fino al nome): foto identiche byte per byte a
  quelle di prima, su Linux e su Windows (wine).

Resta: provare tastiere vere non US, un controller vero, la riduzione a
icona con un window manager e l'audio su una scheda vera (qui solo
eventi iniettati, Xvfb e i driver `dummy`/`disk`).

### macOS e prove senza i file del gioco (r3)

`tests/portable/` (nuovo), `.github/workflows/port.yml` (nuovo),
`host/mac/` (nuovo: `Info.plist`, `launcher.sh`, `make_app.sh`),
`host/sysmem.c`, la sezione "phase 7" del `Makefile`.  Lo scopo: poter
verificare il port su un Mac o su un Windows vero, e in integrazione
continua, senza i file del gioco e senza `orig/`.

```bash
make check-portable           # le prove compilate con HOST_CC ed eseguite qui
make check-portable HOST_CC=clang
make check-portable-win       # mingw-w64, eseguite sotto wine (XDG_RUNTIME_DIR scrivibile)
make check-cross              # macOS arm64/x86-64 e AArch64 Linux con clang, senza SDK
make host-ci                  # (e mac-ci, win-ci) l'eseguibile senza orig/: si collega, non gira
make mac-app                  # su un Mac: build/mac/Pools of Darkness.app
```

* **Le prove** (`tests/portable/`, una riga di riassunto ciascuna, codice
  0 se tutto passa; nessun dato del gioco, nessuna finestra):
  * `test_context`: `host/context.c` da solo.  Un milione di cambi fra due
    contesti e un anello di 64 contesti; i registri che una chiamata deve
    conservare riempiti in assembler con valori noti attorno a ogni cambio
    e confrontati al ritorno, ciascun contesto con i suoi (System V: rbx,
    rbp, r12-r15; Win64: in più rdi, rsi e xmm6-xmm15 nelle due metà;
    AArch64: x19-x28, x29, d8-d15), 40000 cambi; il modo di arrotondamento
    di ogni contesto (MXCSR e x87, FPCR) e quello ereditato da un contesto
    nuovo; ricorsione profonda con `alloca` sullo stack nuovo e cambi a
    metà, più un `alloca` di 256 KB (su Windows le sonde dello stack contro
    i limiti del TEB); `test_context --return`: una funzione d'ingresso
    che ritorna chiude il programma con codice 70.  Compilata a `-O2` e a
    `-O0`.  Provata a rovescio: senza `ldmxcsr` nel cambio la prova del
    modo fallisce, senza il ripristino di rbx il programma cade.
  * `test_window`: `host/memory.c` e `host/sysmem.c`.  La base è un
    multiplo di 64 KB sotto l'immagine e la finestra sta in 2 GB; primo e
    ultimo byte dell'immagine, una funzione, dati, BSS, un letterale, le
    allocazioni (allineate, azzerate, fino all'ultimo byte dell'area) hanno
    distanze positive, allineate come l'indirizzo, e tornano uguali;
    `NULL` è 0 nei due sensi; ogni numero a 32 bit (i bordi 1, 0x7fffffff,
    0x80000000, 0xffffffff e 100000 a caso) va in un indirizzo e torna;
    un indirizzo sotto la base o 4 GB sopra ferma il programma
    (`HostFatal`); `AvailMem`.  Su Linux in quattro versioni: quella di
    default del compilatore, senza PIE, con PIE (immagine sopra i 4 GB come
    su macOS) e con `POD_SYSMEM_HINT_ONLY` (l'indirizzo di `mmap` è solo un
    suggerimento, come su macOS; la prova occupa prima i 512 MB sotto
    l'immagine, così i primi tentativi finiscono altrove e vanno scartati).
  * `test_records`: le macro di `include/pod_endian.h` (anche non
    allineate) e i convertitori di `host/records.c` con le tabelle di
    `tools/gen_records.py`, su record sintetici: `gen_records_expect.py`
    legge `tools/structs.json` (nostro) e scrive per Effect, Item e Player
    un record di byte inventati e il valore atteso di ogni campo, calcolato
    indipendentemente dal generatore (che legge le intestazioni C).
    Controllati: ogni campo in big-endian e in little-endian (il file dei
    mostri della versione PC), il ritorno al formato del file byte per
    byte, la parte di un Item (`REC_ItemDisk`) senza toccare il resto,
    `FILE_READ_RECORD`/`FILE_WRITE_RECORD` anche con una lettura corta, gli
    array di numeri girati sul posto, `RECORD_OFFSET`.
  * `test_blitter`: il blitter di `host/custom.c` con blit noti (copia,
    cancellazione con BZERO, copia spostata con le maschere, riempimento
    inclusivo ed esclusivo) e 3000 blit a caso (canali, minterm,
    spostamenti, maschere, moduli, discendenti, riempimento) confrontati con
    un blitter di riferimento scritto bit per bit nella prova, puntatori
    finali compresi; Paula (`host/audio.c`) con un'onda quadra di 4 byte
    suonata dal DMA del canale 0 dai soli registri, filtri spenti, verso un
    WAV: frequenza (clock / (periodo * byte)), livello (campione * volume),
    il canale 0 solo a sinistra, il canale 1 a metà volume solo a destra.
    Provata a rovescio: un minterm sbagliato o il riempimento senza FCI
    falliscono.  Usa SDL solo per gli atomici (niente audio: `POD_MUTE`).

  Risultato qui: `make check-portable` con gcc e con clang e `make
  check-portable-win` sotto wine, 0 falliti (Linux: 6 registri controllati,
  Win64: 18).

* **AArch64**: qui non ci sono né un compilatore incrociato né qemu-user
  (e non si installano).  La parte AArch64 di `test_context` (registri
  x19-x29 e d8-d15, FPCR) si assembla con `make check-cross` per
  `arm64-apple-macos11` e `aarch64-linux-gnu`, e si collega per macOS con
  `ld64.lld`; gira su un Mac con `make check-portable` (o nel lavoro
  `macos-latest` dell'integrazione continua).

* **`make check-cross`** (`tests/portable/cross_check.sh`): `clang
  -fsyntax-only` per `arm64-apple-macos11` e `x86_64-apple-macos10.13` di
  tutti i `src/*.c` (con le opzioni degli oggetti del gioco), `host/*.c`
  (con `POD_HOST_LAYER`), `records_table.c`, `hostdata.c` se c'è
  `orig/pod.exe`, e delle prove, con gli avvisi come errori; `clang -c` di
  `host/context.c`, `host/sysmem.c` e `test_context.c` per i due macOS e
  per `aarch64-linux-gnu`, con i simboli che devono definire (e
  `__mh_execute_header` usato da `sysmem.c`); infine `test_context` e
  `test_window` collegati per macOS con `ld64.lld` contro una
  `libSystem` inventata (solo per vedere che ogni simbolo si risolve: qui
  non girano).  Le intestazioni di sistema sono quelle sostitutive di
  `tests/portable/macsdk/` (scritte per il progetto dalle interfacce
  pubbliche, con i rinomi dell'SDK vero: `__asm("_" "opendir"
  "$INODE64")` su x86-64, `__DARWIN_EXTSN`); SDL2 è quella installata, con
  una configurazione macOS sostitutiva.  Senza `POD_HOST_LAYER` (parte di
  rilascio di questa fase: le parole chiave SAS/C di
  `host/sasc_keywords.h` definite dopo le intestazioni di sistema) la
  prova x86-64 si ferma su `dirent.h`, come farebbe l'SDK vero.  Risultato:
  0 falliti.

* **Integrazione continua** (`.github/workflows/port.yml`; il repository
  non ha ancora un remoto: il workflow gira quando lo si mette su GitHub).
  Di `orig/` ha bisogno solo `hostdata.c` (`tools/gen_hostdata.py` legge la
  hunk DATA di `orig/pod.exe`); `records_table.c` viene dalle intestazioni.
  Senza `hostdata.c` l'eseguibile non si collega: `make host-ci`,
  `mac-ci` e `win-ci` usano al suo posto `tests/portable/gen_link_stub.py`,
  che definisce gli stessi simboli (gli oggetti `extern` dei sorgenti che
  `tools/names.json` nomina) come byte a zero e un `HostDataCheck` che
  ferma il programma con codice 70: si prova che tutto compila e che ogni
  simbolo si risolve, non il gioco.  I lavori: Linux con gcc e clang
  (`check-portable`, `host-ci` senza PIE e con PIE con `-Werror`, il
  programma che si ferma con 70, `tools/host_test_p2c.sh`, `check-cross`);
  mingw-w64 su Linux con il pacchetto mingw di SDL2 e le prove sotto
  wine; Windows con MSYS2 mingw64 (prove native, `win-ci`,
  `host_test_p2c.sh win` con `WINE=env`); macOS `macos-latest` (arm64) e
  `macos-15-intel` (l'etichetta dei runner Intel può cambiare) con SDL2 di
  Homebrew: prove, `host_test_p2c.sh`, `mac-ci`, `mac-app-ci` con la firma
  verificata e l'eseguibile del pacchetto che carica la SDL2 del pacchetto.
  La build Amiga (SAS/C sotto vamos) non c'è.  Con `-O2` gcc trova tre
  avvisi in `src/` (`combat_map.c`: `DiseaseEffects[4]` letto fuori dalla
  tabella, segnato "sic"; due variabili forse non inizializzate in
  `combat_spell_targets.c` e `combat_sweep.c`), per questo l'integrazione
  continua usa `-O0 -g -Werror`, l'ottimizzazione della build host.
  Provato qui in un clone pulito senza `orig/`: `host-ci` (gcc e clang,
  con e senza PIE), `win-ci`, `check-portable`, `check-cross` passano; il
  YAML è letto senza errori da PyYAML.

* **macOS, `host/sysmem.c` e `host/context.c` riletti**:
  * l'immagine si trova ora dall'intestazione Mach-O dell'eseguibile
    (`_mh_execute_header`, il simbolo del linker) e lo slide dal segmento
    che mappa l'inizio del file (`__TEXT`): l'immagine 0 di dyld non è
    garantita essere l'eseguibile.  `__PAGEZERO` e ogni segmento senza
    accesso restano fuori;
  * `mmap` senza `MAP_FIXED` prende l'indirizzo come suggerimento: se il
    posto è libero lo usa, altrimenti cerca il primo posto libero più in
    alto.  Il primo tentativo di `host/memory.c` (sotto l'immagine, dentro
    `__PAGEZERO`, i primi 4 GB) dà quindi il primo posto libero sopra,
    di norma subito dopo l'immagine o le sue librerie, che `try_arena`
    accetta se la finestra lo contiene (altrimenti lo rilascia e prova
    oltre).  Mai `MAP_FIXED` (sostituirebbe quello che c'è);
  * `MAP_JIT` non serve (nessun codice generato); le pagine di 16 KB di
    arm64 dividono la granularità di 64 KB, i passi di 16 MB e l'area;
  * `MAP_ANONYMOUS` è definito dall'SDK (e da qui in poi, se mancasse,
    `MAP_ANON`);
  * `host/context.c`: x18 non è toccato, sp resta allineato a 16, il frame
    pointer di un contesto nuovo è 0, FPCR salvato; per x86-64 su macOS lo
    stesso codice System V di Linux.  Nessuna correzione necessaria;
    `___chkstk_darwin` sonda le pagine senza confrontarle con i limiti del
    thread, quindi gli stack dell'area vanno bene.
  * Da provare su un Mac vero: SDL (finestra, eventi di Cocoa) chiamata
    dal contesto del gioco, che gira sul thread principale ma su uno stack
    dell'area.

* **`make mac-app`** (su un Mac, dopo `make mac`; `host/mac/make_app.sh`):

  ```
  build/mac/Pools of Darkness.app/Contents/
      Info.plist                 host/mac/Info.plist
      MacOS/Pools of Darkness    host/mac/launcher.sh
      MacOS/pod                  build/mac/pod
      Frameworks/libSDL2-2.0.0.dylib
  ```

  La libreria SDL2 con cui `pod` è collegato (quella di Homebrew, trovata
  con `otool -L`) è copiata nel pacchetto; `install_name_tool -id` le dà
  il nome `@executable_path/../Frameworks/libSDL2-2.0.0.dylib` e
  `install_name_tool -change` fa caricare quella a `pod`, così
  l'applicazione gira anche senza Homebrew (lo script controlla che non
  resti altro fuori dal sistema).  `install_name_tool` invalida le firme:
  libreria, eseguibile e pacchetto sono firmati di nuovo "ad hoc"
  (`codesign --sign -`; su Apple silicon ogni programma deve avere una
  firma).  Nessun dato del gioco va nel pacchetto.  Il lanciatore cerca la
  cartella del gioco (quella con `DISK1`, `DISK2`, `DISK3`, `SAVE`, come
  `build/uae/hd`): `POD_DATA` se è impostata, poi `~/Library/Application
  Support/Pools of Darkness`, poi una cartella `Pools of Darkness Data`
  accanto all'applicazione; se non la trova lo dice con una finestra di
  avviso.  I messaggi del programma vanno in `~/Library/Logs/Pools of
  Darkness.log`.

  L'applicazione non è firmata con un Developer ID né autenticata da
  Apple: la prima volta Gatekeeper la blocca se è stata scaricata.  Si
  apre con clic destro (o Ctrl-clic) e "Apri", oppure da Impostazioni di
  Sistema > Privacy e sicurezza > "Apri comunque", oppure togliendo la
  quarantena: `xattr -dr com.apple.quarantine "Pools of Darkness.app"`.

  Provato qui quanto si può: `make_app.sh` con `llvm-otool` e
  `llvm-install-name-tool` (al posto di `otool` e `install_name_tool`) su
  un eseguibile arm64 collegato con `ld64.lld` a una SDL2 finta:
  pacchetto completo, nomi della libreria corretti, `codesign` simulato;
  il lanciatore con una cartella trovata, con `POD_DATA` e senza cartella.

Resta: far girare tutto su un Mac vero (lo fa il workflow quando il
repository va su GitHub): il cambio di contesto AArch64, il posto
dell'area, `make mac` con l'SDK vero, il gioco con suono e finestra,
l'applicazione dal Finder; la firma con un Developer ID e la
notarizzazione non ci sono (il binario universale e l'icona: fase 8, g3).

### Robustezza e rilascio (r2)

Il `Makefile` (ottimizzazione, sanitizer, pacchetti), `host/main.c`,
`host/dos.c`, `host/hostfs.c` e `host/hostfs.h` (nuovi),
`host/sasc_host.h` e `host/sasc_keywords.h` (nuovo), `host/host.h`,
`host/memory.c`, `host/audio.c` (una riga), `host/objects_test.c`,
`include/pod_vars.h` (sotto `POD_HOST`), `tools/uae_check.py`,
`tools/host_test_p2c.sh` (`-DPOD_HOST_LAYER`), `tools/dist/NOTE.txt`,
`docs/PLAYING.md` (nuovo: come si gioca la versione PC) e un rimando nel
`README.md`.

**`POD_HOST_LAYER`**: le macro vuote delle parole chiave di SAS/C (`__asm`,
`__far`, `__chip`, `__saveds`, `__d0` ... `__a6`) sono ora in
`host/sasc_keywords.h`.  `host/sasc_host.h`, sempre incluso con
`-include`, le dà solo ai file del gioco; i file dello strato host
(`host/*.c`) si compilano con `-DPOD_HOST_LAYER` e le ricevono da
`host/host.h`, subito prima di `pod.h`, cioè dopo le intestazioni di
sistema, che un file dello strato host deve quindi includere prima di
`host.h` (tutti lo fanno).  Prima `#define __asm` toglieva i nomi dei
simboli che le intestazioni di sistema danno con `__asm` (glibc
`<wchar.h>` con `-O2`, da `SDL_stdinc.h`; `__DARWIN_ALIAS` dell'SDK di
macOS): con `-O2` lo strato host non compilava.  Gli oggetti del gioco non
cambiano (con `-O0` codice e dati dell'eseguibile identici a prima).

**Build ottimizzata**: `HOST_OPT` vale per lo strato host (blitter,
schermo, mixer del suono), `HOST_GAME_OPT` per il gioco (`src/`,
`hostdata.c`, `records_table.c`).  Di default `HOST_OPT=-O2 -g` e
`HOST_GAME_OPT=-O0 -g`, in `make host`, `make win` e `make mac`;
`HOST_DEBUG=1` dà tutto `-O0 -g` in `build/host-debug`, `build/win-debug`,
...; `HOST_SANITIZE=undefined` (o `address`) i sanitizer in
`build/host-san`.  Cambiando `HOST_OPT` nella stessa cartella serve
`make host-clean` (gli oggetti non dipendono dalle opzioni).

Perché il gioco resta a `-O0`:

* L'originale legge e scrive alcuni oggetti con il nome di quello prima
  (una tabella e le variabili dopo di lei: `SpellTargets` e
  `FirstSpellTarget`, `RestTimeField` e `RestDays`, `Bodies` e
  `BodyCount`, `BlowsHit` e `BlowsTried`, ...): nella build host sono
  nomi diversi dentro la stessa run di `hostdata.c` (`.set`), 92
  sovrapposizioni in tutto.  gcc e clang da `-O1` in su considerano
  diversi due oggetti `extern` diversi e riordinano o eliminano le
  letture: con `extern int yy; extern struct {int x, y;} s;` la funzione
  `yy = 1; s.y = 5; return yy;` rende 1 anche se `s.y` è `yy`.
  `-fno-strict-aliasing` non c'entra.
* clang (quindi `make mac`) prende ogni array globale di 16 byte o più
  come allineato a 16 (regola dell'ABI x86-64) e usa `movaps`/`movdqa`:
  gli oggetti del gioco stanno agli indirizzi dell'originale.  Con tutto
  `-O2` la build clang cade subito (`ConvertPalette`, `src/screen_blit.c`,
  e `host/display_test.c` su `DefaultPointer`).  Per clang lo strato host
  è compilato senza vettorizzatori (`-fno-vectorize -fno-slp-vectorize`,
  aggiunti da soli): dopo, nessuna istruzione SSE allineata dello strato
  host tocca un simbolo del gioco (controllato con `objdump`).
* Non serve: la demo con `POD_SEED` per 60 s usa 25 s di CPU con tutto
  `-O0`, 19,4 s con tutto `-O2` e 19,3 s con lo strato host a `-O2` e il
  gioco a `-O0` (il resto è il poll del gioco).

**Prove con `-O2`, `-O3` e clang** (tutte su copie nuove di
`build/uae/hd`): `POD_TEST_OBJECTS`, `POD_TEST_DISPLAY`, `POD_TEST_SOUND`,
`POD_TEST_RECORDS`, tre script `POD_SEED=0x1234 POD_KEYS` (la partita A
con esplorazione, mappa e campo di p5b; la creazione col mouse di p6a; il
riposo di tre giorni della partita D fino al combattimento di p6b) e 3
minuti di demo con `POD_SEED=0x4321`, confrontati byte per byte con la
build `-O0` di prima:

* gcc, configurazione di default (Linux con e senza PIE, Windows sotto
  wine): tutte le foto identiche, prove a codice 0;
* gcc con anche il gioco a `-O2` (`HOST_GAME_OPT=-O2`): identiche dopo
  la correzione di `DiseaseEffects` qui sotto; gcc avvisa di 14 variabili
  locali "maybe uninitialized" del gioco (letture che l'originale fa
  davvero, come `target_pos` di `CombatSweep`, "sic", o che non possono
  capitare, come `dir` di `MoveAimCursorTo`), non segnalate quando il gioco
  è ottimizzato;
* gcc `-O3` per tutto: foto identiche; avvisi nello strato host
  (`host/devices.c` `*r.error` con una richiesta `NULL`, `host/display.c`
  `snprintf` con destinazione e argomento sovrapposti, `host/events.c`
  `scancode`/`shift` forse non impostati), non con `-O2`;
* clang con tutto `-O2`: cade (sopra); clang di default: identiche.

**Corretti**: `DiseaseEffects` è letta come `[1..4]` (il quinto byte è
il primo della tabella seguente, "sic"); gcc `-O2` lo vedeva
(`-Waggressive-loop-optimizations`, `combat_map.c` e `sky_ground.c`) e
poteva togliere l'ultimo giro: sull'host è dichiarata senza dimensione.
`host/objects_test.c` confronta gli indirizzi oltre una variabile come
numeri (`-Warray-bounds` con `-O2`).

**Sanitizer**: `make host HOST_SANITIZE=undefined` e
`HOST_SANITIZE="address -fsanitize-recover=address"` con le stesse prove.

* UBSan: nessun errore nello strato host; le foto identiche.  Nel gioco
  (tutti comportamenti dell'originale, innocui con il gioco a `-O0`
  perché `hostdata.c` mette dopo ogni tabella ciò che c'era sull'Amiga):
  letture di long e strutture `GlibFile` a indirizzi pari ma non
  multipli di 4 (`mem_planes.c`, `glib_*.c`; il 68000 lo permette, x86
  pure); indici oltre la fine in `ClassLevel` (`level[7]`),
  `DrawMapIcon` (`MapIconSets[3]`, che è `MapIconSetLoaded`) e
  `DirDY[8]` (`combat_map.c`, la direzione 8 "nessuna").
* ASan funziona con l'area e il cambio di contesto, con
  `ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0:halt_on_error=0`:
  il cambio di contesto non avvisa ASan (niente
  `__sanitizer_start_switch_fiber`), quindi lo stack "finto" di
  use-after-return non si può usare, e le allocazioni di AmigaOS fatte
  nell'area (`HostAlloc`) non sono controllate (ASan vede solo globali,
  stack e heap della libreria C).  Trovato e corretto nello strato host:
  un canale audio lasciato all'indirizzo 0 (silenzio) dopo 4 KB leggeva
  oltre, nel buco della finestra fra la base e il programma, e cadeva
  (`POD_TEST_DISPLAY`, a seconda dei tempi): ora suona silenzio ogni
  indirizzo che non sia del programma o dell'area (`HostMapped`,
  `host/memory.c`).  Nel gioco: `AppendToLastGroup` copia `length + 1`
  byte (per lo zero di una stringa) anche da una struttura (un byte
  oltre `header` in `CreateEmptyGlib`); `FormatPackArgs` (solo host)
  legge sempre `FORMAT_ARGS_SLOTS` argomenti; letture oltre la fine di
  una run in `LoadPicture`/`FreePicture` e `DrawMapIcon` (le run sono
  separate dalle zone rosse di ASan, non nella build normale); il
  blitter di `POD_TEST_DISPLAY` (`BlitShifted`) legge una word oltre
  l'immagine, come l'hardware (mascherata dall'ultima maschera).

**La cartella dei dati** (`host/main.c`): con `--data CARTELLA` (o
`--data=CARTELLA`) o `POD_DATA` si usa quella; altrimenti la prima fra la
cartella del programma (`SDL_GetBasePath`), la cartella corrente e una
cartella dell'utente (`%APPDATA%\Pools of Darkness`, `~/Library/Application
Support/Pools of Darkness`, `$XDG_DATA_HOME/pools-of-darkness` o
`~/.local/share/pools-of-darkness`) in cui ci sono `DISK1`, `DISK2`,
`DISK3` (senza badare alle maiuscole) con `pod.fon`, `TITLE.TLB`,
`ITEMS.DAT`, `WALLDEF.GLB`, `PIC.TLB`, `ECL.GLB` e `GEO.GLB`.  Se non c'è,
il messaggio dice cosa serve e dove ha guardato (stderr e
`SDL_ShowSimpleMessageBox`, non con i driver `dummy`/`offscreen`, dove
sotto wine aspetterebbe un clic) e il programma esce con 66.  `SAVE`
mancante viene creata; se non si può scrivere (prova vera: un file creato
e cancellato, perché `access` non vede i supporti di sola lettura né i
permessi di Windows) un avviso, e si gioca lo stesso.  `--help` stampa le
opzioni; gli altri argomenti vanno al gioco come prima.  Prima, senza
`POD_DATA`, la cartella era quella corrente.

**Percorsi Unicode su Windows** (`host/hostfs.c`): tutti i percorsi dello
strato host sono UTF-8 (`argv` lo è già con `SDL2main`, `SDL_GetBasePath`
anche); su Windows `POD_DATA` si legge con `_wgetenv` e i file passano per
`_wopen`, `_wstat64`, `_wunlink`, `_wmkdir`, `_waccess`, `_wopendir`/`_wreaddir`
con la conversione UTF-8/UTF-16; su Linux e macOS le chiamate POSIX di
prima.  `host/hostfs.c` include solo intestazioni di sistema.  Provato
sotto wine (`LANG=C.UTF-8`; senza, wine stesso rovina le variabili
d'ambiente non ASCII): con la cartella "Pòols дата 池" `POD_TEST_OBJECTS`,
`POD_TEST_RECORDS` e `POD_TEST_DISPLAY` passano (la build di prima: 3
prove fallite, il cirillico non sta nella code page); con lettere solo
accentate ("Pòols dàta") passavano già.  `pod.exe` in una cartella così con
i file accanto, senza `POD_DATA`: la partita salvata in F dal campo,
`SavGamF.pty` uguale campo per campo a quello di Linux, foto identiche.
`POD_SHOTDIR`, `POD_SHOTS`, `POD_SCREENSHOT` e `POD_WAV`, che restavano
in ANSI, sono in UTF-8 dalla fase 8 (g3).

**Tasti persi con l'host rallentato** (p6b): nessuna perdita nell'host.
Ogni evento SDL arriva all'input handler e alla console (buffer di 256
caratteri) anche quando pressione e rilascio cadono nello stesso
vertical blank; un clic resta preso (`LeftClickTaken`) anche se il
rilascio arriva subito.  È il gioco che butta via i tasti in attesa in
certi punti, come sull'Amiga: `FlushInput` dopo una pausa a tempo
(`WaitTicks`), dopo il caricamento di un'immagine (`FlushKeys` in
`pic_file.c`), prima delle domande, ecc.  Gli script di `POD_KEYS` sono
in tempo reale (r1): se l'host è lento un tasto può cadere in una di
quelle finestre, e lo stesso vale per un tasto vero premuto mentre il
gioco carica.  Provato: lo script del riposo della partita D sotto gdb
con `POD_SHOTS` ogni 250 ms (con `dprintf` su `HostConsoleRawKey`,
`FlushInput`, `InputGetKey`): ogni tasto di `d a a a` è letto dal menu,
nessuno nei `FlushInput`, e la foto del riposo di tre giorni è identica a
quella della prova normale.  Niente da cambiare in `host/events.c`.

**`tools/uae_check.py`**: `tools/uae_hd.sh` aspetta già il socket di
Xvfb; in più, una prova senza Guru con foto tutte di un colore (FS-UAE o
Xvfb non pronti) si ripete, fino a `UAE_CHECK_TRIES` volte (3); un Guru
non si ripete.  Il conteggio dei colori usa `getcolors` (`getdata` sarà
tolto da Pillow).  `DISPLAY_NUM` come per `uae_hd.sh`.  La prova con
`build/pod`: "ok colours 18867" al primo giro.

**Pacchetti**: `make dist-win` fa `build/dist/pod-pc-<git describe>-win64.zip`
(`pod.exe` senza simboli, `SDL2.dll`, `PLAYING.txt`, `NOTE.txt` e
`SDL2-LICENSE.txt` con fine riga CR LF), `make dist-linux`
`build/dist/pod-pc-<versione>-linux-x86_64.tar.gz` (`pod` senza PIE e senza
simboli, SDL2 del sistema, gli stessi testi).  Nessun file del gioco;
`build/` non va nel repository.  Lo zip, aperto in una cartella nuova
("Pòols дата 池 zip") con `DISK1`-`DISK3` e `SAVE` copiate accanto, sotto
wine: partita F salvata dal campo, foto e `SavGamF.pty` identici a quelli
di Linux.

Resta: provare su Windows e macOS veri la cartella del programma, i
percorsi Unicode e i messaggi in una finestra (qui wine e il driver
`dummy`); la cartella di sola lettura (qui si gira come root: provato solo
con `SAVE` che non può essere una cartella); i sanitizer sulla build
Windows; per ottimizzare anche il gioco bisognerebbe dare a gcc e clang
oggetti che possono sovrapporsi (per esempio dichiarare le tabelle senza
dimensione), una modifica di molte intestazioni.

## Fase 8 (copertura del gioco)

### Crescita dei personaggi e caveau (g1)

`tools/edit_save.py` (nuovo: modifica una copia di una partita salvata);
nessuna differenza da correggere, né nell'host né nei sorgenti.  Tutto con
i tasti, `POD_SEED=0x1234` sull'host e in FS-UAE la copia di `build/pod`
con il seme (p5b: a `$A990` del file, `move.l #$1234,d0; rts`).

**Dove sono** (`tools/ecldis.py` su `ECL.GLB`, le mappe da `GEO.GLB`):

* Il caveau è `VaultMenu`: lo apre `COMBAT` senza mostri quando lo script
  ha messo `building_is_vault` ($31) a 1.  Lo fanno tre programmi: l'area
  18 (blocco 7), il saggio Elminster, con STORAGE (il "deposito del
  saggio" è quindi il caveau); l'area 24 (blocco 13), Phlan dopo la
  vittoria, dove Rolf al molo offre CHALLENGE SHIP, FINE SHIP, HOLD,
  LEAVE e HOLD apre il caveau; l'area 1 (blocco 1), il "jumper" dei
  programmatori (TRAIN, VAULT, STORE...), che si raggiunge solo dalle sue
  arene (aree 2 e 3), a loro volta raggiungibili solo da lì: non fa parte
  del gioco.  L'area 24 c'è solo con `bane_crystal_destroyed` ($2EE)
  diverso da 0, cioè alla fine del gioco: prima lo stesso script manda
  all'area 16 (la Phlan di sempre) e la mappa del mondo (17) alla 25.
  Rolf è l'evento 1 della mappa 16 (riga 0, colonna 13): arrivando lì
  verso nord, con il muro davanti.  Il caveau legge `Vault<partita>.DAT`
  la prima volta, poi scrive e rilegge `VaultT.DAT`; salvando, la partita
  ne fa `Vault<lettera>.DAT`.
* L'addestramento: gli script mettono `training_allowed` ($30) a 127 e
  chiamano `PROGRAM 0`, il menu del party con TRAIN CHARACTER e HUMAN
  CHANGE CLASS attivi (aree 16, 17, 18, 19, 21, 24, 25, 26, 27, 39, 40,
  52; da Elminster è TRAIN).  `TrainCharacter` alza una classe quando
  l'esperienza arriva al livello seguente (`ExperienceForLevel`:
  `XpTable` fino all'11, poi una somma fissa per livello).  Nella partita
  C nessuno ci arriva: Saint Eric, paladino 28, ha 7.195.272 punti e il 29
  ne chiede 7.350.000; gli altri sono tutti sotto di 100.000-700.000.  Il
  gioco quindi dice che l'esperienza non basta e passa al seguente: per
  questo "Train character" sembrava non fare niente (lo stesso
  sull'Amiga).
* HUMAN CHANGE CLASS (`DualClassMenu`): un umano che non ha mai cambiato
  classe, con 15 in ogni caratteristica della sua classe e 17 in quelle
  della nuova, e l'allineamento adatto.  Nella partita C tutti gli umani
  hanno 18 ovunque: basta la partita com'è.

**Le partite di prova** (copie, fuori da git; `hd`: una copia di
`build/uae/hd`):

```bash
C=build/uae/hd/SAVE/SavGamC.pty
# addestramento: esperienza per il livello seguente a 4 dei 6 membri
python3 tools/edit_save.py $C hdT/SAVE/SavGamC.pty m0.experience=7400000 \
    m1.experience=6900000 m2.experience=6800000 m4.experience=3800000
# caveau di Phlan: area 24 (mappa 16, aspetto 4), cristallo distrutto,
# il party a 13,1 verso nord (un passo sotto Rolf)
python3 tools/edit_save.py $C hdV/SAVE/SavGamC.pty v013=16 v0C6=16 v016=24 \
    v03A=4 v2EE=1 pos=13,1,0
python3 tools/edit_save.py $C      # i membri: nome, razza, esperienza, livelli
```

La partita caricata con l'area 24 riprende come se il party fosse
arrivato a Phlan a piedi: `ReadSaveGame` rilegge la mappa e i muri
(`area_map_request`, il gruppo di muri 1 è quello di Phlan e della
partita C), e lo script d'inizio dell'area 24, con `current_area` già 24,
non rifà l'ingresso.

**Risultato** (build Amiga del C in FS-UAE contro l'host, tutte 0%; i
file salvati con `tools/check_records.py`):

* Addestramento (partita `hdT`): Saint Eric paladino 29, Wally ranger 30
  (nessuna lista di incantesimi: non ce n'è da imparare), Jimmi mago 28 (la
  lista "spells to choose", impara BLINK), Donald e Rev senza esperienza
  sufficiente, Goofey ladro 27, poi HUMAN CHANGE CLASS (la lista delle
  classi, FIGHTER: Wally guerriero di livello 1 con il ranger 30 come
  classe precedente), SAVE CURRENT GAME nella partita F: 20 schermate
  identiche; `SavGamF.pty` e `VaultF.DAT` uguali campo per campo (i punti
  ferita nuovi sono tirati a caso: stesso seme, stessi numeri).
* Il caveau di Phlan (partita `hdV`): Rolf e i suoi tre testi, HOLD, il
  menu (VIEW POOL MONEY ITEMS EXIT), VIEW, ITEMS con DEPOSIT dell'arco,
  MONEY con 100 platini depositati, POOL, TAKE (la lista degli oggetti,
  MONEY, 50 gioielli ripresi), EXIT, "Anything else?", LEAVE, il campo e
  SAVE nella partita F: 31 schermate identiche; `VaultF.DAT` identico
  byte per byte, `VaultT.DAT` e `SavGamF.pty` uguali campo per campo.
* Il deposito del saggio (partita C com'è): STORAGE, DEPOSIT dell'arco
  (un secondo DEPOSIT, sulla corazza indossata, la lascia dov'è), MONEY
  100 platini, TAKE dell'arco, l'uscita, REST e SAVE nella partita F: 17
  schermate identiche, i tre file uguali.
* Come sull'Amiga, dopo NO alla domanda dell'addestramento o dopo
  l'ultimo membro la riga evidenziata della lista non segue il membro
  corrente (che è già il seguente: HUMAN CHANGE CLASS subito dopo vale per
  lui), e uscendo dalle liste del caveau resta sullo schermo il testo di
  prima.

```bash
L="esc ws p w4000 ws3000 l w4000 ws3000 p w4000 ws3000"
G="$L c w60000 ws b w25000 x return w30000 ws"     # partita C, il diario
# addestramento e cambio di classe (partita hdT)
T="$G t w4000 ws3000 t w4000 ws3000 y w4000 ws3000 t w4000 ws3000 y w4000 ws3000 \
   t w4000 ws3000 y w4000 ws3000 return w4000 ws3000 t w4000 ws3000 t w4000 ws3000 \
   y w4000 ws3000 t w4000 ws3000 t w4000 ws3000 n w4000 ws3000 h w4000 ws3000 \
   down w4000 ws3000 return w4000 ws3000 s w4000 ws3000 f w10000 ws3000 n w10000 ws3000"
# il caveau di Phlan (partita hdV)
V="$G up w4000 ws3000 return w4000 ws3000 return w4000 ws3000 return w4000 ws3000 \
   h w10000 ws3000 v w4000 ws3000 esc w4000 ws3000 i w4000 ws3000 d w4000 ws3000 \
   esc w4000 ws3000 m w4000 ws3000 return w4000 ws3000 t:100 return w4000 ws3000 \
   esc w4000 ws3000 p w4000 ws3000 t w4000 ws3000 i w4000 ws3000 esc w4000 ws3000 \
   m w4000 ws3000 return w4000 ws3000 t:50 return w4000 ws3000 esc w4000 ws3000 \
   esc w4000 ws3000 e w10000 ws3000 l w4000 ws3000 return w10000 ws3000 \
   e w10000 ws3000 s w4000 ws3000 f w25000 ws3000 n w10000 ws3000"
# il deposito del saggio (partita C)
D="$G s w10000 ws3000 i w4000 ws3000 d w4000 ws3000 down w4000 ws3000 down w4000 ws3000 \
   d w4000 ws3000 esc w4000 ws3000 m w4000 ws3000 return w4000 ws3000 t:100 return \
   w4000 ws3000 esc w4000 ws3000 t w4000 ws3000 i w4000 ws3000 t w4000 ws3000 \
   esc w4000 ws3000 esc w4000 ws3000 e w10000 ws3000 r w10000 ws3000 s w4000 ws3000 \
   f w25000 ws3000 n w10000 ws3000"
SDL_VIDEODRIVER=dummy POD_SEED=0x1234 POD_DATA=hdT POD_SHOTDIR=h POD_KEYS="w3000 $T w500 quit" \
    build/host/pod
DISPLAY_NUM=61 tools/uae_hd.sh hdUT u 3000 0 "w60000 $T"   # hdUT: hdT con pod col seme
python3 tools/screen_compare.py --dirs h u -o diff
python3 tools/check_records.py hdUT/SAVE/SavGamF.pty hdT/SAVE/SavGamF.pty \
    hdUT/SAVE/VaultF.DAT hdT/SAVE/VaultF.DAT
```

(Nelle prove c'era un `shot:` dopo ogni passo.)  Sull'host le attese
lunghe si possono accorciare (`w4000` al posto di `w25000`-`w60000`): le
schermate e i file restano gli stessi, l'host ci mette 40 secondi invece
di 5 minuti; FS-UAE vuole le attese intere (12-15 minuti a prova).

Resta: il "jumper" dell'area 1 (fuori dal gioco) non è stato provato.

### Piccoli resti del port (g3)

`tools/uae_hd.sh`, `tools/uae_check.py`, `host/audio.c`,
`host/devices.c` (gameport.device e una richiesta `NULL`),
`host/display.c` (le variabili d'ambiente e uno `snprintf`),
`host/events.c` (due variabili inizializzate), `host/tests/p2c_test.c`,
`tools/host_test_p2c.sh`, `tests/portable/test_blitter.c`, `host/mac/`
(`make_app.sh`, `Info.plist`, `make_icon.py` nuovo), due righe del
`Makefile` (`hostfs.c` in `test_blitter`, `mac-app-universal`), una riga
di `docs/PLAYING.md` e del commento di `host/main.c`.

**FS-UAE che parte male** (`tools/uae_hd.sh`): le prove che finivano con
"colours 1" avevano in `uae.log` `FATAL: [GLAD] Failed to initialize
OpenGL context`: FS-UAE moriva subito e le foto erano lo schermo vuoto di
Xvfb.  Riprodotto qui in due modi: con un altro server X già sullo
stesso numero (un `Xvfb :63 -screen 0 640x480x8` lasciato acceso: il
nostro Xvfb esce subito, "server already active", FS-UAE apre la finestra
su quello vecchio, a 8 bit non trova una visuale OpenGL: "fail colours
1"; un Xvfb rimasto da una prova interrotta, o di un altro agente sullo
stesso numero, fa lo stesso o fotografa lo schermo di un altro), e con
FS-UAE che si collega prima che il server sia pronto (la causa vista
nella fase 7).  Ora lo script:

* salta un numero di display con un server vivo (il file
  `/tmp/.X<n>-lock` con un processo che c'è) e prova il seguente,
  dicendolo; un lock di un server morto è tolto con il suo socket;
* avvia Xvfb con `-displayfd` e aspetta che dica di essere pronto, e che
  sia ancora vivo (altrimenti il numero seguente);
* aspetta la finestra di FS-UAE (`xdotool search --onlyvisible --class
  fs-uae`), poi 2 s, e la vuole ancora lì senza `FATAL` in `uae.log`;
  altrimenti ferma FS-UAE e Xvfb e riprova con un server nuovo
  (`UAE_START_TRIES`, 3); i tasti di `uae_keys.py` partono solo dopo;
* dà a FS-UAE una sua cartella (`base_dir` nella cartella di uscita):
  log, cache e stati non sono più quelli di `~/FS-UAE` comuni a tutte le
  prove che girano insieme;
* ferma Xvfb, FS-UAE e lo script dei tasti anche se viene interrotto
  (`trap`); codice 2 se FS-UAE non è partito.  `uae_check.py` stampa le
  righe `uae_hd:` e conta un codice 2 come una prova da ripetere.

Risultato: `uae_check.py` dieci volte di fila con `UAE_CHECK_TRIES=1`
(nessuna ripetizione) su `DISPLAY_NUM=63`, con altre build in corso:
10 "ok colours 18867" al primo tentativo.  Con l'Xvfb a 8 bit acceso su
:63 la prova usa :64 e passa; con un lock di un processo morto su :64 il
lock è tolto e :64 usato; con un FS-UAE che la prima volta muore con
`FATAL` (un finto FS-UAE) lo script lo riavvia e le foto ci sono.

**Il suono a banda limitata** (`host/audio.c`): Paula tiene ogni byte fino
al seguente, un'onda a gradini che con i periodi bassi (fino a 28,6 kHz di
campioni) ha armoniche ben oltre i 22,05 kHz dell'uscita; la media di ogni
frame della fase 4 (filtro a box) ne lascia tornare indietro una parte come
aliasing.  Ora ogni gradino di ogni canale va nell'uscita come un gradino a
banda limitata (BLEP): l'integrale di un seno cardinale con finestra di
Kaiser (β 8) su 32 frame, taglio a 20,5 kHz (−6 dB), messo al ciclo di
clock esatto del gradino (256 posizioni per frame, interpolate).  Risposta:
piatta fino a 17 kHz, −3,7 dB a 20 kHz, −80 dB da 24 kHz; un ritardo di
17 frame (0,4 ms).  Il volume e l'accensione o lo spegnimento del DMA sono
gradini anche loro.  La tabella si calcola con un seno e una funzione di
Bessel nostri (solo somme, prodotti e divisioni, niente libm), quindi è la
stessa ovunque: i WAV della prova sono identici byte per byte con gcc e
clang su Linux e con mingw-w64 sotto wine.  `POD_RESAMPLE=box` dà il modo
della fase 4 (per i confronti).

* Prova sintetica (`tests/portable/test_blitter.c`, nuova): un seno di 32
  byte al periodo 124 (28604 Hz, 894 Hz): le immagini dei gradini a 28604 ∓
  894 Hz tornano a 16390 e 14602 Hz; filtri spenti.  Box: −36,5 dB sotto
  il tono; a banda limitata: −119,7 dB; l'ampiezza del tono giusta entro
  l'1% in tutti e due.
* L'onda quadra della prova di prima (fase 7) gira ora in tutti e due i
  modi.  Valori attesi cambiati, con la ragione: a banda limitata un'onda
  quadra supera il suo livello fino al 9% del salto (Gibbs: picco 15003
  invece di 12800), e prima del primo gradino ci sono piccole oscillazioni:
  i cambi di segno si contano oltre ±3000 (±1500 a destra) e il picco
  deve stare fra 12800 e 12800 + il 10% del salto; con `box` i controlli
  esatti di prima.
* Costo (60 s di suono, 4 canali, `-O2`, misurato con una piccola prova
  fuori dal repository): periodo 124, 0,41 s contro 0,13 s del box (0,7%
  di un processore); periodo 400, 0,15 s contro 0,08 s.  Nel gioco non si
  distingue dal rumore della misura.
* La musica dell'introduzione (`POD_WAV`, 40 s dal primo suono) contro
  FS-UAE (`UAE_WAV`, 48 kHz), potenza per banda rispetto al totale, in dB:

  | banda | FS-UAE | box | banda limitata |
  |---|---|---|---|
  | 0-1 kHz | −0,5 | −0,7 | −0,7 |
  | 1-2 kHz | −10,1 | −9,3 | −9,2 |
  | 2-4 kHz | −17,5 | −16,8 | −16,8 |
  | 4-8 kHz | −29,9 | −29,7 | −29,5 |
  | 8-12 kHz | −36,5 | −35,4 | −34,7 |
  | 12-16 kHz | −38,7 | −36,6 | −35,3 |
  | 16-20 kHz | −43,5 | −40,2 | −38,8 |
  | 20-22 kHz | −50,9 | −46,2 | −51,8 |

  Fra 20 e 22 kHz (dove finisce l'aliasing) la banda limitata è come
  FS-UAE; fra 8 e 20 kHz ha un po' più dei due: il box toglieva anche una
  parte del segnale vero (−3 dB a 20 kHz), e FS-UAE ha un suo modello dei
  filtri dell'A500.  Tempo e intonazione come nella fase 4
  (`audio_compare.py`: rapporto 1,0000, −0,13%).
* `POD_TEST_SOUND`, la prova audio di `host_test_p2c.sh` e `make
  check-portable` (anche clang e Windows) passano.

**Avvisi con `-O3`** (trovati da r2): `begin_io` con una richiesta `NULL`
ora la scarta (sull'Amiga cadrebbe; prima gcc vedeva `*r.error` a un
indirizzo vicino a 0); `HostDisplaySetStatus` non copia la nota su sé
stessa (`OpenScreen` le passa `win.status`); `scancode` e `shift` di
`parse_word` inizializzati (gcc non sa che `HostFatal` non ritorna).
`make host HOST_OPT="-O3 -g"`, anche con `HOST_GAME_OPT="-O3 -g"`, `make
win` con `-O3` e la build clang: 0 avvisi.

**Variabili delle prove in UTF-8 su Windows**: `POD_SHOTS`, `POD_SHOTDIR`,
`POD_SCREENSHOT` e `POD_WAV` si leggono con `HostFsGetenv` (`_wgetenv`) e
il WAV si apre con `HostFsFopen` (`_wfopen`); le foto le scrive
`SDL_SaveBMP`, che apre già i nomi UTF-8 (con `CreateFileW` su Windows).
Provato sotto wine (`LANG=C.UTF-8`) con la cartella "Pòols дата 池": la
foto di `shot:`, `POD_SCREENSHOT`, il WAV e le foto di `POD_SHOTS` (con
il `:2000` dopo `Z:/...`) ci sono tutte.  `host/hostfs.c` va ora anche in
`test_blitter` e in `p2c_test` (usano `host/audio.c`).

**Il timeout del trigger di gameport.device** (`host/devices.c`): con
`gpt_Timeout` diverso da 0 (in vertical blank, 50 al secondo) una lettura
`GPD_READEVENT` che aspetta tanto senza cambi finisce con un evento senza
cambio (`IECODE_NOBUTTON`, la direzione tenuta), come l'Amiga che riporta
il joystick almeno così spesso; ogni evento ha in `ie_TimeStamp.tv_secs` i
vertical blank dall'evento prima (il timeout, per un timeout), come il
device dell'Amiga.  Il conteggio riparte a ogni evento, a
`GPD_SETTRIGGER`, `GPD_SETCTYPE` e `CMD_CLEAR`, e senza letture in attesa
non si accumulano timeout.  Prova `gameport_timeout` di
`host_test_p2c.sh` (anche `win`), con eventi del controller iniettati: due
timeout di fila dopo 100 ms ciascuno (5 frame, `tv_secs` 5), un cambio
subito con il suo tempo, un timeout con la croce tenuta (x 1), nessun
evento in 300 ms con timeout 0.  Provata a rovescio: senza il timeout
fallisce.  Il gioco non apre mai gameport.device (`OpenGamePort` non è
chiamata).

**macOS** (`host/mac/make_app.sh`): `make_app.sh POD_ARM64 POD_X86_64 APP`
(o `make mac-app-universal MAC_ARM64=... MAC_X86_64=...`) fa
un'applicazione universale: i due eseguibili uniti con `lipo`, e le due
SDL2 con cui sono collegati unite allo stesso modo (da una libreria già
universale si prende la fetta dell'architettura; un `@rpath` si cerca nei
`LC_RPATH` dell'eseguibile); `install_name_tool -change` per il nome di
ciascuna.  Controlla che ogni eseguibile abbia una sola architettura e che
siano diverse.  Con un solo eseguibile tutto come prima.  **Icona**:
`host/mac/make_icon.py` disegna la nostra (uno stagno viola scuro visto di
sbieco con un bordo di luce e qualche increspatura, in un quadrato
arrotondato: niente della grafica del gioco), in Python senza moduli da
installare, e scrive `Contents/Resources/pod.icns` (PNG da 32 a 1024 pixel,
tipi `ic07`-`ic14`); `Info.plist` ha `CFBundleIconFile`.  Senza
`python3` l'icona si salta (con un messaggio).  Provato qui come nella fase
7: eseguibili arm64 e x86-64 finti collegati con `ld64.lld` a due SDL2
finte (una per percorso assoluto, una per `@rpath`), `llvm-lipo`,
`llvm-otool`, `llvm-install-name-tool`, `codesign` simulato: pacchetto
universale con le due fette, i nomi giusti in ognuna; anche con una SDL2
già universale, e l'errore con due eseguibili arm64; Pillow legge il
`.icns` (tutte le misure).  `make check-cross`: 0 falliti.

**Prove dopo tutto questo**: Amiga `make` con `build/pod` identico a
`pod_before` e gli oggetti di `obj_md5.txt`; `tools/checkall.sh`; Linux
senza PIE, PIE e Windows a 0 avvisi; `POD_TEST_OBJECTS`, `DISPLAY`,
`SOUND`, `RECORDS` sulle tre; `host_test_p2c.sh` e `host_test_p2c.sh
win`; `make check-portable` (gcc, clang), `check-portable-win`,
`check-cross`; gli script `POD_SEED=0x1234 POD_KEYS` della partita A (p5b)
e della creazione col mouse (p6a): foto identiche byte per byte a quelle
di prima, su Linux senza PIE, con PIE e sotto wine.

Resta: provare su un Mac vero l'applicazione universale e l'icona; il
suono a banda limitata con una scheda audio vera (qui `POD_WAV` e i
driver `dummy`); la firma con un Developer ID e la notarizzazione.
