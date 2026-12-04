# External Natural Merge Sort (2+1 Scheme)

**Database Structures – Project 1**  
**Author:** Paweł Hiszpański  
**Faculty of Electronics, Telecommunications and Informatics, Gdańsk University of Technology**

---

## 1. Project Overview

This project implements an external sorting algorithm for sequential files using **Natural Merge Sort** on disk-based tapes (3-tape **2+1 scheme**), along with a dedicated **block I/O buffering layer** simulating disk page transfers in RAM. It also includes an automated benchmarking suite to evaluate the operational complexity (number of sorting phases and block read/write operations) as a function of the number of records $N$.

---

## 2. Implemented Method

### 2.1. Natural Merge Sort
Natural merge sort takes advantage of existing ordered sequences in the input file. The file is treated as a sequence of **natural runs** — maximal contiguous subsequences of records ordered non-decreasingly by their sorting key:

$$x_1 \le x_2 \le \dots \le x_k$$

In consecutive phases, pairs of runs are merged into longer runs until **exactly one run** remains across the entire file.

### 2.2. 2+1 Scheme (3 Tapes)
Following the lecture specification, the **2+1 scheme** uses 3 tapes implemented as binary disk files:
- **Tape 1 ($T_1$):** Main tape containing the initial input data and, upon completion, the sorted output.
- **Tape 2 ($T_2$) & Tape 3 ($T_3$):** Auxiliary tapes used for alternating run distribution and subsequent merging.

### 2.3. Phase Definition
Each full sorting phase consists of two sub-phases:
1. **Distribution ($T_1 \to T_2, T_3$):** $T_1$ is read sequentially and natural runs are distributed alternately onto $T_2$ and $T_3$ (run 1 $\to T_2$, run 2 $\to T_3$, run 3 $\to T_2$, etc.).
2. **Merging ($T_2, T_3 \to T_1$):** Corresponding runs from $T_2$ and $T_3$ are read in pairs and merged into a single non-decreasing run written back to $T_1$. After merging, $T_2$ and $T_3$ are cleared.

### 2.4. Termination & Optimization
The `merge()` procedure counts the merged runs written to $T_1$. Once `mergedRuns <= 1`, the file is fully sorted and the algorithm terminates immediately — avoiding a redundant trailing distribution pass ($\frac{2N}{b}$ extra I/O operations). If the input file is already sorted (1 run detected during the initial distribution), the single run is copied back to $T_1$ via `copyBackFromT2()` with 0 merge phases.

### 2.5. Coalescing of Runs
When adjacent runs directed to the same auxiliary tape happen to satisfy the non-decreasing order condition at their boundary, they naturally coalesce into a single longer run. `NaturalRunReader` handles this seamlessly by checking the $\le$ condition continuously across records, improving convergence on partially ordered data.

---

## 3. Block I/O Simulation Layer

Disk operations are encapsulated in a separate logic layer (`class Tape`) simulating block-level page transfers:
- **Blocking factor ($b$ / `PAGE_SIZE`):** $b = 50$ records per disk page.
- **RAM buffer:** Each tape maintains an in-memory buffer `Record buffer[PAGE_SIZE]`.
- **Record-level interface:**
  - `readRecord(Record& r)`: Fetches a record from the RAM buffer; loads the next disk page via `readPage()` and increments `diskReads` when exhausted.
  - `writeRecord(Record r)`: Appends a record to the output buffer; flushes the page to disk via `flushPage()` and increments `diskWrites` once $b$ records accumulate.
  - `close()` / `finishWriting()`: Flushes any remaining partial page to disk so no records are lost.

---

## 4. Record Format & Sorting Key (Variant 51)

- **Record structure:**
  ```cpp
  struct Record {
      int a;
      int b;
      int c;
  };
  ```
- **Sorting key:** Least Common Multiple (LCM) of the absolute values of the three fields:
  $$K(r) = \operatorname{LCM}(|a|, |b|, |c|)$$
- **Key calculation:** Computed using the Euclidean algorithm for $\operatorname{GCD}(a, b)$ and:
  $$\operatorname{LCM}(a, b) = \left(\frac{a}{\operatorname{GCD}(a, b)}\right) \cdot b$$
  All intermediate calculations in `gcd()` and `lcmKey()` use 64-bit integers (`long long`) to prevent arithmetic overflow.
- **Ordering relation:** Record $r_1$ precedes (or equals) $r_2$ if $K(r_1) \le K(r_2)$.

---

## 5. Test File Format & Program Usage

The program supports three input modes via a console menu:
1. Random record generation ($a, b, c \in [1, 100]$) for a given $N$.
2. Manual input via keyboard.
3. Loading from a plain text file (`dane_testowe.txt`), where each record consists of three whitespace-separated integers:
   ```text
   12 5 7
   4 9 5
   6 10 3
   2 8 11
   ```
   *(For `(12, 5, 7)`, $\operatorname{LCM}(12, 5, 7) = 420$.)*

An optional **step mode** prints the contents of all three tapes after every distribution and merge sub-phase. At the end, the program prints the sorted tape and total phases, block reads, and block writes.

---

## 6. Build & Run

### Compile with `g++`
```bash
g++ -O2 scalanie_naturalne/main.cpp -o natural_merge_sort
./natural_merge_sort
```

*(You can also open `scalanie_naturalne.sln` in Visual Studio on Windows.)*

### Run Automated Experiment & Charts (Python)
```bash
python eksperyment.py
python generuj_wykresy.py
```

---

## 7. Experimental Evaluation

### 7.1. Methodology
Experiments were automated with `eksperyment.py` across **9 dataset sizes**:
$$N \in \{100, 500, 1\,000, 5\,000, 10\,000, 50\,000, 100\,000, 500\,000, 1\,000\,000\}$$

Each size was tested **3 times** (`REPEATS = 3`) with random values in $[1, 100]$, and I/O counters were reset right before `sort()` so initial data generation did not affect measurements.

### 7.2. Theoretical Model
For a random file of $N$ records with expected initial runs $r \approx \frac{N}{2}$ and blocking factor $b = 50$:

$$F_{\text{theo}} = \left\lceil \log_2 \left(\frac{N}{2}\right) \right\rceil = \lceil \log_2 N \rceil - 1$$

$$IO_{\text{theo}} = 4 \cdot \frac{N}{b} \cdot \left\lceil \log_2 \left(\frac{N}{2}\right) \right\rceil$$

### 7.3. Results

| Records ($N$) | Measured Phases | Theoretical Phases $\lceil\log_2(N/2)\rceil$ | Block Reads | Block Writes | Total I/O (Measured) | Total I/O (Theoretical) | Relative I/O Error |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **100** | 6.0 | 6 | 30 | 30 | 60 | 48 | +25.0% |
| **500** | 8.0 | 8 | 168 | 168 | 336 | 320 | +5.0% |
| **1 000** | 9.0 | 9 | 368 | 368 | 737 | 720 | +2.3% |
| **5 000** | 12.0 | 12 | 2 412 | 2 412 | 4 824 | 4 800 | +0.5% |
| **10 000** | 13.0 | 13 | 5 213 | 5 213 | 10 425 | 10 400 | +0.24% |
| **50 000** | 15.0 | 15 | 30 015 | 30 015 | 60 030 | 60 000 | +0.05% |
| **100 000** | 16.0 | 16 | 64 016 | 64 016 | 128 032 | 128 000 | +0.025% |
| **500 000** | 18.0 | 18 | 360 018 | 360 018 | 720 035 | 720 000 | +0.005% |
| **1 000 000** | 19.0 | 19 | 760 019 | 760 019 | 1 520 038 | 1 520 000 | +0.0025% |

### 7.4. Plots

![Summary I/O and Phases Plot](wykres_zbiorczy.png)
*Figure 1: Left – total block I/O operations vs. $N$ (log-log scale). Right – number of sorting phases vs. $N$ (log-linear scale).*

![Linear I/O Plot](wykres_io_liniowy.png)
*Figure 2: Total block I/O operations vs. $N$ on a linear scale.*

---

## 8. Conclusions

1. **Exact Phase Match:** Measured phases match the theoretical $\lceil\log_2(N/2)\rceil$ across all 9 tested dataset sizes ($100\% $ agreement), confirming both the phase-counting logic (distribution + merge = 1 phase) and the probabilistic $r \approx N/2$ model.
2. **Read/Write Symmetry:** In every run, `avg_reads == avg_writes`, reflecting the 2+1 scheme where every record is read and written once during distribution and once during merging.
3. **Small-$N$ Discrepancy (Partial Blocks):** For small $N$ (e.g., $N = 100$: 60 measured vs. 48 theoretical I/O), random run splits across $T_2$ and $T_3$ leave partial pages at tape ends that still require a full `flushPage()` write. At 2 total pages, 1–2 extra partial pages represent a $+25\%$ relative overhead.
4. **Asymptotic Convergence:** As $N$ grows, boundary effects become negligible — dropping below $0.25\%$ at $N = 10\,000$ and reaching **$0.0025\%$** at $N = 1\,000\,000$.
5. **Blocking Factor Impact:** Buffering $b = 50$ records per page reduces physical disk transfers 50-fold compared to unbuffered record-by-record I/O.

---

## 9. Repository Structure

```text
.
├── scalanie_naturalne/
│   ├── main.cpp                  # C++ implementation (Tape, NaturalRunReader, NaturalMergeSort)
│   └── dane_testowe.txt          # Sample input test file
├── eksperyment.py                # Automated experiment runner
├── generuj_wykresy.py            # Matplotlib chart generator
├── wyniki_eksperymentu.csv       # Raw benchmark results
├── wykres_zbiorczy.png           # Log-log I/O & phases chart
├── wykres_io_liniowy.png         # Linear I/O chart
├── sprawozdanie.md               # Polish report (Markdown)
├── Sprawozdanie - projekt1.pdf   # Polish report (PDF)
└── README.md
```
