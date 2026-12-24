# Process Manager Simulator

A multithreaded simulation of how an operating system manages processes, written in C with POSIX threads. Built as a project for CSE321 (Operating Systems) at BRAC University.

The program keeps a shared process table and simulates `fork`, `exit`, `wait` and `kill` on it. Several worker threads run command scripts at the same time, and a monitor thread saves the table to a file as it changes. No real operating system processes are created.

## Features

- Process table with PID, parent PID, state and exit status (up to 64 processes)
- Process states: `RUNNING`, `WAITING` and `ZOMBIE`
- Blocking `wait`: the parent sleeps until a matching child becomes a zombie, then removes it from the table
- One worker thread per script file
- Shared data protected by a mutex, with condition variables for waiting and signalling
- Monitor thread that writes labelled snapshots to `snapshots.txt`

## Files

| File | Purpose |
| --- | --- |
| `main.c` | Starts the simulation and creates one worker thread per script |
| `pm.c` | Process table, process operations, monitor thread and script parser |
| `pm.h` | Data types, shared variables and function declarations |
| `thread0.txt`, `thread1.txt` | Example scripts |

## Build and run

Needs Linux (or WSL on Windows) with `gcc` and `make`.

```bash
make
./pm_sim thread0.txt thread1.txt
```

Without `make`:

```bash
gcc -Wall -Wextra -pthread -o pm_sim main.c pm.c
```

You can pass any number of script files. The first runs on thread 0, the second on thread 1, and so on.

## Script commands

One command per line:

| Command | Meaning |
| --- | --- |
| `fork P` | Create a child of process `P` |
| `exit P S` | Process `P` exits with status `S` and becomes a zombie |
| `wait P C` | Process `P` waits for child `C` (`-1` means any child) |
| `kill P` | Terminate process `P` (it becomes a zombie with status `-1`) |
| `sleep T` | Pause this thread for `T` milliseconds |

The simulation starts with one process, PID 1. New processes get PIDs 2, 3, 4 and so on. Commands that refer to a process that does not exist are ignored.

## Example

| Time | `thread0.txt` | `thread1.txt` |
| --- | --- | --- |
| 0 ms | `fork 1` creates PID 2 | `sleep 100` |
| 100 ms | sleeping | `fork 1` creates PID 3, `kill 3`, `exit 4 100` |
| 200 ms | `fork 1` creates PID 4, `exit 2 10` | finished |

`exit 4 100` has no effect here, because PID 4 does not exist until 200 ms.

Final output:

```text
Simulation complete.
PID		PPID		STATE		EXIT_STATUS
----------------------------------------------
1		0		RUNNING		-
2		1		ZOMBIE		10
3		1		ZOMBIE		-1
4		1		RUNNING		-
```

An entry from `snapshots.txt`:

```text
Thread 1 calls pm_kill 3
PID		PPID		STATE		EXIT_STATUS
----------------------------------------------
1		0		RUNNING		-
2		1		RUNNING		-
3		1		ZOMBIE		-1
```

## Known limitations

- The monitor holds one pending message at a time. If two threads change the table at almost the same moment, a snapshot can be missed. The process table itself stays protected by the mutex.
- `pm_wait` stores the parent's position in the table before it blocks. If an earlier entry is removed while it waits, the wrong process can be marked `RUNNING` or `WAITING`.
- A `wait` whose child never exits blocks forever, so the program does not finish.

## Author

**Shimla Aktar**, CSE, BRAC University
[LinkedIn](https://www.linkedin.com/in/shimla-aktar)
