# Test differenziale delle funzioni C

`tools/difftest.py` verifica che ogni funzione ricostruita in C si comporti
come la funzione originale, eseguendo entrambe in un 68000 emulato (Musashi,
modulo `machine68k` di amitools).

## Come funziona

* **A** = `orig/pod.exe` (codice a `$600000`), **B** = `build/pod` (codice a
  `$700000`). Il DATA di B è caricato in modo che ogni globale originale stia
  allo **stesso indirizzo** che in A (`$7xxxx`); le stringhe dei moduli C
  stanno subito prima.
* Per ogni caso (24 per funzione) entrambe le macchine ricevono la stessa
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
  osservabili (entrambe le versioni vanno in timeout): per questo il C
  generato dichiara `volatile` tutti i globali.
* Il consumo di stack non è confrontato: il codice SAS/C non ottimizzato usa
  più stack del Lattice originale; il test in emulatore usa `stack 40000`.
* Il comportamento temporale (vblank, blitter) non è modellato: l'ultima
  verifica è l'avvio in FS-UAE (`tools/uae_check.py`, `tools/bisect_uae.py`).
