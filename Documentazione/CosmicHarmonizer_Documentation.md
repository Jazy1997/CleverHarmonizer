# CleverVoicing — Documentazione Tecnica

## Cos'è

CleverVoicing è un plugin Max for Live che armonizza in tempo reale un segnale audio monofono (voce, sassofono, qualsiasi strumento melodico) generando automaticamente 4 voci di accompagnamento. A differenza di un harmonizer tradizionale — che traspone staticamente la nota suonata di un intervallo fisso — CleverVoicing ragiona sul **contesto armonico**: sceglie il voicing più appropriato in base alla relazione tra la nota suonata e una fondamentale di riferimento scelta dall'utente.

---

## Logica di funzionamento

### Il principio centrale

La nota suonata viene analizzata e confrontata con la **fondamentale di riferimento**. Questo confronto produce un **indice intervallare** (0–11) che rappresenta la funzione armonica della nota nel contesto scelto:

```
0  = tonica
1  = seconda minore
2  = seconda maggiore
3  = terza minore
4  = terza maggiore
5  = quarta giusta
6  = quarta aumentata / quinta diminuita
7  = quinta giusta
8  = sesta minore
9  = sesta maggiore
10 = settima minore
11 = settima maggiore
```

Questo indice viene usato per selezionare il voicing corretto all'interno del tipo di accordo scelto.

### Esempio pratico

- Fondamentale di riferimento: **C**
- Tipo di accordo scelto: **maj7**
- Nota suonata: **E** (MIDI 64)

```
(64 % 12 - 0 + 12) % 12 = 4  →  terza maggiore
coll HarmMatrix [maj7][4] = -2, -4, -9, -12
Output: E + (E-2) + (E-4) + (E-9) + (E-12)
      = E + D + C# + G + E (ottava sotto)
```

---

## Architettura della patch

Il plugin è composto da diversi moduli che lavorano in sequenza:

```
[Segnale audio] → [p AdjustableTracking] → pitch MIDI
                                               |
[live.tab Fondamentale] → fondamentale 0-11    |
                                   |           |
                        [(nota%12 - fond + 12) % 12]
                                   |
                             indice 0-11
                                   |
[live.tab Tipo accordo] → tipo 0-N → [* 12] → chiave coll
                                   |
                           [coll HarmMatrix]
                                   |
                           [unpack 0 0 0 0]
                            |    |    |    |
                           v1   v2   v3   v4  (offset in semitoni)
                            |    |    |    |
                    [p BbMidiQuantGlide 1..4]
                            |    |    |    |
                    [pfft~ M4L.dl.transposer~] × 4
```

---

## I moduli in dettaglio

### 1. `p AdjustableTracking` — Pitch Tracker

Analizza il segnale audio in ingresso usando `sigmund~` e ne estrae il pitch in tempo reale.

**Parametri di `sigmund~` configurabili tramite il Stability Dial:**

| Modalità | npts | hop | minpower | Caratteristica |
|---|---|---|---|---|
| Hyper | 256 | 256 | 10 | Velocissimo, meno stabile |
| Fast | 512 | 512 | 20 | Rapido |
| Balanced | 1024 | 512 | 30 | Default |
| Moderate | 2048 | 1024 | 40 | Stabile |
| Stable | 4096 | 2048 | 50 | Molto stabile, più lento |

Il modulo include un **gate dinamico** che apre il flusso del pitch solo quando il segnale supera una soglia di ampiezza — evitando che note spurie o rumore vengano armonizzati. La soglia cambia in base alla modalità di stabilità.

Il pitch viene arrotondato a MIDI intero tramite `+ 0.5` → `change` per evitare ridondanze.

---

### 2. Calcolo dell'indice intervallare

Il cuore logico del plugin. Riceve la nota MIDI suonata e la fondamentale (0–11) e calcola la relazione intervallare:

```
indice = (nota_suonata % 12 - fondamentale + 12) % 12
```

Il `% 12` sulla nota riduce qualsiasi ottava alla sua classe di altezza (tutti i La diventano 9, tutti i Sol diventano 7, ecc.).

Il `+ 12` prima del secondo `% 12` evita risultati negativi in caso di sottrazioni.

**Il calcolo si riesegue in due casi:**
- Quando cambia la **nota suonata** (arriva un nuovo pitch dal tracker)
- Quando cambia la **fondamentale** (l'utente seleziona una nota diversa)

Questo è gestito tramite un doppio meccanismo `f` / `t b i` che memorizza l'ultimo valore di ciascuno e forza il ricalcolo quando cambia l'altro.

---

### 3. `coll HarmMatrix` — Il dizionario dei voicing

Una collection Max che funge da **lookup table bidimensionale**. Contiene tutti i voicing pre-calcolati, indicizzati tramite la formula:

```
chiave = (tipo * 12) + intervallo
```

Questo permette di usare una singola coll con chiavi progressive per tutti i tipi di accordo:

| Tipo | Chiavi |
|---|---|
| maj7 (0) | 0 – 11 |
| -7 (1) | 12 – 23 |
| 7 (2) | 24 – 35 |
| Barry Harris (3) | 36 – 47 |

Ogni voce della coll contiene **4 offset in semitoni** rispetto alla nota suonata (es. `-3 -6 -9 -12`).

La coll ha `embed` attivo — i dati vengono salvati direttamente nel file `.amxd`.

---

### 4. `p BbMidiQuantGlide` (× 4) — Glide per voce

Ogni voce ha la propria subpatch di glide. Riceve:
- **Inlet 1**: nota MIDI base (la nota suonata)
- **Inlet 2**: offset in semitoni dalla coll

Internamente calcola la nota assoluta (`base + offset`), la filtra con `split 30 100` per eliminare valori fuori dal range MIDI suonabile, applica il glide tramite `line`, e restituisce l'offset con portamento applicato al `pfft~ transposer~`.

**Il glide funziona così:**
1. Somma `base + offset` → nota assoluta
2. `pack [nota, tempo_ms]` → `line @floatoutput` → interpola fluidamente
3. `switch` seleziona tra modalità stepped (`round`) o continua (float)
4. Sottrae la base → restituisce l'offset con glide applicato

---

### 5. `pfft~ M4L.dl.transposer~` (× 4) — Trasposizione audio

Riceve l'offset in semitoni (con glide) e traspone il segnale audio originale di quella quantità. Usa la FFT con finestra da 2048 campioni e overlap 4x per una qualità di trasposizione elevata.

---

## I controlli UI

### `live.tab` Fondamentale
Seleziona la nota di riferimento tra le 12 note cromatiche (C, C#/Db, D, D#/Eb, E, F, F#/Gb, G, G#/Ab, A, A#/Bb, B). Invia il valore via `s ---Root` a tutta la patch.

### `live.tab` Tipo di accordo
Seleziona il tipo di armonizzazione. Ogni opzione corrisponde a una riga della `coll HarmMatrix` con 12 voicing interni (uno per ogni funzione armonica).

| Opzione | Descrizione |
|---|---|
| maj7 | Voicing per accordi maggiori con settima maggiore |
| -7 | Voicing per accordi minori con settima minore |

### Stability Dial
Controlla la velocità e precisione del pitch tracking. Valori bassi = risposta più rapida ma meno stabile. Valori alti = più stabile ma con più latenza. Il valore default è **Balanced**.

### Glide
Controlla il tempo di portamento tra una nota e l'altra per ciascuna delle 4 voci armoniche.

---

## La `coll HarmMatrix` — struttura dati

### Formato

Ogni riga ha il formato:
```
chiave, offset1 offset2 offset3 offset4;
```

Gli offset sono in **semitoni relativi alla nota suonata**, sempre negativi (le voci si trovano sotto la nota principale).

### Voicing attualmente caricati

#### maj7 (chiavi 0–11)

| Chiave | Intervallo | Offset |
|---|---|---|
| 0 | tonica | -5 -8 -10 -12 |
| 1 | 2m | -3 -6 -9 -12 |
| 2 | 2M | -2 -7 -10 -12 |
| 3 | 3m | -3 -6 -9 -12 |
| 4 | 3M | -2 -4 -9 -12 |
| 5 | 4 | -1 -5 -10 -12 |
| 6 | 4+ | -3 -6 -9 -12 |
| 7 | 5 | -3 -5 -7 -12 |
| 8 | 6m | -4 -6 -8 -12 |
| 9 | 6M | -2 -5 -9 -12 |
| 10 | 7m | -3 -6 -9 -12 |
| 11 | 7M | -4 -7 -9 -11 |

#### -7 (chiavi 12–23)

| Chiave | Intervallo | Offset |
|---|---|---|
| 12 | tonica | -1 -5 -9 -12 |
| 13 | 2m | -3 -6 -9 -12 |
| 14 | 2M | -2 -6 -7 -11 |
| 15 | 3m | -1 -3 -8 -10 |
| 16 | 3M | -3 -6 -9 -12 |
| 17 | 4 | -2 -5 -10 -12 |
| 18 | 4+ | -3 -6 -9 -12 |
| 19 | 5 | -4 -7 -8 -12 |
| 20 | 6m | -1 -5 -6 -12 |
| 21 | 6M | -2 -6 -9 -12 |
| 22 | 7m | -3 -7 -8 -10 |
| 23 | 7M | -4 -8 -9 -11 |

---

## Come estendere il plugin

### Aggiungere un nuovo tipo di accordo

1. Aggiungere una nuova opzione al `live.tab` tipo accordo
2. Aprire la `coll HarmMatrix` (doppio click)
3. Aggiungere 12 righe con chiavi da `tipo * 12` a `tipo * 12 + 11`
4. Verificare che `Save Data With Patcher` sia attivo nell'Inspector della coll

### Esempio — aggiungere "7" come tipo 2

```
24, -2 -5 -8 -12;   ← 7, tonica
25, -3 -6 -9 -13;   ← 7, 2m
26, -4 -7 -10 -14;  ← 7, 2M
...
35, -3 -6 -9 -12;   ← 7, 7M
```

---

## Note tecniche

### Il pattern send/receive wireless
Tutti i parametri globali viaggiano via `s ---NomePar` / `r ---NomePar`. Il prefisso `---` è una convenzione per evitare collisioni accidentali con altri device caricati nella stessa sessione Live.

### Il ciclo r → tab → s
Il `live.tab` è inserito in un ciclo `r → tab → s` che garantisce la sincronizzazione bidirezionale: il tab si aggiorna sia quando l'utente clicca, sia quando un altro modulo cambia il valore programmaticamente. Il ciclo non crea loop perché `live.tab` non rimanda il segnale se il valore non è cambiato.

### Il timing in Max
Max processa i messaggi da destra verso sinistra. Tutti i punti critici di timing usano oggetti `t b i` / `t i b` / `t i i` per garantire l'ordine corretto di esecuzione, evitando race conditions in cui un calcolo parte prima che tutti i suoi input siano aggiornati.

---

## Requisiti

- Ableton Live 11 o superiore
- Max for Live 8 o superiore
- Un segnale audio monofono in ingresso (voce, sassofono, tromba, ecc.)
- Un controller MIDI per la selezione della fondamentale (opzionale ma consigliato)
