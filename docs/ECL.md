# Script ECL

Gli eventi delle aree (dialoghi, incontri, porte, negozi, ...) sono
programmi ECL, il bytecode dei Gold Box, eseguiti dall'interprete del gioco
(`RunEcl`, `EclDispatch` e gli handler `Ecl*`). Il formato qui sotto è
ricavato dall'interprete; `tools/ecldis.py` lo disassembla.

> I file del gioco non sono nel repository: lo strumento legge `ECL.GLB`
> dalla propria installazione e scrive i listati in `build/ecl/` (ignorato
> da git).

```bash
python3 tools/ecldis.py /percorso/DISK3/ECL.GLB
```

## File

`ECL.GLB` è un archivio GLIB (`docs/RESOURCES.md`) con 57 blocchi: i
blocchi 1..56 sono i programmi delle aree e il blocco 0 è la tabella degli
id (un numero di coppie, poi per ogni coppia due word: id, blocco). Il
gioco non usa i numeri dei blocchi ma gli id della tabella, i **numeri
d'area**: `NEW ECL` e `GameVars.current_area` contengono l'id, e
`LoadEclProgram` lo passa a `LoadDataFile`, che cerca il blocco nella
tabella (`ReadDataFileBlock`, `GlibFileHasEntry`). Gli id vanno da 1 a 86
con dei vuoti: 1..4 sono i blocchi 1..4, poi 16..27 i blocchi 5..16,
32..42 i blocchi 17..27, 48..55 i blocchi 28..35, 64..77 i blocchi
36..49, 80..86 i blocchi 50..56 (per esempio il programma dell'area 39 è
il blocco 24). Nei nomi delle variabili e nelle descrizioni
(`tools/structs.json`, `docs/STRUCTURES.md`) "area N" è il blocco N, come
nei listati di `tools/ecldis.py` (`build/ecl/areaNN.txt`); un numero
confrontato con `current_area` o passato a `NEW ECL` è invece un id.

`LoadEclProgram` carica il blocco a `EclCode + $8000`, quindi gli indirizzi
nel codice valgono `$8000 + offset`. Il programma comincia con 5 salti
(`GOTO`) che `EclStartArea` legge come punti d'ingresso, nell'ordine:
a ogni passo, dopo il passo, accampamento, dopo il riposo, ingresso
nell'area (`EclEntryStep`, `EclEntryAfterStep`, `EclEntryCamp`,
`EclEntryAfterCamp`, `EclEntryStart`). Dopo un `RETURN` possono esserci tabelle lette da `GETTABLE`:
il disassemblatore segue il flusso (salti, chiamate, `ON GOTO`, i due rami
degli `IF`) e non decodifica come istruzioni i byte mai raggiunti.

## Istruzioni

Un opcode (1 byte, `$00..$41`) seguito dagli operandi. Ogni operando è un
byte di tipo e un valore (`EclReadOperands`, `EclEvalOperand`):

| Tipo | Valore | Byte |
|---|---|---|
| 0 | immediato | 1 |
| 1 | variabile byte (indirizzo, byte basso prima) | 2 |
| 2 | word immediata | 2 |
| 3 | variabile word: `EclReadVar`/`EclWriteVar` leggono e scrivono la variabile e il byte dopo (byte basso prima) | 2 |
| `$80` | stringa: lunghezza n, poi n byte di caratteri a 6 bit (4 ogni 3 byte; i codici < `$20` sono lettere + `$40`, `DecodeEclChar`) | 1 + n |
| `$81` | variabile stringa: l'indirizzo dove comincia il testo | 2 |

Il numero di operandi è fisso per quasi tutti gli opcode (tabella `OPS` in
`tools/ecldis.py`, ricavata dagli handler; `EclSkipCommand` ha la stessa
tabella per saltare il comando dopo un `IF` falso). I menu, `ON GOTO`/`ON
GOSUB` e `TREASURE` leggono un secondo gruppo di operandi, lungo quanto un
operando precedente. L'operando di `CALL` è il numero di una routine nativa
(`EclCall`: 1 aggiornamento dopo un passo, 2 un passo, 3 fotogramma
dell'animazione), non una variabile. `FIND NPC` scrive il risultato con
il tipo del primo operando, una stringa: quindi una word, che azzera anche
il byte dopo la variabile.

Nei listati di `tools/ecldis.py` una variabile word si scrive `W(nome)`,
una variabile stringa `S(nome)`, l'operando di `CALL` `#n (routine)`;
`variables.txt` conta per ogni variabile di `GameVars` le letture e le
scritture (anche come parte di una word o come stringa) e i blocchi che
la usano.

Gli opcode seguono la numerazione comune ai Gold Box: `EXIT`, `GOTO`,
`GOSUB`, `COMPARE`, aritmetica, `RANDOM`, `SAVE`, `LOAD CHARACTER/MONSTER`,
`PICTURE`, `INPUT`, `PRINT`, `IF =`..`IF >=`, `COMBAT`, `TREASURE`, i menu,
`DAMAGE`, `AND`/`OR`, `CLOCK`, `ADD NPC`, `PROGRAM`, `WHO`, `SPELL`,
`ADD EXPERIENCE`, ... L'interprete è quello di Champions of Krynn e Death
Knights of Krynn, con gli stessi numeri. I nomi di `$1D` (`CONTINUE`),
`$22` (`GET YES/NO`), `$23` (`ENCOUNTER EXIT`), `$2C` (`SOUND`) e `$3C`
(`SHOP`) sono quelli di Death Knights of Krynn, dove questi opcode fanno le
stesse cose (in Champions of Krynn erano PARTY STRENGTH, un test delle
classi del gruppo, SURPRISE, PARLAY e un comando vuoto); `$29` non fa
niente, come in Death Knights of Krynn; `$37` (`FIND NPC`) è proprio di
Pools of Darkness (nei giochi di Krynn è LOAD PIECES, che carica i set di
muri).

## Variabili

L'indirizzo di una variabile sceglie la zona (`EclVarRegion`):

| Indirizzi | Zona |
|---|---|
| `$001-$400` | `GameVars`: la variabile N è il byte `GameVars + N` (salvato con la partita) |
| `$401-$800` | campi del personaggio corrente (`EclReadCharVar`) |
| `$8000-$9DFF` | memoria del programma |

Alcune variabili sono calcolate da `EclReadVar` invece che lette:
`$10` (il party percepisce la magia), `$11`/`$23` (direzione), `$2D` (flag
della casella), `$32` (muro di fronte), `$34`/`$35` (x, y).

Uso da parte degli script (conteggi di `tools/ecldis.py`):

| Indirizzi | Uso |
|---|---|
| `$001-$03F` | variabili del motore: orologio, area corrente, posizione sulla mappa esterna, colore del testo, incontri durante il riposo, morale dei mostri, ... (campi di `GameVars` con il nome) |
| `$097-$0BE` | variabili riusate da ogni area con un significato proprio |
| `$0BF-$0C3` | temporanee (scelta dei menu, risultati) |
| `$100-$2EE` | stato della storia: flag impostati in un'area e controllati in poche altre |
| `$2EF-$34F` | variabili stringa (`GameVars.script_strings`): testi a `$2EF`, `$2F9`, `$303`, `$30D`, `$317`, `$32B`, `$33F` |

I nomi dati ai flag della storia vengono dalla lettura degli script e sono
in `tools/structs.json` (struttura `GameVars`) con la motivazione.

## Variabili del personaggio (`$401-$800`)

`EclReadCharVar` le legge dal personaggio corrente (`CurrentPlayer`); gli
indirizzi sono quelli del formato dei personaggi dei Gold Box precedenti,
convertiti nei campi del `Player` di PoD:

| Variabile ECL | Campo |
|---|---|
| `$411-$41C` | `ability[0..5]` (base, current) |
| `$41D` / `$41E` | `exc_strength` / `exc_strength_base` |
| `$41F-$4AB` | `memorized[]` |
| `$4AE` / `$4AF` | `race` / `char_class` |
| `$4B1-$4B2` | `age` (word) |
| `$4B3` | `hp_max` |
| `$538` | `movement_base` |
| `$53C-$543` | `thief_skill[0..7]` |
| `$54C-$551` | `platinum`, `gems`, `jewelry` (word) |
| `$552-$558` | `level[0..6]` |
| `$559-$55F` | `level_former[0..6]` |
| `$567` / `$568` | `sex` / `alignment` |
| `$571` | `armor_class_base` |
| `$5EC` | `magic_resistance` |
| `$5EE` | `status` |
| `$5F0` | `combat_side` |
| `$5FD` | `hp` |
