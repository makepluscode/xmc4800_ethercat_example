# AGENT.md

## Project Overview

This is an EtherCAT Slave implementation for the XMC4800 Relax Kit (Infineon ARM Cortex-M4 microcontroller) using the SOES (Simple Open EtherCAT Slave) library. The project demonstrates a minimal working EtherCAT slave with GPIO control (LED and button).

**Target Hardware:** XMC4800-F100x2048 microcontroller with built-in EtherCAT slave controller (ESC)
**Environment:** Designed for WSL2 on Windows with USB passthrough for debugging

## Build Commands

### Initial Setup

Install dependencies using the bootstrap script:
```bash
sudo chmod +x libs/platforms/scripts/bootstrap.sh
./libs/platforms/scripts/bootstrap.sh --gcc --jlink
```

This installs:
- `arm-none-eabi-gcc` compiler to `/opt/toolchain/`
- Segger JLink tools to `/opt/toolchain/`
- udev rules for JLink

### Building

**Command line build:**
```bash
mkdir build
cd build
cmake -DCMAKE_BUILD_TYPE=Debug ..
make
```

**VS Code build:**
Use the predefined `BuildDebug` task (Ctrl+Shift+B or Tasks: Run Build Task)

**Output files:**
- Executable: `build/bin/xmc4800_ethercat_example`
- Libraries: `build/lib/`

### Changing Toolchain Path

If not using `/opt/toolchain/`, set `ARM_TOOLCHAIN_PATH`:
```bash
cmake -DCMAKE_BUILD_TYPE=Debug -DARM_TOOLCHAIN_PATH=/path/to/gcc-arm-none-eabi ..
```

## Utility Scripts

The project includes several utility scripts for development:

### Flashing Firmware

A convenience script `flash.sh` is provided for flashing the firmware:

```bash
sudo ./flash.sh
```

This script:
- Checks that the firmware binary exists
- Creates a JLink command script
- Flashes the `.hex` file to the XMC4800
- Provides helpful error messages if flashing fails

**Manual flashing:**
```bash
/opt/toolchain/JLink_Linux_V758e_x86_64/JLinkExe
# Then in JLink console:
si SWD
speed 4000
device XMC4800-2048
connect
loadfile build/bin/xmc4800_ethercat_example.hex
r
g
exit
```

### Real-Time Logging

Use `log.sh` to view real-time logs via J-Link RTT:

```bash
./log.sh
```

This script automatically connects to the target and displays RTT output in real-time.

## Debugging

### WSL2 USB Passthrough Setup

1. Install usbipd-win on Windows (administrative rights required)
2. Attach J-Link device to WSL2:
```powershell
usbipd.exe wsl list
usbipd.exe wsl attach --busid <BUSID> -a
```

3. Ensure udev service is running in WSL2:
```bash
sudo service udev restart
sudo udevadm control --reload
```

### VS Code Debugging

Press F5 to start debugging. The launch configuration:
- Uses J-Link GDB server at `/opt/toolchain/JLink_Linux_V758e_x86_64/JLinkGDBServerCLExe`
- Loads SVD file from `libs/mtb-xmclib-cat3/CMSIS/Infineon/SVD/XMC4800.svd` for peripheral register viewing
- Runs to `main()` and performs reset on launch

Update `.vscode/launch.json` if using different toolchain paths:
- `serverpath`: Path to JLinkGDBServerCLExe
- `armToolchainPath`: Path to gcc-arm-none-eabi bin directory

## Architecture

### Project Structure

```
src/                          # Application code
├── main.c                    # Entry point, SOES main loop, GPIO callbacks
├── objectlist.c              # EtherCAT object dictionary definitions
├── utypes.h                  # Application data structures (_Objects)
├── ecat_options.h            # SOES configuration (mailbox, PDO sizes)
├── esc_hw.c/h                # Hardware abstraction layer for ESC
├── esc_hw_eep.c/h            # EEPROM emulation for ESC
├── syscalls_rtt.c            # RTT syscalls for printf redirection
└── sii_eeprom.bin            # Binary EEPROM data (embedded via objcopy)

libs/
├── SOES/                     # EtherCAT slave stack (submodule)
├── mtb-xmclib-cat3/          # Infineon XMC peripheral library (submodule)
├── platforms/                # Platform-specific startup/HAL code (submodule)
├── segger_rtt/               # Segger RTT library (minimal essential files)
└── cmakes/                   # CMake library wrappers
    ├── soes/                 # Builds SOES library
    ├── xmc4800_lib/          # Builds XMC peripheral library
    ├── segger_rtt/           # Builds RTT library
    └── cmsis_core/           # CMSIS core headers
```

### Key Files

**main.c:src/main.c**
- `main()`: Initializes RTT and calls `soes()` function
- `soes()`: Initializes EtherCAT slave configuration (`esc_cfg_t`) with hooks, configures GPIO, runs `ecat_slv()` loop
- `cb_get_inputs()`: Reads button state into `Obj.Buttons.Button1`
- `cb_set_outputs()`: Sets LED from `Obj.LEDgroup0.LED0` with comprehensive RTT logging
- `cb_state_change()`: Handles EtherCAT state transitions with RTT logging
- `RxPDO_update_override()`: Custom RX PDO handler with change logging
- `TxPDO_update_override()`: Custom TX PDO handler with change logging
- `dc_checker()`: Distributed Clock configuration
- **RTT Integration**: Comprehensive logging of EtherCAT states, PDO changes, and system status

**objectlist.c:src/objectlist.c**
- Defines the complete EtherCAT object dictionary
- Contains SDO object structures, PDO mappings, and sync manager configurations
- Follows IEC 61158 CANopen-over-EtherCAT (CoE) specification

**utypes.h:src/utypes.h**
- Defines `_Objects` struct containing all application variables
- Organized into: Identity, Inputs, Outputs, Parameters, Manufacturer-specific data, Dynamic PDO mappings
- Shared between main application and object dictionary

**ecat_options.h:src/ecat_options.h**
- Configures SOES features: `USE_FOE`, `USE_EOE` (both disabled)
- Mailbox size and buffer configuration
- Sync Manager memory mappings (SM0-SM3 addresses)
- Maximum PDO sizes

### Hardware Abstraction

**esc_hw.c/h:src/esc_hw.c**
- Low-level ESC register access via XMC's ECAT peripheral
- Uses direct memory-mapped register access (ECAT module at fixed base address)
- Implements interrupt handlers if configured

**esc_hw_eep.c/h:src/esc_hw_eep.c**
- Emulates EEPROM from embedded binary (`sii_eeprom.bin`)
- Binary is linked into firmware via `objcopy` in `src/CMakeLists.txt`
- Required for ESC configuration (vendor ID, device ID, etc.)

**syscalls_rtt.c:src/syscalls_rtt.c**
- Redirects standard C library functions (`printf`, `write`) to RTT
- Provides minimal heap implementation using `_sbrk()`
- Enables seamless printf-based logging via J-Link RTT

### CMake Build System

**Root CMakeLists.txt:CMakeLists.txt**
- Sets toolchain file: `libs/platforms/toolchain/arm-none-eabi.cmake`
- Configures `ARM_TOOLCHAIN_PATH` (default: `/opt/toolchain/gcc-arm-none-eabi-10.3-2021.10/`)
- Sets linker script: `libs/mtb-xmclib-cat3/CMSIS/Infineon/COMPONENT_XMC4800/Source/TOOLCHAIN_GCC_ARM/XMC4800x2048.ld`
- Adds library subdirectories and `src/`

**src/CMakeLists.txt:src/CMakeLists.txt**
- Embeds `sii_eeprom.bin` as object file using `CMAKE_OBJCOPY`
- Links against: `soes`, `xmc4800_lib`, `segger_rtt`, `gcc`, `c`
- Uses `--specs=nosys.specs` for bare-metal (no OS)
- Enables `-DESC_DEBUG` flag for SOES debug output via RTT
- Calls `create_hex_output()` and `print_sizes()` from `libs/platforms/toolchain/firmware.cmake`

## EtherCAT-Specific Concepts

### SOES Integration

SOES is a lightweight EtherCAT slave stack. Key integration points:

1. **Configuration struct (`esc_cfg_t`)**: Defines hooks for state changes, PDO updates, EEPROM handling
2. **Main loop**: Call `ecat_slv_init(&config)` once, then `ecat_slv()` in infinite loop
3. **PDO overrides**: Custom `RxPDO_update_override()` and `TxPDO_update_override()` functions handle process data
4. **Object dictionary**: Defined in `objectlist.c`, accessed via `_Objects Obj` global

### Process Data (PDO) Flow

**RX (Master → Slave):**
1. Master writes data to ESC shared memory (SM2)
2. `RxPDO_update_override()` reads from `ESC_SM2_sma` into `rxpdo[]` buffer
3. Data is copied to `Obj.LEDgroup0.LED0`
4. `cb_set_outputs()` applies output to GPIO

**TX (Slave → Master):**
1. `cb_get_inputs()` reads GPIO into `Obj.Buttons.Button1`
2. `TxPDO_update_override()` copies from `Obj` to `txpdo[]` buffer
3. Data is written to ESC shared memory (SM3)
4. Master reads from ESC

### Sync Managers (SM)

- **SM0/SM1**: Mailbox communication (CoE SDO transfers)
- **SM2**: Receive PDO (Master → Slave outputs)
- **SM3**: Transmit PDO (Slave → Master inputs)

Memory addresses configured in `ecat_options.h`.

## Testing the EtherCAT Connection

Requires an EtherCAT master:
- **TwinCAT** (Windows, free): Industry-standard master from Beckhoff
- **SOEM** (Open-source): Requires custom application code

When connected:
- Button press on P15_12 → Bit sent to master
- Master sets bit → LED toggles on P5_8/P5_9

## Porting to Other XMC4 Chips

To port to XMC4300 or other XMC4 series:

1. Update pin definitions in `main.c`:
```c
#define P_LED P4_1    // Adjust for your board
#define P_BTN P3_4
```

2. Change CMakeLists.txt:
- Update linker script path
- Replace `xmc4800_lib` includes/sources with target chip
- Update device in `.vscode/launch.json`

3. Verify ESC peripheral support (only certain XMC4 chips have built-in ESC)

## Dependencies and Submodules

All external libraries are git submodules in `libs/`:
- **SOES**: EtherCAT slave stack (https://github.com/OpenEtherCATsociety/SOES)
- **mtb-xmclib-cat3**: Infineon peripheral drivers
- **platforms**: Bare-metal startup code and toolchain files

**Note**: Segger RTT is included as essential source files only (not as submodule) for minimal footprint.

Update submodules:
```bash
git submodule update --init --recursive
```

## Real-Time Logging via J-Link RTT

The project includes **Segger RTT (Real-Time Transfer)** for real-time logging without UART cables.

### Viewing Logs

**Single command:**
```bash
./log.sh
```

This connects to the XMC4800 via J-Link and displays real-time logs.

**Example log output:**
```
=== XMC4800 EtherCAT Slave ===
[INIT] Firmware starting...
[INIT] GPIO configured (Button: P15.12)
[INIT] EtherCAT slave ready
[INFO] Entering main loop...

[ALIVE] 5 | State: PREOP | LED: OFF | BTN: RELEASED
[STATE] SAFEOP
[TRANSITION] PREOP -> SAFEOP
[ALIVE] 10 | State: SAFEOP | LED: OFF | BTN: RELEASED
[TRANSITION] SAFEOP -> OP
[STATE] OP - Running
[ALIVE] 15 | State: OP | LED: ON | BTN: PRESSED
[ALIVE] 20 | State: OP | LED: OFF | BTN: RELEASED
```

**Log format:**
- `[INIT]` - Initialization messages
- `[STATE]` - EtherCAT state changes
- `[TRANSITION]` - EtherCAT state transitions
- `[ALIVE]` - Heartbeat every 5 seconds with status
- `[INFO]` - General information
- `[RX]` - Master → Slave PDO data changes
- `[TX]` - Slave → Master PDO data changes

### Adding Your Own Logs

Use standard `printf()` or RTT-specific functions:

```c
#include <stdio.h>
#include "SEGGER_RTT.h"

// Method 1: printf (redirected to RTT)
printf("Hello RTT: %d\n", value);

// Method 2: Direct RTT write (faster)
SEGGER_RTT_WriteString(0, "Direct RTT message\n");
SEGGER_RTT_printf(0, "Formatted: %d\n", value);
```

### How It Works

- RTT uses J-Link's background memory access to read/write a circular buffer in RAM
- No UART pins or extra cables required
- Very low overhead (~1% CPU at high data rates)
- Works during debugging and normal operation
- Enabled by `-DESC_DEBUG` flag in `src/CMakeLists.txt`

### Troubleshooting

If logs don't appear:
1. Ensure J-Link is connected: `lsusb | grep SEGGER`
2. Check firmware was flashed: `sudo ./flash.sh`
3. Verify RTT is initialized early in `main()`
4. RTT Control Block is at `0x1FFE0000 - 0x20030000` (XMC4800 RAM range)
