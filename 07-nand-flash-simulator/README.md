
# NAND Flash Simulator

## Overview

A NAND Flash simulator implemented in C for learning NAND Flash architecture, memory operations, Flash Translation Layer (FTL), and SSD firmware fundamentals.

The simulator uses memory arrays to represent NAND Flash storage. No physical NAND hardware is required.

This project implements a simplified Mini-FTL featuring logical-to-physical address mapping, out-of-place updates, physical page state management, and garbage collection with valid page migration.

## NAND Geometry

| Parameter | Value |
|---|---|
| Page Size | 256 Bytes |
| Pages per Block | 4 |
| Block Count | 2 |
| Total Pages | 8 |
| Total Physical Capacity | 2048 Bytes |
| Logical Pages | 4 |
| Total Logical Capacity | 1024 Bytes |

## Implemented Features

### NAND Flash Layer

- NAND Flash initialization (erased state: `0xFF`)
- Physical Page Number (PPN) to Block/Page conversion
- Page Read API (`nand_read`)
- Page Program API (`nand_program`)
- Block Erase API (`nand_erase`)
- Invalid PPN and NULL buffer detection
- Full-page (256-byte) read and program operations
- NAND bit transition validation (only 1-to-0 programming)
- Invalid Program rejection
- Failed Program preserves existing page data
- Block index boundary validation
- Block-level erase and data isolation

### Mini-FTL Layer

- Logical-to-Physical (L2P) Mapping Table
- Invalid PPN representation (`INVALID_PPN`)
- FTL initialization (`ftl_init`)
- FTL Write API (`ftl_write`)
- FTL Read API (`ftl_read`)
- Circular Free Page allocation (`ftl_find_free_ppn`)
- Physical Page State management (`PAGE_FREE`, `PAGE_VALID`, `PAGE_INVALID`)
- Out-of-place updates
- Invalid Page tracking
- Logical mapping updates after successful NAND programming
- Preservation of valid logical data during updates

### Garbage Collection

- GC Victim Block selection (`ftl_find_gc_victim_block`)
- Selection based on invalid pages and available migration space
- Valid Page Migration (`ftl_migrate_page`)
- Reverse lookup of LPN by PPN (`ftl_find_lpn_by_ppn`)
- L2P Mapping updates after successful migration
- Block Reclamation (`ftl_reclaim_block`)
- Garbage Collection orchestration (`ftl_gc_block`)
- Reclamation of fully invalid blocks without migration
- Mixed Block GC with valid page migration
- GC support for both physical blocks
- Reuse of erased physical pages
- Safe failure when no eligible GC Victim exists

## Garbage Collection Workflow

Garbage Collection reclaims physical blocks containing invalid pages.

1. Find an eligible Victim Block containing invalid pages.
2. Verify that other blocks have enough free pages to migrate all valid pages.
3. Migrate each valid page to a free page outside the Victim Block.
4. Update the corresponding L2P mapping and page states.
5. Erase the Victim Block after all valid pages have been migrated.
6. Mark the erased pages as `PAGE_FREE` for future writes.

If a selected block contains no valid pages, the migration step is skipped.

GC is invoked explicitly through `ftl_gc_block()` in this version.

## Testing

The simulator includes 14 functional and boundary tests.

### NAND and Initialization Tests

- FTL Initialization
- NAND Initialization
- Page Program
- Invalid Read Parameters
- Page Read (256 Bytes)
- Invalid Program & Data Preservation
- Block Erase
- Other Block Data Preservation

### FTL and Garbage Collection Tests

- FTL Out-of-place Update
- FTL No Free Page
- FTL Valid Page Migration
- FTL Mixed Block GC
- FTL Block 1 GC
- FTL GC No Victim

The tests verify NAND operations, logical data integrity, mapping updates, garbage collection behavior, erased page contents, and reuse of reclaimed pages.

Each test reports PASS or FAIL. The program also reports the total test results and returns a nonzero exit status if a test fails.

### Verified Result

**14 tests passed, 0 failed**

Clean build and test execution verified on Ubuntu using GCC.

## Build and Run

Build the simulator:

`make`

Run all tests:

`./nand_sim`

Clean the build output:

`make clean`

To perform a clean build and rerun all tests:

1. `make clean`
2. `make`
3. `./nand_sim`
4. `echo $?`

A successful test run reports 14 passed, 0 failed, with an exit status of `0`.

## Current Status

**Mini-FTL v1 — Completed**

The following core capabilities have been implemented and tested:

- NAND Page Read / Program / Erase
- NAND bit transition validation
- LPN-to-PPN mapping
- Out-of-place updates
- Physical Page State management
- Circular Free Page allocation
- Valid Page Migration
- Garbage Collection and Block Reclamation
- Reclaimed Page reuse
- Safe GC failure handling

All 14 tests pass after a clean build.

## Limitations

This project is a simplified NAND Flash and FTL simulator intended for educational purposes.

- NAND storage is simulated in RAM rather than physical hardware.
- NAND data, page states, and L2P mapping are not persistent.
- Garbage Collection must be invoked explicitly; `ftl_write()` does not automatically trigger GC when free pages are exhausted.
- The GC Victim Selection policy chooses the first eligible block rather than an optimized victim.
- Wear Leveling and Bad Block Management are not implemented.
- Power-loss recovery and persistent metadata management are not implemented.
- ECC, NAND timing, and some physical NAND programming restrictions are not modeled.
- The simulator uses a small fixed NAND geometry for learning and testing.

## Possible Future Extensions

- Automatic GC triggering
- Wear Leveling and erase count tracking
- Bad Block Management
- Persistent FTL metadata
- Power-loss recovery
- More realistic NAND hardware constraints

These extensions are outside the scope of Mini-FTL v1.