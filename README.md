# Operating Systems Lab Coursework (MC23BT018)

Five C++ lab assignments on operating-system concepts. Each lab is self-contained in its own folder with its own makefile and PDF report.

Everything targets **Linux** (it uses `fork`, `exec`, signals, pipes, System V shared memory, POSIX semaphores and sockets). On Windows, build and run inside **WSL**. Tested on Ubuntu under WSL 2 with g++ 15.2.

| Folder | Topic | OS concepts |
|---|---|---|
| `mc23bt018_lab0` | Image sharpening (PPM) | baseline program, timing with `std::chrono` |
| `mc23bt018_lab2` | Parallel file search | `fork`/`execl`/`wait`, process trees, exit status, process groups, `SIGTERM` |
| `mc23bt018_lab3` | CPU scheduling simulator | FIFO, non-preemptive SJF, preemptive SJF (SRTF), Round Robin; 1 and 2 cores; CPU/I-O bursts |
| `mc23bt018_lab4` | Virtual memory simulator | paging, page/frame tables, FIFO / LRU / Random / Optimal replacement, global vs local allocation |
| `mc23bt018_lab5` | Parallel sharpening pipeline | pipes, shared memory + atomics, threads + semaphores, TCP sockets |

## Lab 0: image sharpener
`src/image_sharpener.cpp` and `src/libppm.cpp`. The program reads a binary PPM (P6) and runs three stages, printing the duration of each:

- **S1 (smoothen):** 3×3 box filter. Neighbours outside the image count as 0, and the sum is always divided by 9.
- **S2 (find details):** `max(0, original − smoothed)`.
- **S3 (sharpen):** `min(255, original + details)`.

```sh
cd mc23bt018_lab0/src
make build-sharpen                       # -> ./a.out
./a.out in.ppm out.ppm                   # or: make run-sharpen INPUT=1 OUTPUT=out  (uses ../images/)
bash script.sh                           # averages 5 runs over ../images/1..7.ppm (images not included)
```

## Lab 2: parallel search
The programs search a file for a pattern.
- **`part1_searcher`** searches a range in a single process.
- **`part2_partitioner`** splits the range recursively with `fork`+`execl` until a chunk is no larger than `max-chunk-size`, then runs `part2_searcher` on each chunk. Each searcher reads `pattern_length − 1` extra bytes, so a match that straddles a chunk boundary is still found.
- **`part3_partitioner`** is the same, but when the pattern is found it sends `SIGTERM` to the whole process group to stop the other searchers.

The exit status is **1 = found, 0 = not found** for searchers and partitioners (Part 1 uses 0 = found).

```sh
cd mc23bt018_lab2/src
make build-part1 build-part2 build-part3
./part2_partitioner.out <file> <pattern> <start> <end> <max-chunk-size>
make run-part2      # expects file.txt (not included)
```

## Lab 3: CPU scheduling
The workload files (`process1..3.dat`) contain one process per line inside `<pre>…</pre>`:
`arrival cpu io cpu io … cpu -1`.

A process is ready at its arrival time. SJF policies break ties between equal-length jobs by earlier arrival, then lower process id (FCFS). A CPU burst dispatched at time *s* ends at *s + burst*, and the following I/O makes the process ready again at *end + io*. **Turnaround = completion − arrival.** "Simulator Runtime" is the completion time of the last process.

```sh
cd mc23bt018_lab3
make all
./single_core/fifo_single  FIFO  process1.dat [out.txt]
./single_core/npsjf_single NPSJF process1.dat [out.txt]
./single_core/psjf_single  PSJF  process1.dat [out.txt]
./single_core/rr_single    RR    process1.dat <quantum> [out.txt]
./two_core/{fifo,npsjf,psjf}_two_core <name> process1.dat [out.txt]
./two_core/rr_two_core RR process1.dat <quantum> [out.txt]
make run_rr_single QUANTUM=10            # run one algorithm on all three workloads
```

Each run prints average and maximum turnaround time and the simulator runtime, then writes the per-CPU timeline (`P<id>,<burst#>  start  end`).

The timeline's `end` column is **inclusive** for `fifo_single` and `npsjf_single` and **exclusive** for the other six programs.

Results on the provided workloads (quantum 10):

| Workload | Policy | 1 core avg / max TAT / runtime | 2 cores avg / max TAT / runtime |
|---|---|---|---|
| process1 | FIFO | 1091.00 / 1423 / 1427 | 533.43 / 723 / 723 |
|  | NPSJF | 755.29 / 1419 / 1429 | 448.57 / 718 / 728 |
|  | PSJF | 610.29 / 1419 / 1429 | 363.57 / 720 / 720 |
|  | RR | 884.00 / 1431 / 1431 | 450.00 / 757 / 757 |
| process2 | FIFO | 618.61 / 931 / 957 | 259.56 / 483 / 509 |
|  | NPSJF | 215.50 / 935 / 961 | 107.39 / 522 / 548 |
|  | PSJF | 152.56 / 942 / 968 | 88.33 / 564 / 590 |
|  | RR | 286.22 / 935 / 961 | 136.94 / 495 / 521 |
| process3 | FIFO | 1249.25 / 2062 / 2089 | 633.00 / 1061 / 1101 |
|  | NPSJF | 961.00 / 2055 / 2095 | 519.83 / 1065 / 1105 |
|  | PSJF | 904.50 / 2071 / 2091 | 487.08 / 1072 / 1092 |
|  | RR | 1267.00 / 2056 / 2096 | 627.50 / 1029 / 1069 |

## Assignment 4: virtual memory
The trace format is one access per line: `pid,address` (decimal, or hex with a `0x` prefix).

```sh
cd mc23bt018_lab4
make simulator                            # make / make all also runs every policy (run-all)
./simulator -p <page_size> -n <frames> -r FIFO|LRU|Random|Optimal -a Global|Local traces/combined.trace
```

The simulator prints total accesses, total page faults, the fault rate and faults per process.

- **Local allocation** gives each process `frames / processes` frames, and needs at least one frame per process.
- **Random** is seeded from `std::random_device`, so its fault counts vary between runs.

## Assignment 5: parallel sharpening pipeline
The pipeline is S1→S2→S3 in 32-row tiles, run 1000 times over `images/input.ppm`. Every variant must produce the same image as Part 1, and they do.

| Target | Variant | Output |
|---|---|---|
| `make part1` | sequential baseline | `output_part1.ppm` |
| `make part2_1` | 3 processes, pipes | `output_part2_1.ppm` |
| `make part2_2` | 3 processes, System V shared memory + `std::atomic` counters | `output_part2_2.ppm` |
| `make part2_3` | 3 threads, bounded buffers + POSIX semaphores | `output_part2_3.ppm` |
| `make run_part3_1_A` / `run_part3_1_B IP=… PORT=…` | S1+S2 on server A, S3 on client B (TCP) | `output_part3_1.ppm` (on B) |
| `make run_part3_2_A` / `run_part3_2_B IP=… PORT=…` | S1 on A, S2+S3 on B, tiles carry magic/order/FNV-1a checksum | `output_part3_2.ppm` (on B) |

Run the programs from the assignment folder, because they open `images/input.ppm` by relative path. Start server A first. `make help` lists all targets.

## Known limitations
- **Linux only:** fork/exec, System V IPC and BSD sockets are required.
- **Images:** PPM readers support only `maxval ≤ 255`. Lab 0 expects P6; Assignment 5 accepts P3 or P6.
- **Lab 3 parsers:** the two-core FIFO/NPSJF/RR parsers rely on each line having the valid `cpu io … cpu -1` shape.
- **Lab 2:** positions are `int` (Part 2) or `long long` (Part 3), and Part 2 cannot search files larger than 2 GiB.
- **Assignment 5, Part 3:** sends raw host-endian integers, so both machines must share the same byte order.
- **Assignment 5, Part 2.2:** stages busy-wait on atomic counters by design.
