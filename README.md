# bluetoothBridge

**Turn any wired audio source into a Bluetooth one.** bluetoothBridge is an ESP32 that digitizes analog line-in audio with a PCM1808 ADC and streams it to a Bluetooth speaker or headphones over A2DP.

The repo contains the **ESP-IDF firmware** (`main/`) and a **KiCad carrier PCB** (`PCB/`) that holds the ESP32 dev board, the PCM1808 module and a 3.5 mm input jack.

<p align="center">
  <img src="pictures/assembled.jpg" alt="Assembled bluetoothBridge: ESP32 dev board and PCM1808 module mounted on the green carrier PCB next to the 3.5 mm jack" width="720">
</p>

---

## How it works

```mermaid
flowchart LR
    SRC["Line-in source<br/>(phone, mixer, TV…)"] -->|"analog L/R"| JACK["3.5 mm jack"]
    JACK --> ADC["PCM1808 ADC<br/>I2S slave"]
    ESP_CLK["ESP32 I2S master<br/>MCLK / BCLK / LRCK"] -->|"clocks"| ADC
    ADC -->|"24-bit samples<br/>in 32-bit slots"| CAP["Capture task<br/>32 → 16 bit"]
    CAP --> RB["Ring buffer<br/>20 kB"]
    RB --> A2DP["A2DP source<br/>data callback"]
    A2DP -->|"SBC over<br/>Bluetooth Classic"| SPK["Bluetooth speaker"]
```

1. **Clocking.** The ESP32 is the I2S **master**. It generates MCLK (256 × fs), BCLK and LRCK at **44.1 kHz** and feeds them to the PCM1808, which runs as an I2S slave.
2. **Capture.** A FreeRTOS task pinned to core 1 (`captureSamples` in `sound.c`) reads stereo 32-bit I2S frames. It keeps the top 16 bits of each sample and pushes the 16-bit PCM into a ring buffer.
3. **Streaming.** The Bluedroid A2DP source pulls audio through `a2d_data_callback`, and the Bluetooth stack encodes it to SBC. If the ring buffer is empty, the callback sends silence so the stream never stalls.
4. **Connection management.** A background task tries to connect to the configured speaker every 5 s until it succeeds. Capture starts when the A2DP audio stream starts and stops again on disconnect, so no CPU time is spent while nothing is connected.
5. **Remote control.** Once AVRCP connects, the bridge sets the speaker's absolute volume to maximum. You then control loudness from the source.
6. **Pairing.** Secure Simple Pairing is accepted automatically with "no input/no output" capability, so no PIN is needed.

## Hardware

| Part | Notes |
|---|---|
| ESP32 dev board (38-pin, 2 × 19 headers) | Classic ESP32. Bluetooth Classic/A2DP is **not** available on the S2/S3/C3/C6 variants. |
| PCM1808 ADC module | 24-bit stereo audio ADC, 3.3 V logic, 5 V analog supply |
| 3.5 mm TRRS jack | Analog left/right input |

### Pinout

| Signal | ESP32 GPIO | PCM1808 pin |
|---|---|---|
| MCLK | 0 | SCKI |
| BCLK | 26 | BCK |
| LRCK / WS | 25 | LRCK |
| DATA | 22 | DOUT |
| MD0 | 33 | MD0 (mode select) |
| MD1 | 32 | MD1 (mode select) |
| FMY | 27 | FMT (format select) |

The PCM1808 must run in **slave mode** with the **I2S** data format, which means MD0, MD1 and FMT are all low. The chip pulls these pins low internally, so the defaults are correct. The firmware has a `setup_config_pins()` stub for driving them explicitly.

### PCB

`PCB/pcb/` is a KiCad project for a carrier board. It has headers for the ESP32 dev board and the PCM1808 module, the audio jack, decoupling capacitors, test points on the I2S lines and four mounting holes. Open `pcb.kicad_pro` in KiCad to view or edit it.

<p align="center">
  <img src="pictures/disassembled.jpg" alt="Carrier PCB with the ESP32 dev board and PCM1808 module removed, showing the header sockets, power test pads and audio jack" width="720">
</p>
<p align="center"><em>The carrier board with the modules removed. Both plug into socket headers.</em></p>

---

## Building and flashing

Requires **ESP-IDF** (the project was configured with v6.0).

1. Set the speaker's Bluetooth address in `main/bluetoothBridge.c`:
   ```c
   static esp_bd_addr_t target_addr = {0xF8, 0x5C, 0x7E, 0x0E, 0xA7, 0xA8};
   ```
   You can find the address in your phone or computer's Bluetooth device details after pairing with the speaker once.
2. Build, flash and monitor:
   ```sh
   idf.py set-target esp32
   idf.py build flash monitor
   ```
3. Put the speaker in pairing mode. The bridge connects within a few seconds and logs `Connected to speaker`, then `Audio streaming started`.

`sdkconfig` is committed with Bluetooth Classic, Bluedroid, A2DP and AVRCP enabled and BLE disabled.

## Project layout

```
bluetoothBridge/
├── main/
│   ├── bluetoothBridge.c   # Bluetooth init, A2DP/AVRCP/GAP callbacks, reconnect task, app_main
│   ├── sound.c / sound.h   # I2S setup, capture task, ring buffer
│   └── CMakeLists.txt
├── PCB/pcb/                # KiCad schematic and PCB
├── pictures/               # Photos of the assembled board
├── CMakeLists.txt
└── sdkconfig
```

## Limitations and ideas

* The speaker's address is fixed at compile time.
* The output is fixed at 44.1 kHz, 16-bit stereo, which is what A2DP/SBC expects. The PCM1808's lower 8 bits are discarded.
* Latency comes from the ring buffer plus the SBC/Bluetooth buffering. It's fine for music but noticeable for video.
