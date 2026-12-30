# Building the firmware

The release baseline is 0.9-dev20. It is intended for a 16 MHz ATmega328P Arduino Nano. Use Arduino AVR Boards 1.8.8, the version used for the recorded qualification builds. No additional Arduino libraries are required.

1. Open `SO2RMini/SO2RMini.ino` in Arduino IDE.
2. Choose Arduino Nano, ATmega328P (Old Bootloader) for the original Nano configuration. Its fully qualified programming rate is 57600 baud.
3. In `SO2RMini/BuildConfig.h`, choose `HARDWARE_TYPE HW_MINI` (original Mini) or `HARDWARE_TYPE HW_MINIPLUS` (Mini Plus rev 2c). Keep `ENABLE_DEBUG` and `ISR_DIAGNOSTIC` at zero for release builds. Mini Plus selects its speed potentiometer and relay-driven LEDs automatically. See [Hardware](HARDWARE.md).
4. Verify/compile the sketch. Use Sketch > Export Compiled Binary to create the application HEX. Use the HEX **without** the bootloader, not the file ending in `with_bootloader.hex`. Rename the application image to identify hardware variant and firmware revision.
5. For a firmware upgrade using the HEX, use the procedure in Appendix A of the [operator manual](SO2R-Mini-User-Manual-0.9.pdf). Do not write the EEPROM image, fuses or lock bits. Verify programming and confirm version and normal operation.

Build the variants in separate working copies or restore `HW_MINI` after building the Plus. Do not distribute a Mini Plus build as an original Mini image.

Recorded dev20 compile output: Mini 25,648 bytes flash, 1,162 bytes static SRAM; Plus 26,284 bytes flash, 1,174 bytes static SRAM. The Nano IDE reported 30,720 bytes application flash and 2,048 bytes SRAM available. These figures describe the qualified toolchain, not a guarantee for other compiler versions.

## Native regression suite

From the repository root on a system with Bash and a C++11-capable GNU compiler:

```sh
bash host-tests/run.sh
bash host-tests/run-hardware.sh
```

These tests use the real firmware modules with simulated AVR interfaces. They do not replace device testing. See [host test notes](../host-tests/README.md) and [qualification results](QUALIFICATION_DEV20.md).

The newer Nano bootloader (115200 baud) uses the same application architecture but has not been independently qualified with the updater. Bootloader programming is not part of the application firmware release.
