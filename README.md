# Firmware Learning Journey 🚀

A hands-on repository focused on embedded firmware and system software engineering.

This repository documents my progression from low-level C and Linux system programming to ARM Cortex-M bare-metal development, DMA-based UART reception and packet handling, and a RAM-based NAND/Mini-FTL simulator.

## Learning focus

- **Core C and memory:** bitwise operations, pointer arithmetic, memory alignment, and struct padding.
- **Linux system programming:** file descriptors, system calls, process management, signals, and IPC.
- **Concurrency:** POSIX threads, mutexes, condition variables, and Producer-Consumer patterns.
- **Embedded data structures:** ring buffers and callback-based interfaces.
- **STM32 bare-metal development:** direct register access and physical hardware verification.
- **Storage firmware concepts:** NAND Page Program/Erase, L2P mapping, out-of-place updates, valid-page migration, and garbage collection (software simulation).

## Development environment

- Language: C11
- Host OS: Ubuntu Linux and Windows
- Target: ST NUCLEO-F401RE (Arm Cortex-M4)
- Toolchains: `gcc`, `arm-none-eabi-gcc`, STM32CubeIDE
- Debugging/flashing: GDB, OpenOCD, ST-Link

## Repository structure

```text
Firmware-Learning/
|-- 01-c-language/
|   |-- bitwise-operations/
|   `-- memory-management/
|-- 02-linux/
|   |-- file-io/
|   |-- process-management/
|   |-- 03-thread/
|   `-- mini-shell/
|-- 03-stm32/
|   |-- 01-uart-driver/          # Register-level UART driver simulation
|   |-- 02-gpio-baremetal/      # PA5 LED blink / GPIO output milestone
|   |-- 03-gpio-button-polling/ # PC13 polling, toggle and debounce milestone
|   |-- 04-exti-interrupt/      # PC13 EXTI13 / IRQ40 interrupt milestone
|   |-- 05-systick-nonblocking-debounce/ # EXTI + 1 ms SysTick debounce
|   |-- 06-uart-interrupt-ring-buffer/   # USART2 RX interrupt + FIFO buffering
|   |-- 07-uart-command-parser/          # Line commands + overflow recovery
|   |-- 08-tim2-hardware-timer/          # TIM2 update interrupt milestone
|   |-- 09-tim2-pwm/                    # TIM2_CH1 / PA5 AF1, 1 kHz, 50% duty
|   |-- 10-spi-baremetal/               # SPI1 hardware loopback verified
|   |-- 11-i2c-baremetal/               # AT24C256 EEPROM hardware verified
|   |-- 12-uart-rx-dma/                # USART2 RX DMA core features
|   `-- 13-uart-dma-idle-packet/       # IDLE parser + software fault recovery
|-- 04-data-structure/
|   `-- ring-buffer/
|-- 05-leetcode/
|   `-- bit/
|-- 06-notes/
`-- 07-nand-flash-simulator/        # NAND + Mini-FTL v1 Completed
```

## Current progress

### Completed

- [x] C bitwise operations and register masking
- [x] C memory alignment, struct padding, and dynamic memory exercises
- [x] Linux file I/O system calls
- [x] Linux process creation, signals, and pipe IPC
- [x] POSIX threads, synchronization, and Producer-Consumer pattern
- [x] Pure C ring buffer with callback interfaces
- [x] STM32 register-level UART driver simulation
- [x] STM32F401RE bare-metal GPIO output / LED blink (hardware validated)
- [x] STM32F401RE button polling / LED toggle / debounce (hardware validated)
- [x] STM32F401RE EXTI button interrupt / LED state toggle (hardware validated)
- [x] STM32F401RE SysTick non-blocking button debounce (hardware validated)
- [x] STM32F401RE USART2 RX interrupt / ring buffer / LED commands (hardware validated)
- [x] STM32F401RE UART command parser / command overflow recovery (hardware validated)
- [x] STM32F401RE TIM2 hardware timer / update interrupt (hardware validated)
- [x] STM32F401RE TIM2_CH1 hardware PWM / PA5 AF1, 1 kHz, 50% duty (hardware validated)
- [x] [SPI1 Master Mode 0 loopback](03-stm32/10-spi-baremetal/) (hardware validated): D11/MOSI to D12/MISO jumper; debugger-observed RX matched TX for 0xA5 and 0x3C. The calculated SCK frequency was not measured.
- [x] [I2C1 AT24C256 EEPROM](03-stm32/11-i2c-baremetal/) (hardware validated): page write, ACK polling, repeated-START sequential read, and byte verification of 0x11/0x22/0x33/0x44 at address 0x2400. Power-cycle retention and broader transfer cases were not verified.

### Project 12 — UART RX DMA (Core Features Completed)

- [12-uart-rx-dma](03-stm32/12-uart-rx-dma/): USART2 RX via DMA1 Stream5 Channel 4, 128-byte circular buffer, NDTR-based consumer, HT/TC/TE counters, and USART ORE/NE/FE diagnostics.
- Scope: core RX DMA and diagnostics; no IDLE packet framing, guaranteed DMA buffer-overwrite detection, or automatic fault recovery. The hardware test results documented in the project README are from earlier development.

### Project 13 — UART DMA IDLE Packet (Advanced Features)

- [13-uart-dma-idle-packet](03-stm32/13-uart-dma-idle-packet/): extends Project 12 with USART IDLE notifications, a CR/LF-terminated parser (up to 32 content bytes), overlong-packet discard, and fault-triggered receive-session restart.
- Previous on-board STM32CubeIDE Debug observations covered packet reception (including fragmented input), overlong-packet handling, and recovery after a **debugger-injected software fault**. Restart was followed by successful parsing of a new PING packet; a partial pre-fault packet was discarded.
- Limits: physical USART/DMA fault injection and exhaustive sustained-load tests were **not** performed. The DMA transfer-complete/NDTR-based producer and overflow estimate is best-effort, not guaranteed lossless; recovery discards in-flight data, the DMA-disable wait has no timeout, and USART TX / command responses are not implemented. The independently archived CubeIDE project has not been freshly imported or rebuilt.

### NAND Flash Simulator — Mini-FTL v1 (Completed)

- [07-nand-flash-simulator](07-nand-flash-simulator/): RAM-based NAND Read/Program/Block Erase, 1-to-0 programming checks, L2P mapping, out-of-place updates, FREE/VALID/INVALID page states, circular allocation, valid-page migration, and manual garbage collection.
- **Previously recorded project test result: 14 passed, 0 failed** following an Ubuntu/GCC clean build. This README update does **not** represent a new test run.
- Limits: RAM-only nonpersistent storage/metadata; GC is called explicitly rather than automatically on a full device; first-eligible-block victim policy; no Wear Leveling, Bad Block Management, ECC, power-loss recovery, or full physical NAND constraints.

### Planned

- [ ] USART TX (interrupt- or DMA-driven transmission) and command-response protocol
- [ ] FreeRTOS / RTOS task integration
- [ ] SPI / I2C sensor interfacing beyond the verified SPI loopback and EEPROM milestone

## Engineering principles

- **Direct understanding:** learn peripheral behavior at register level before adding abstractions.
- **Decoupling:** separate low-level drivers from application logic using clear interfaces and callbacks.
- **Memory safety:** use explicit ownership and avoid unnecessary copies.
- **Clean builds:** keep generated artifacts out of version control and make projects reproducible.
