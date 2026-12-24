# Logic Quest: From a RISC-V CPU to Encrypted Path Planning

My work for the **Logic Quest (LQ)** tasks: a RISC-V processor written in Verilog, first single-cycle and then 5-stage pipelined, an SPI master, and a C program that runs on my own CPU to decrypt a command and plan a path across an arena.

**Tools:** Verilog HDL · Embedded C · Intel Quartus Prime Lite 20.1.1 · ModelSim · RISC-V GCC · Intel Cyclone IV E (EP4CE22F17C6)

## Tasks

| Task | What I built |
|---|---|
| 1B | Single-cycle RISC-V CPU |
| 2A | SPI master |
| 2B | 5-stage pipelined RV32I CPU |
| 3A | Path planner with PRESENT-80 decryption (C) |
| 3B | Path planner running on my pipelined CPU |

---

## Task 1B: Single-Cycle RISC-V CPU

A processor in which every instruction is fetched, decoded and executed within one clock cycle. It is the starting point for the pipelined design in Task 2B.

The design is split into two parts:

- **Controller:** a main decoder reads the opcode and sets the control signals, and an ALU decoder picks the ALU operation
- **Datapath:** program counter logic, register file, immediate extender, ALU and the multiplexers that route data between them

Instruction and data memories are separate, so an instruction can be fetched and data accessed in the same cycle.

**Instructions:** `add` `sub` `slt` `or` `and` `addi` `slti` `ori` `andi` `lw` `sw` `beq` `jal` `jalr` `lui` `auipc`

## Task 2A: SPI Master

SPI (Serial Peripheral Interface) is a synchronous serial protocol used to connect a controller to sensors, ADCs, displays and memory chips. This module is the master side: it generates the clock and chip select, sends a word on MOSI and receives one on MISO at the same time.

- A `start` pulse captures the data and begins a transfer, and `busy` stays high until it ends
- The serial clock is divided down from the 50 MHz system clock to 1 MHz
- MOSI changes on the falling edge and MISO is sampled on the rising edge (SPI Mode 0), MSB first
- Word length is a parameter (default 8 bits)

## Task 2B: 5-Stage Pipelined RISC-V CPU

The single-cycle design reorganised into five stages, so that several instructions are in progress at once and the clock no longer has to cover a whole instruction.

```mermaid
flowchart LR
    F[Fetch] --> D[Decode] --> E[Execute] --> M[Memory] --> W[Writeback]
    M -. forward .-> E
    W -. forward .-> E
```

Pipelining creates hazards, which the hazard unit handles:

- **Data hazards:** a result still in the Memory or Writeback stage is forwarded to Execute
- **Load-use hazards:** the pipeline stalls for one cycle while the data is read
- **Control hazards:** branches and jumps resolve in Execute, and the wrong-path instructions are flushed

It runs the RV32I register, immediate, load, store, branch, jump and upper-immediate instructions. To save FPGA logic, the ALU shares one adder/subtractor and one barrel shifter across its operations.

## Task 3A: Path Planner with Decryption

A C program that guides a bot around an arena of 36 nodes joined by weighted lines. Its command can arrive encrypted.

1. Decrypts the 64-bit command with **PRESENT-80**, a lightweight block cipher designed for small hardware
2. Reads the done flag, a message of up to 5 characters, the next pick-up node and the drop node
3. Finds the shortest path, using the layout of the arena instead of a general graph search
4. Writes the message, path and next inputs to memory-mapped addresses

The same source builds on a PC, for testing, and for the RISC-V CPU. It is written to fit a very small memory, with no lookup tables in data memory and no helper function calls.

## Task 3B: Path Planner on My CPU

This task joins the hardware and software: the Task 3A program is compiled for `rv32i` and executed by the Task 2B processor in simulation. The testbench writes the command into data memory, and the CPU decrypts it, plans the path and writes the answer back.

The CPU needed a few changes to run a full program:

- Data memory grown to 512 bytes and instruction memory to 4 KB
- Reset now clears every pipeline register, so the CPU restarts cleanly for the next move while keeping data memory

---

## How to Run

**Hardware tasks (1B, 2A, 2B, 3B)**

1. Open the task's `.qpf` file in Quartus Prime.
2. Run **Processing → Start → Start Analysis & Synthesis**.
3. Run **Tools → Run Simulation Tool → RTL Simulation**.

**Path planner on a PC**

```bash
gcc Path_Planner_Dec.c -o planner
./planner 7 E3399C2AAF0E5CA0 1    # encrypted command
./planner 35 7 0                  # plain move: node 35 to node 7
```

**Build the program for the CPU** (needs `riscv64-unknown-elf-gcc` and picolibc)

```bash
bash generatehex.sh Path_Planner_Dec.c
```

## Acknowledgements

Completed as part of Logic Quest. Starter templates, testbenches and build scripts were provided by the competition.
