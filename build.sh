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
fetch crypto B-Con/crypto-algorithms cfbde48414baacf51fc7c74f275190881f037d32
fetch tinyusb hathach/tinyusb 86ad6e56c1700e85f1c5678607a762cfe3aa2f47
fetch stm STMicroelectronics/cmsis-device-f4 5f41fb29d22773896c780052bf61e47fc924d524
fetch core ARM-software/CMSIS_5 2b7495b8535bdcb306dac29b9ded4cfb679d7e5c
usb=deps/tinyusb/src
st=deps/stm/Source/Templates
compile() {
local base=out/$1 addr=$2 size=$3
shift 3
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -Os -g -std=gnu11 -Wall -Werror=implicit-function-declaration \
 -DSTM32F427xx -DHSE_VALUE=8000000U -Isrc -I$usb -Ideps/stm/Include -Ideps/core/CMSIS/Core/Include \
 -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--defsym=IMAGE_BASE=$addr,--defsym=IMAGE_SIZE=$size -Tproteus.ld -Iboot "$@" --specs=nosys.specs \
 $st/gcc/startup_stm32f427xx.s $st/system_stm32f4xx.c src/*.c \
 $usb/tusb.c $usb/common/tusb_fifo.c $usb/device/usbd{,_control}.c \
 $usb/class/cdc/cdc_device.c $usb/portable/synopsys/dwc2/{dcd_dwc2,dwc2_common}.c -o "$base.elf"
arm-none-eabi-size "$base.elf"
arm-none-eabi-objcopy -O binary "$base.elf" "$base.bin"
}
arm-none-eabi-gcc -std=c11 -mcpu=cortex-m4 -mthumb -Wall -Wextra -Werror -c config/rev_limit.c -o /tmp/rev_limit.o
arm-none-eabi-gcc -std=c11 -mcpu=cortex-m4 -mthumb -Wall -Wextra -Werror -c config/boost_cut.c -o /tmp/boost_cut.o
arm-none-eabi-gcc -std=c11 -mcpu=cortex-m4 -mthumb -Wall -Wextra -Werror -c config/lean_cut.c -o /tmp/lean_cut.o
arm-none-eabi-gcc -std=c11 -mcpu=cortex-m4 -mthumb -Wall -Wextra -Werror -c config/egt.c -o /tmp/egt.o
arm-none-eabi-gcc -std=c11 -mcpu=cortex-m4 -mthumb -Wall -Wextra -Werror -c config/warnings.c -o /tmp/warnings.o
compile boot 0x08000000 32768 -DLOADER boot/loader.c boot/package.c
compile app 0x08008200 97792 inputs/*.c config/engine.c config/maps.c config/schedule.c boot/package.c -Inotes notes/*.c -Ideps/crypto deps/crypto/sha256.c
cc -std=c11 -Wall -Wextra -Werror -fPIC -shared boot/package.c -o package.so
python3 tools/package.py
arm-none-eabi-objcopy -I binary -O ihex --change-addresses 0x08000000 out/Proteus-F427-v07-first-install.bin out/Proteus-F427-v07-first-install.hex
cp README.md LICENSE out/
cp deps/tinyusb/LICENSE out/TinyUSB-LICENSE
cp deps/stm/LICENSE.md out/STM32-LICENSE
cp deps/core/LICENSE.txt out/CMSIS-LICENSE
(cd out && sha256sum *.bin *.hex *.elf *.firmware > SHA256SUMS)
