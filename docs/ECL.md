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

`ECL.GLB` è un archivio GLIB (`docs/RESOURCES.md`) con 57 blocchi: il
blocco 0 è una tabella, il blocco n è il programma dell'area n.
`LoadEclProgram` carica il blocco a `EclCode + $8000`, quindi gli indirizzi
nel codice valgono `$8000 + offset`. Il programma comincia con 5 salti
(`GOTO`) che `EclStartArea` legge come punti d'ingresso (avvio dell'area,
passi, ...). Dopo un `RETURN` possono esserci tabelle lette da `GETTABLE`:
il disassemblatore segue il flusso (salti, chiamate, `ON GOTO`, i due rami
degli `IF`) e non decodifica come istruzioni i byte mai raggiunti.

## Istruzioni

Un opcode (1 byte, `$00..$41`) seguito dagli operandi. Ogni operando è un
byte di tipo e un valore (`EclReadOperands`, `EclEvalOperand`):

| Tipo | Valore | Byte |
|---|---|---|
| 0 | immediato | 1 |
| 1, 3 | variabile (indirizzo, byte basso prima) | 2 |
| 2 | word immediata | 2 |
| `$80` | stringa: lunghezza n, poi n byte di caratteri a 6 bit (4 ogni 3 byte; i codici < `$20` sono lettere + `$40`, `DecodeEclChar`) | 1 + n |
| `$81` | variabile stringa | 2 |

Il numero di operandi è fisso per quasi tutti gli opcode (tabella `OPS` in
`tools/ecldis.py`, ricavata dagli handler; `EclSkipCommand` ha la stessa
tabella per saltare il comando dopo un `IF` falso). I menu, `ON GOTO`/`ON
GOSUB` e `TREASURE` leggono un secondo gruppo di operandi, lungo quanto un
operando precedente. L'operando di `CALL` è il numero di una routine nativa,
non una variabile.

Gli opcode seguono la numerazione comune ai Gold Box: `EXIT`, `GOTO`,
`GOSUB`, `COMPARE`, aritmetica, `RANDOM`, `SAVE`, `LOAD CHARACTER/MONSTER`,
`PICTURE`, `INPUT`, `PRINT`, `IF =`..`IF >=`, `COMBAT`, `TREASURE`, i menu,
`DAMAGE`, `AND`/`OR`, `CLOCK`, `ADD NPC`, `PROGRAM`, `WHO`, `SPELL`,
`ADD EXPERIENCE`, ...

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
| `$100-$2FF` | stato della storia: flag impostati in un'area e controllati in poche altre |

I nomi dati ai flag della storia vengono dalla lettura degli script e sono
in `tools/structs.json` (struttura `GameVars`) con la motivazione.
