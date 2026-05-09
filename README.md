# CPU Scheduling Simulation (FCFS and Round Robin)

This assignment simulates process scheduling in C using an event-driven model.

It evaluates:
- **FCFS** (implemented by using a very large quantum)
- **Round Robin** with `q = 10`
- **Round Robin** with `q = 5`

The simulator reads process definitions from an input file, executes scheduling decisions over time, and prints per-process and aggregate performance metrics.

---

## Input Format (`input.txt`)

The file structure is:

1. First line: number of processes `N`
2. For each process:
   - `process_id arrival_time`
   - alternating CPU and I/O burst times
   - terminated by `-1`

Example (single process style):

```txt
1 0 11 115 8 144 10 -1
```

This means:
- process id = 1
- arrival = 0
- CPU 11 -> IO 115 -> CPU 8 -> IO 144 -> CPU 10 -> end

---

## Build and Run

> Recommended environment: Linux/WSL (the Make targets use Unix commands like `rm` and `./binary`).

### Normal Build and Run

```bash
make compile
make run
```

### Verbose Build and Run

```bash
make vcompile
make vrun
```

### Build Workload Generator

```bash
make db
./genproc 20
```