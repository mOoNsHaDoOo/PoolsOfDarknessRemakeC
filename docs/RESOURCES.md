# Risorse e decompressione

Ricostruito dal codice (`GlibEntryAddr`, `GlibEntrySize`, `GlibConvert`,
`GlibUnpackEntry`, `HuffmanDecode`, `MakeHuffmanTable`, `UnpackLZ`,
`UnpackBits`, `LzwUnpack`); i nomi sono in `tools/names.json`.

## Caricamento

* `LoadFromDisk(disk, name, ..., callback)` apre un file sul disco indicato
  (lettera `A`, `S`, ... del disco del gioco) e, se manca, chiede il disco
  (`AskForDisk`) finché non c'è; la `callback` legge il contenuto (per
  esempio `ReadFontFile`, `ReadDecodeTable`).
* `LoadDataFile(name, ..., id, &size, dest)` carica il blocco `id` di un
  file dati (gruppo scelto con `SetLoadGroup`): dalla risorsa in memoria se
  c'è, altrimenti dall'archivio `.glb` sul disco.
* `LoadPicture(name, id, kind, mask, &handle)` carica un'immagine da una
  libreria di tasselli (`.tlb`) in uno dei 16 slot di `PictureSlots`
  (`FreePicture` lo libera).
* Le risorse caricate stanno in un'area unica: `ResourceIndex` (48 byte,
  `NO_GROUP` = -1: id non caricato) dà per ogni id il gruppo, il cui inizio
  è in `ResourceTable`;
  `ResourceAddr(id)` restituisce l'indirizzo, `ResourceSize`, `FreeResource`,
  `ResetResources`, `ResourceShift` (inserisce o toglie byte dentro una
  risorsa, spostando quelle che seguono).

## Contenitore GLIB

Molti file sono archivi con questa intestazione (big-endian):

| Offset | Contenuto |
|---|---|
| `+$00` | `'GLIB'` (`$474C4942`, `GLIB_MAGIC`) |
| `+$04` | dimensione dell'archivio (non compresso) |
| `+$08` | numero di blocchi (word) |
| `+$0A` | compressione dell'archivio (byte, `GLIB_PACK_*`, 0 = nessuna) |
| `+$0B` | diverso da 0: il blocco 0 è una tabella di id |
| `+$0C` | tipo del contenuto (firma registrata con `RegisterLibSignature`) |
| `+$10 + 4·n` | offset del blocco `n` dall'inizio del file; la dimensione è la differenza con l'offset successivo |

(`struct GlibHeader` in `include/glib_count.h`.) `GlibEntryAddr(glib, n)` e
`GlibEntrySize(glib, n)` controllano il magic e l'indice (messaggio
d'errore altrimenti). `ImageHeader(glib, n, &info)` copia gli 8 byte
d'intestazione di un'immagine (`struct ImageInfo`) e restituisce
l'indirizzo dei dati. `GlibConvert` prepara un archivio appena letto:
lo decomprime e passa ogni blocco al convertitore registrato per il suo
tipo.

## Compressione

`GlibUnpackEntry(group, offset, packed, unpacked, method)` decomprime sul
posto un archivio intero (tutto ciò che segue l'intestazione), a pezzi di
`$2000` byte, con il metodo del campo `+$0A`:

| `GLIB_PACK_*` | Metodo |
|---|---|
| 1 `BITS` | `UnpackBits` (PackBits) |
| 2 `HUFFMAN` | `HuffmanDecode` con la tabella letta dal file (`ReadDecodeTable`) |
| 3 `LZW` | `LzwUnpack` (codici di 10 bit) |
| 4 `TEXT` | `HuffmanDecode` con la tabella dei testi (`BuildTextHuffman`) |
| 5 `LZ` | `UnpackLZ` (attraverso `UnpackLZBlock`) |

* **Huffman a tabella.** `MakeHuffmanTable` riempie una tabella di 256
  simboli seguiti da 256 lunghezze di codice, indicizzata dai prossimi 8
  bit dell'ingresso: un simbolo con un codice di n bit occupa 2^(8-n) voci.
  `BuildTextHuffman` la costruisce per i testi da gruppi di simboli con
  codici di 3, 4, 5, 6 e 8 bit. `HuffmanDecode(src, dst, count, table)`
  legge 8 bit alla volta, emette il simbolo e avanza della lunghezza; una
  lunghezza con il bit 7 (le ultime due voci) rimanda a una seconda tabella
  (`+$200`) con i byte a 8 bit. `GlibReadText` (mai chiamata dal gioco,
  `docs/UNUSED.md`) decodifica un testo con il primo byte a bit 7
  (lunghezza a 15 bit nei primi due byte).
* **LZ.** `UnpackLZ(src, dst)`, per byte di controllo `c`:
  * `0xxxxxxx d`: `(d >> 3) & 3` byte letterali, poi `(d & 7) + 3` byte
    copiati da `((d & $E0) << 2 | c) + 1` byte prima;
  * `10xxxxxx d e`: `e & 3` letterali, poi `(d & $1F) + 3` byte da
    `((e & $FC) << 7 | (d & $E0) << 1 | c & $3F) + 1` byte prima;
  * `110lnnnn`: byte letterali, `nnnn`, oppure con `l` = 0 `(nnnn + 1) * 4`;
  * `111xxxxx`: fine.
* **PackBits.** `UnpackBits`: un byte di controllo `n >= 0` è seguito da
  `n + 1` byte da copiare, uno negativo da un byte da ripetere `1 - n`
  volte; usato anche da `DrawRLEImage` per le righe delle immagini.

## Bitplane

`ChunkyToPlanar4` converte pixel a 4 bit (due per byte) nei 4 bitplane;
`MergePlanes4/5` copiano uno schermo di 4 o 5 piani su un altro pixel per
pixel in ordine sparso (la dissolvenza); `DrawPacked4Planes` e
`DrawPacked5Planes` disegnano un'immagine con maschera (la maschera e 4 o 5
piani) direttamente nei piani dello schermo; `DrawImageBits` sceglie fra
blitter (`BlitCopy`/`BlitMasked`) e copia a CPU.
