#!/usr/bin/env bash
set -euo pipefail
mkdir -p deps out
fetch() {
  if [ ! -d "deps/$1" ]; then
    mkdir -p "deps/$1.tmp"
    curl -fsSL --retry 3 "https://codeload.github.com/$2/tar.gz/$3" | tar xz --strip-components=1 -C "deps/$1.tmp"
    mv "deps/$1.tmp" "deps/$1"
  fi
}
fetch tinyusb hathach/tinyusb 86ad6e56c1700e85f1c5678607a762cfe3aa2f47
fetch stm STMicroelectronics/cmsis-device-f4 5f41fb29d22773896c780052bf61e47fc924d524
fetch core ARM-software/CMSIS_5 2b7495b8535bdcb306dac29b9ded4cfb679d7e5c
usb=deps/tinyusb/src
st=deps/stm/Source/Templates
base=out/Tunuino-Proteus-F427-v07-USB-0.1.0
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -Os -g -std=gnu11 -Wall -Werror=implicit-function-declaration \
 -DSTM32F427xx -DHSE_VALUE=8000000U -Isrc -I$usb -Ideps/stm/Include -Ideps/core/CMSIS/Core/Include \
 -ffunction-sections -fdata-sections -Wl,--gc-sections -Tproteus.ld --specs=nosys.specs \
 $st/gcc/startup_stm32f427xx.s $st/system_stm32f4xx.c src/*.c \
 $usb/tusb.c $usb/common/tusb_fifo.c $usb/device/usbd{,_control}.c \
 $usb/class/cdc/cdc_device.c $usb/portable/synopsys/dwc2/{dcd_dwc2,dwc2_common}.c -o "$base.elf"
arm-none-eabi-size "$base.elf"
arm-none-eabi-objcopy -O binary "$base.elf" "$base.bin"
arm-none-eabi-objcopy -O ihex "$base.elf" "$base.hex"
python3 - "$base.bin" <<'PY'
import sys,struct
b=open(sys.argv[1],"rb").read()
v=struct.unpack_from("<84I",b)
assert v[0]==0x20030000
for i in [1,15,83]:
    assert v[i]&1 and 0x8000000<v[i]<0x8000000+len(b) and v[i]!=v[2]
print("PASS: RAM stack, reset, SysTick and USB FS vectors")
PY
cp README.md LICENSE out/
cp deps/tinyusb/LICENSE out/TinyUSB-LICENSE
cp deps/stm/LICENSE.md out/STM32-LICENSE
cp deps/core/LICENSE.txt out/CMSIS-LICENSE
(cd out && sha256sum *.bin *.hex *.elf > SHA256SUMS)
