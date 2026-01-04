## Introduction

In this project, we simulate the memory management of an operating system. To achieve this, a **Virtual Memory Manager (VMM)** was developed, responsible for managing memory pages belonging to four processes. In the simulation, these pages are represented by a virtual address and an access type (read/write, R/W), and they are processed using a **Round-Robin** scheduling strategy.

The role of the VMM is to consult the **page table** and, if the accessed page is present in memory, translate the virtual address into a physical address in RAM. If the page is not present in the page table, a **page fault** occurs. This means the page is stored in secondary memory and must be brought into RAM, an operation known as **swapping in**.

To load a new page into memory, an existing page must be removed from RAM (**swapping out**). Which one should be swapped out? The selection of the page to be replaced is determined by a **page replacement algorithm**. In this project, four page replacement algorithms were implemented and compared:

- **Not Recently Used (NRU):** global replacement  
- **Second Chance (2nd Chance):** global replacement  
- **Least Recently Used (LRU) / Aging:** local replacement  
- **Working Set (WS):** local replacement

## Compilation and Execution

The program was compiled using **GCC (GNU Compiler Collection)**, generating an executable named `main`:

First, generate 4 random files in order to use the main program. Each file is associated to a process and represents a sequence of page access (from page with address 0 to page with address 32) :

```bash
gcc -Wall file_generate.c func.c -o generate_exec
```

Then execute the executable file:
```bash
./generate_exec 
```

One the 

```bash
gcc main.c func.c -o main
```

Each page replacement algorithm was executed separately through the terminal in order to collect the simulation results. The following commands were used for each execution:

```bash
./main NRU
./main 2a_chance
./main LRU
./main WS 3
./main WS 5
```


