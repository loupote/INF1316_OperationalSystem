# Inter-Process Communication Using System Calls

## Introduction

This project demonstrates the use of system calls to establish communication between processes. This Inter-Process Communication (IPC) mechanism is applied to a scenario involving aircraft managed by a controller, allowing them to land at an airport safely without the risk of collision.

## Tools Used

The project makes use of the following IPC and process management mechanisms:

1. **System calls** for process management  
2. **Shared memory** for inter-process data exchange  
3. **Signals** for process control and synchronization  

## Compilation

To compile the program, run:

```bash
gcc -Wall -o executavel main.c func.c
```

## Execution

Run the program using the following command to generate 4 aircrafts:

```bash
./executavel 4
```

## Signal Handling

When prompted, press **Ctrl + Z** to temporarily stop the program. To continue execution, send the **SIGCONT** signal to the parent process using the command provided in the terminal output. This allows the program to resume its operation correctly.

