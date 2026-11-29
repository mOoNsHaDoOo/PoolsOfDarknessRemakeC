# Strutture dati

Ricavate dall'uso nel codice (decompilato Ghidra + disassemblato). Gli offset
sono quelli dell'originale e sono verificati dal test differenziale delle
funzioni scritte a mano che li usano (`src/rest.c`). Le parti non ancora
comprese restano array di byte chiamati con il loro offset (`unk_XX`), così il
layout coincide sempre con l'originale. Definizioni: `include/pod_structs.h`.

## Variabili globali note (hunk DATA)

| Indirizzo | Nome | Tipo | Significato |
|---|---|---|---|
| `$77F94` | `SysBase` | `struct ExecBase *` | copia di `$4` fatta dallo startup |
| `$77F82` | `DOSBase` | | dos.library |
| `$738DA` | `GfxBase` | | graphics.library |
| `$738DE` | `IntuitionBase` | | intuition.library |
| `$757A4` | `PartyList` | `struct Player *` | primo membro del party (lista concatenata) |
| `$757A8` | `CurrentPlayer` | `struct Player *` | membro selezionato |
| `$72726` | `SpellTable` | `struct SpellInfo[]` | descrittori degli incantesimi, 16 byte |
| `$757B2..$757B8` | `RestTime...` | | tempo di riposo mostrato nel menu del campo |

I nomi stanno in `tools/names.json` e valgono ovunque: moduli assembler,
sorgenti C generati, test differenziale.

## `struct Player` (membro del party)

| Offset | Campo | Note |
|---|---|---|
| `$00` | `next` | prossimo membro |
| `$08` | `items` | lista degli oggetti (`struct Item`) |
| `$18` | `name[]` | nome, terminato da NUL (usato con `strlen`) |
| `$58` | — | razza? (indice di una tabella da 16 byte; confronto con 4) |
| `$59` | — | classe? (indice della tabella `$711D8`, record da 6 byte) |
| `$71..$7C` | — | livelli per classe (byte), incrementati al passaggio di livello |
| `$7E` | `rest_flag` | 0 / 4 / 6: cosa farà il riposo |
| `$CC` | `spellbook[$8D]` | id incantesimo (7 bit) + bit 7 = da memorizzare |
| `$169` | — | incantesimi memorizzabili per classe e livello (9 per classe) |
| `$184` | `can_memorize` | ≠0: memorizza incantesimi riposando |

## `struct Item`

| Offset | Campo | Note |
|---|---|---|
| `$2A` | `next` | prossimo oggetto dello stesso proprietario |
| `$2E` | tipo | `$27`/`$28` pergamene, `'I'` contenitore di oggetti-incantesimo |
| `$3E` | `spell_slot[1..3]` | id incantesimo + bit 7 = da trascrivere |
| `$42` | `contents` | catena degli oggetti contenuti |

## `struct SpellInfo` (`SpellTable`, 16 byte)

| Offset | Campo |
|---|---|
| `$00` | classe dell'incantesimo |
| `$01` | livello (1..9); memorizzarlo costa 15 minuti per livello |
