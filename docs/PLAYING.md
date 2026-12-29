# Giocare a Pools of Darkness sul PC

Questa è la versione per PC (Linux, Windows, macOS) di **Pools of Darkness**
per Amiga, ricostruita dal sorgente C di questo repository e portata su
SDL2 (`docs/PORTING.md`).  Il programma è solo il motore: **i file del gioco
non sono inclusi** e vanno presi dalla propria copia della versione Amiga.

## 1. Il programma

### Un pacchetto pronto

Chi ha un pacchetto fatto con `make dist-win` o `make dist-linux` (vedi il
punto 5) lo decomprime in una cartella qualsiasi:

* **Windows**: `pod.exe` e `SDL2.dll`, da tenere nella stessa cartella;
* **Linux**: `pod`, che usa la SDL2 del sistema (`libSDL2-2.0.so.0`:
  `sudo apt install libsdl2-2.0-0` su Debian e Ubuntu, `sudo dnf install
  SDL2` su Fedora).

### Compilare da sé

Serve il repository con `orig/pod.exe` (l'eseguibile Amiga originale, da
cui la build prende i dati del gioco; non è nel repository), Python 3 con
`pycparser` e:

* **Linux**: `gcc` (o `clang`), `make`, SDL2 di sviluppo
  (`sudo apt install build-essential libsdl2-dev python3-pycparser`).
  `make host` fa `build/host/pod`.
* **Windows**: si compila da Linux con mingw-w64
  (`sudo apt install gcc-mingw-w64-x86-64`) e il pacchetto "devel mingw"
  di SDL2 (`SDL2-devel-2.x.y-mingw.tar.gz` da libsdl.org), poi
  `make win SDL2_MINGW=<cartella>/SDL2-2.x.y/x86_64-w64-mingw32`:
  `build/win/pod.exe` con `build/win/SDL2.dll` accanto.
* **macOS** (non ancora provato su un Mac vero): Xcode Command Line Tools,
  poi `brew install sdl2 python && pip3 install pycparser` e `make mac`:
  `build/mac/pod`.

Di default la build è ottimizzata (`-O2` per lo strato host); con
`HOST_DEBUG=1` (`make host HOST_DEBUG=1`, `make win HOST_DEBUG=1`) tutto è
compilato senza ottimizzazioni per il debugger, in `build/host-debug`,
`build/win-debug`, ...

## 2. I file del gioco

Servono le quattro cartelle del gioco installato sul disco rigido di un
Amiga:

| Cartella | Contiene (fra gli altri) |
|---|---|
| `DISK1` | `pod.fon`, `pod.mx`, `TITLE.TLB`, `ITEMS.DAT`, `SOUNDS.GLB`, ... |
| `DISK2` | `WALLDEF.GLB`, `PIC.TLB`, `MONCHA.GLB`, `SKYGRND.TLB`, ... |
| `DISK3` | `ECL.GLB`, `GEO.GLB`, `CBODY.TLB`, `CHEAD.TLB`, ... |
| `SAVE` | i salvataggi e i personaggi (all'inizio può essere vuota) |

Il modo più semplice per averle è installare il gioco dai suoi dischi su un
disco rigido in un emulatore (WinUAE, FS-UAE: un disco rigido che sia una
cartella del PC), con l'installatore del gioco, e copiare poi le quattro
cartelle.  Le maiuscole e minuscole dei nomi non contano.  Le altre cose
dell'installazione (`c`, `l`, `s`, `devs`, l'eseguibile Amiga `pod`, i file
`.info`) non servono ma non danno fastidio.  `SAVE` manca? Il programma la
crea.

### Dove metterle

Il programma cerca le cartelle, nell'ordine:

1. nella cartella data con `--data CARTELLA` sulla riga di comando;
2. altrimenti nella cartella della variabile d'ambiente `POD_DATA`;
3. altrimenti **accanto al programma** (la cartella di `pod.exe` o di `pod`);
4. nella cartella corrente;
5. in una cartella dell'utente:
   * Windows: `%APPDATA%\Pools of Darkness`
   * macOS: `~/Library/Application Support/Pools of Darkness`
   * Linux: `$XDG_DATA_HOME/pools-of-darkness`, di solito
     `~/.local/share/pools-of-darkness`.

Con `--data` o `POD_DATA` la cartella deve essere quella giusta; senza, si
prende la prima delle altre in cui ci sono i file.  Se non li trova, il
programma dice quali file cerca e dove ha guardato (sul terminale e in una
finestra) ed esce.  I nomi delle cartelle possono avere lettere accentate o
di altri alfabeti, anche su Windows.

La cosa più comoda su Windows è mettere `DISK1`, `DISK2`, `DISK3` e `SAVE`
nella cartella di `pod.exe` e fare doppio clic su `pod.exe`.  Su Linux e
macOS: `./pod` dalla cartella che le contiene, oppure
`pod --data ~/giochi/pod`.

### I salvataggi

Il gioco salva partite e personaggi nella cartella `SAVE`, come sull'Amiga,
con i nomi dell'originale (`SAVGAMA.PTY`, `VaultA.DAT`, `*.pc`, ...): i file
sono gli stessi dell'Amiga e passano fra le due versioni e fra Linux,
Windows e macOS.  `SAVE` deve poter essere scritta: se non lo è (una
cartella di sola lettura, `C:\Program Files`, un CD) il programma lo dice
all'avvio, si può giocare ma non salvare.  In quel caso si copiano le
quattro cartelle in una cartella propria.

## 3. I tasti, il mouse e il controller

Il gioco si comanda come sull'Amiga, con la tastiera e il mouse.  La
finestra si può ridimensionare: l'immagine dell'Amiga (320x200) la riempie
mantenendo le proporzioni, con bande nere ai lati.

| PC | Amiga |
|---|---|
| lettere, cifre, punteggiatura | i caratteri della propria tastiera (italiana, AZERTY, ...) |
| frecce, Invio, Esc, Backspace, Canc, Tab | gli stessi |
| F1 ... F10 | F1 ... F10 |
| tastierino numerico | il tastierino dell'Amiga (per posizione) |
| Maiusc, Ctrl, Bloc Maiusc | gli stessi |
| Alt sinistro / destro | Alt sinistro / destro |
| Windows / Cmd sinistro e destro | Amiga sinistro e destro |
| tasto sinistro e destro del mouse | gli stessi |

Tasti del programma (non arrivano al gioco):

| Tasto | |
|---|---|
| F11, Alt+Invio | schermo intero / finestra |
| PagSu, PagGiù | volume più alto / più basso |
| F12 | suono spento / acceso |

Un game controller (collegabile anche a gioco avviato) fa da mouse e da
tasti: lo stick muove il puntatore, A e B sono i tasti sinistro e destro
del mouse, la croce le frecce, X e Start Invio, Y e Back Esc.

I tasti del gioco sono quelli del manuale originale (le iniziali delle voci
dei menu, Invio per confermare, Esc per uscire).  Come sull'Amiga, il gioco
butta via i tasti premuti mentre carica o mostra un messaggio a tempo: si
aspetta che abbia finito di disegnare prima di premere il tasto seguente.
Ridotta a icona la finestra, il gioco si ferma.

Chiudere la finestra termina il programma (senza salvare: si salva dal
campo, "Encamp" e poi "Save").

## 4. Opzioni

Riga di comando:

| Opzione | |
|---|---|
| `--data CARTELLA` | la cartella dei file del gioco (vedi sopra) |
| `--help` | un riassunto delle opzioni |

Variabili d'ambiente:

| Variabile | |
|---|---|
| `POD_DATA=cartella` | la cartella dei file del gioco |
| `POD_FULLSCREEN=1` | schermo intero all'avvio |
| `POD_SCALE=n` | la finestra n volte l'immagine all'avvio (di default la più grande che sta nello schermo) |
| `POD_ASPECT=amiga` | i pixel alti come su un monitor dell'epoca (di default quadrati) |
| `POD_INTEGER=1` | solo ingrandimenti interi (pixel tutti uguali) |
| `POD_KEYMAP=us` | i caratteri per posizione, come su una tastiera US |
| `POD_JOYSTICK=0` | nessun controller |
| `POD_PAUSE=0` | il gioco non si ferma quando la finestra è ridotta a icona |
| `POD_VOLUME=0..100` | il volume all'avvio (di default 100) |
| `POD_FOCUS_MUTE=1` | niente suono quando la finestra non è attiva |
| `POD_MUTE=1` | niente suono |
| `POD_STEREO=0..100` | la separazione dei canali (100: come l'Amiga, 0: mono) |
| `POD_FILTER=off` / `a1200` | i filtri dell'uscita audio: nessuno / solo quello del LED (di default quelli dell'A500) |
| `POD_RESAMPLE=box` | il suono come nelle versioni prima della fase 8 (media su ogni campione, con un po' di aliasing; di default i gradini di Paula a banda limitata) |
| `POD_AUDIO_MS=n` | la latenza del suono in millisecondi (di default 50) |
| `POD_SEED=n` | i numeri casuali partono sempre da n (partite ripetibili) |
| `POD_SCREENSHOT=file.bmp` | l'ultima schermata salvata all'uscita |
| `POD_SHOTS=cartella:ms` | una foto dello schermo ogni ms millisecondi |
| `POD_TRACE=1` | un registro di tutte le chiamate di sistema (molto lungo) |

Le altre (`POD_KEYS`, `POD_TEST_*`, ...) servono alle prove automatiche e
sono descritte in `docs/PORTING.md`.  Le variabili di SDL valgono come
sempre (per esempio `SDL_AUDIODRIVER`, `SDL_VIDEODRIVER`).

## 5. I pacchetti

Per chi compila e vuole dare il programma ad altri:

* `make dist-win`: `build/dist/pod-pc-<versione>-win64.zip` con `pod.exe`,
  `SDL2.dll`, questo testo (`PLAYING.txt`), la licenza di SDL2 e una nota;
* `make dist-linux`: `build/dist/pod-pc-<versione>-linux-x86_64.tar.gz` con
  `pod` (senza PIE, che usa la SDL2 del sistema), gli stessi testi.

Nessuno dei due contiene file del gioco: chi li riceve deve copiare accanto
al programma le cartelle della propria copia (punto 2).
