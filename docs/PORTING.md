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
