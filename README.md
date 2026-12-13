# bluetoothBridge

I had a speaker with Bluetooth and an audio source with only a headphone jack, so I built a small board to connect the two. You plug the source into the 3.5 mm jack, and the board streams the sound to a Bluetooth speaker.

![The assembled board](pictures/assembled.jpg)

The board has two modules on it. The black one on the left is an ESP32 dev board, which handles the Bluetooth. The purple one is a PCM1808 module, which converts the analog audio from the jack into digital audio that the ESP32 can send on. The jack sits on the right edge.

The green board is my own PCB, designed in KiCad. The project files are in `PCB/pcb/`.

![The board with the modules removed](pictures/disassembled.jpg)

Both modules plug into socket headers, so they can be pulled out and reused. With them removed you can see the rest of the board: the jack, a few capacitors, and test pads for +5 V, +3.3 V, GND and the left and right audio channels. The four holes in the corners are for mounting it in a case.

## Parts

- ESP32 dev board, 38 pins. It has to be a classic ESP32, since the S2, S3, C3 and C6 can't do Bluetooth audio.
- PCM1808 ADC module
- 3.5 mm audio jack
- The PCB in `PCB/pcb/`

## Building

The firmware is built with ESP-IDF.

1. Put your speaker's Bluetooth address into `target_addr` in `main/bluetoothBridge.c`.
2. Build and flash:
   ```sh
   idf.py set-target esp32
   idf.py build flash monitor
   ```
3. Turn on the speaker. The board connects to it by itself and starts streaming.

The speaker address is set at compile time, so changing speakers means reflashing.
