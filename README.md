# Tunuino Proteus firmware 0.1.0

USB identification milestone for an isolated, unloaded Proteus 0.7 bench board with STM32F427ZG and 8 MHz HSE. Not engine firmware. No ignition, injection, actuator control, calibration, power monitoring or flash commands. Do not connect vehicle loads. Reset pin states are not a guarantee of output safety.

This is a standalone image at 0x08000000. Installing it would replace existing firmware and any bootloader at that address. No bootloader offset or recovery mechanism is included. Confirm the MCU, board revision, complete backup and recovery path before any programming. No physical board validation yet.

The USB CDC device uses the legacy Tunuino test IDs CAFE:4001. These IDs are shared, not a production allocation. The host must validate the full reply. The only query is the 8 ASCII bytes TUNUINO? framed by a big-endian 16-bit body length and a big-endian CRC32 of the body. The 32-byte response contains status, TUNUINO, protocol 1, family 1, MCU 1, revision 0.7, firmware 0.1.0, four reserved bytes and the 12-byte STM32 UID. A connection only confirms identity.

## Build and verification

On Ubuntu with gcc-arm-none-eabi, libnewlib-arm-none-eabi, gcc, curl and Python 3, run `python3 test.py` and `bash build.sh`. Dependencies are pinned in the build script. Outputs are BIN, HEX, ELF and checksums. Third-party license notices accompany the artifacts.

Hardware reference: https://github.com/Tunuino/proteus/tree/383558bf7ca1c53ad8bbd8fdc9dd3a4187013c46/export/v0.7

## Configuration reference

Use the [MTune engine settings](https://www.maxxecu.com/webhelp/settings-configuration-engine_settings.html) as the functional reference for the independent Tunuino configuration model. [MaxxECU RACE](https://www.maxxecu.com/products/race/) uses a Cortex-M3 plus auxiliary processors. No binary, memory layout, timing performance or peripheral equivalence is assumed for the Proteus Cortex-M4.

The config directory is tested separately and excluded from the USB image. The piston model uses a half-open cycle interval to avoid duplicate events at zero and the end of the cycle. Twelve cylinders is the current Tunuino editor limit. Rotary geometry remains unverified. These checks cover configuration consistency only. Nothing here drives the engine or changes ECU memory.
