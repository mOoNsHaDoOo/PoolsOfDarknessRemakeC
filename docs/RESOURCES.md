# Risorse e decompressione

Ricostruito dal codice (`GlibEntryAddr`, `GlibEntrySize`, `GlibReadText`,
`GlibUnpackEntry`, `HuffmanDecode`, `UnpackLZ`, `BuildTextHuffman`); i nomi
sono in `tools/names.json`.

## Caricamento

* `LoadFromDisk(disk, name, ..., callback)` apre un file sul disco indicato
  (lettera `A`, `S`, ... del disco del gioco) e, se manca, chiede il disco
  (`AskForDisk`) finché non c'è; la `callback` legge il contenuto (per
  esempio `ReadPaletteFile`, `ReadDecodeTable`).
* `LoadDataFile(name, ..., id, &size, dest)` carica il blocco `id` di un
  file dati (gruppo scelto con `SetLoadGroup`); `LoadPicture` fa lo stesso
  per le immagini, che occupano uno dei 16 slot di `PictureSlots`
  (`FreePicture` lo libera).
* Le risorse caricate stanno in un'area unica: `ResourceIndex` (48 byte,
  `$FF` = slot libero) dà per ogni id la posizione in `ResourceTable`;
  `ResourceAddr(id)` restituisce l'indirizzo, `ResourceSize`, `FreeResource`,
  `ResetResources`, `ResourceShift` (compatta l'area).

## Contenitore GLIB

Molti file sono archivi con questa intestazione (big-endian):

| Offset | Contenuto |
|---|---|
| `+$00` | `'GLIB'` (`$474C4942`) |
| `+$08` | numero di blocchi |
| `+$10 + 4·n` | offset del blocco `n` dall'inizio del file; la dimensione è la differenza con l'offset successivo |

`GlibEntryAddr(glib, n)` e `GlibEntrySize(glib, n)` controllano il magic e
l'indice (messaggio d'errore altrimenti). `ImageHeader(glib, n, &hdr)` copia
gli 8 byte d'intestazione di un'immagine e restituisce l'indirizzo dei dati.

## Compressione

* **Testo — Huffman a tabella.** `BuildTextHuffman` costruisce
  (`TextHuffmanTable`) due tabelle da 256 voci (simbolo, lunghezza del
  codice) a partire da una stringa di caratteri ordinati per frequenza
  (`"\n\rbIvETANkSOR'LCD-GHWMPUBFYx?qKVj01)(z43!%X5287Z*9/&6J#^+;Q:\"\t"`):
  `HuffmanDecode(src, dst, count, table)` legge 8 bit alla volta, emette il
  simbolo e avanza della lunghezza; una lunghezza con il bit 7 rimanda a una
  seconda tabella (`+$200`). `GlibReadText` decodifica un blocco con il primo
  byte a bit 7 (lunghezza a 15 bit nei primi due byte).
* **Dati — LZ.** `UnpackLZ(src, dst)`: i byte di controllo con il bit 7 a
  zero introducono una sequenza (nei bit 3-4 del byte seguente il numero di
  byte letterali da copiare, il resto un riferimento all'indietro); il
  formato completo non è ancora documentato.
* `GlibUnpackEntry` sceglie il metodo dal tipo del blocco (3 = Huffman con
  `TextHuffmanTable`; gli altri passano da `UnpackBits` o da `UnpackLZBlock`).
* **Righe di bitplane — PackBits.** `UnpackBits` (conteggio con segno:
  positivo = byte letterali, negativo = byte ripetuto), usato da
  `DrawRLEImage`.

## Bitplane

`ChunkyToPlanar4` converte pixel a 4 bit (due per byte) nei 4 bitplane;
`MergePlanes4/5` copiano bit per bit sotto una maschera; `DrawPacked4Planes`
e `DrawPacked5Planes` disegnano un'immagine compressa direttamente nello
schermo a 4 o 5 piani; `DrawImageBits` sceglie fra blitter
(`BlitCopy`/`BlitMasked`) e copia a CPU.
