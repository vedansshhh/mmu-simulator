# 🧠 Memory Management Unit (MMU) Simulator

[![C](https://img.shields.io/badge/C-GCC-blue.svg)](https://gcc.gnu.org/) [![Make](https://img.shields.io/badge/Build-Make-lightgrey.svg)](https://www.gnu.org/software/make/)

A C simulation of logical-to-physical address translation, implementing a TLB, page table, demand paging, and LRU page replacement — modeling how an operating system's MMU resolves memory accesses. Built for **EECS 3221 — Operating System Fundamentals**, York University, Fall 2025 (Project #2).

## 🎯 What It Does

The program reads 32-bit logical addresses, masks them down to a 16-bit virtual address space (2¹⁶ = 65,536 bytes), and translates each one to a physical address using:

1. **TLB lookup** (16 entries, FIFO replacement on eviction)
2. **Page table lookup** on a TLB miss (256 entries, 256-byte pages)
3. **Demand paging** on a page fault — the missing page is read from `BACKING_STORE.bin` into a free physical frame
4. **LRU page replacement** (Phase 2 only) when physical memory is smaller than the virtual address space and no free frame is available

For each logical address, it outputs the logical address, the translated physical address, and the signed byte value stored there — plus overall **page-fault rate** and **TLB hit rate** statistics.

### Phase 1 — No Page Replacement
Physical memory = 65,536 bytes (256 frames), matching the full virtual address space, so no eviction is ever needed.

### Phase 2 — With Page Replacement
Physical memory is reduced to 128 frames (32,768 bytes). When a page fault occurs and there's no free frame, the **least recently used** page is evicted using an LRU policy.

## 📁 Repository Structure

```
mmu-simulator/
│
├── README.md
├── Makefile              # Builds the mmu executable
├── mmu.c                 # Full MMU implementation (TLB, page table, demand paging, LRU)
├── test.sh                # Runs both phases and diffs output against the correct CSVs
├── BACKING_STORE.bin       # 65,536-byte binary backing store (unmodified, provided)
├── addresses.txt           # 1,000 test logical addresses (unmodified, provided)
├── correct256.csv          # Expected output for Phase 1 (256 frames)
└── correct128.csv          # Expected output for Phase 2 (128 frames)
```

> Compiled binaries and `.o` files are intentionally excluded from this repo (per the assignment's submission rules) — see `.gitignore`.

## 🚀 Building & Running

```bash
make mmu
```

Then run each phase manually, passing the physical memory size (in frames), the backing store, and the address file:

```bash
# Phase 1 — no page replacement (256 frames)
./mmu 256 BACKING_STORE.bin addresses.txt
# → produces output256.csv

# Phase 2 — with LRU page replacement (128 frames)
./mmu 128 BACKING_STORE.bin addresses.txt
# → produces output128.csv
```

### Verifying correctness

```bash
./test.sh
```
This rebuilds the project, runs both phases, and diffs `output256.csv` / `output128.csv` against the provided `correct256.csv` / `correct128.csv`.

## 📄 Output Format

Each output CSV has three columns per row:
```
logical_address, physical_address, signed_byte_value
```
followed by two summary rows at the end reporting the page-fault rate and TLB hit rate (as percentages, 2 decimal places).

## 🔧 Address Structure

```
31                    16 15      8 7        0
┌───────────────────────┬──────────┬──────────┐
│      (unused)          │  page #   │  offset  │
└───────────────────────┴──────────┴──────────┘
```
- 8-bit page number → indexes into the 256-entry page table
- 8-bit offset → byte offset within a 256-byte page

## 📚 Assignment Context

This project was completed for **EECS 3221: Operating System Fundamentals** at York University (Fall 2025) — Project #2: Design a Memory Management Unit (MMU), adapted from *Operating System Concepts*, 10th Edition (Silberschatz et al.).

## 👨‍💻 Author

**Vedansh Patel**
