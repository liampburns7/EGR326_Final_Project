# STM32F446RE Bare-Metal Template

Target:
- STM32F446RE
- NUCLEO-F446RE
- Cortex-M4F

Toolchain:
- arm-none-eabi-gcc
- CMake
- Ninja
- VS Code
- ST-LINK debugging support

Install CMake, Ninja, the GNU Arm Embedded Toolchain, and an ST-LINK debugger
extension before building or starting a debug session. The same CMake preset
and VS Code configuration work on Windows, macOS, and Linux. IntelliSense
automatically selects the host-specific mode while using `arm-none-eabi-gcc`
for the ARM target. Ensure CMake, Ninja, and the GNU Arm compiler are on
`PATH`.

Build:

    cmake --preset Debug
    cmake --build --preset Debug

Debug:

    Press F5 in VS Code.

The VS Code build task configures and builds the Debug preset in separate,
ordered steps, without relying on shell-specific command chaining.

Main device header:

    #include "stm32f446xx.h"