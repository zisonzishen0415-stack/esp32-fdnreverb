# FDN Reverb - ESP32 LyraT 4.3 Audio Effect

ESP-IDF project implementing a Feedback Delay Network reverb on ESP32 LyraT 4.3 dev board.

## Build Commands

```bash
idf.py build          # Build the project
idf.py flash          # Flash to connected board
idf.py monitor        # Serial monitor
idf.py flash monitor  # Flash and monitor
idf.py menuconfig     # Configure options
```

## Requirements

- ESP-IDF v5.0+
- Set `IDF_PATH` environment variable before building

## Architecture

- **FreeRTOS tasks** pinned to specific cores:
  - `audio_task` (priority 10, core 0): I2S RX/TX
  - `process_task` (priority 8, core 1): FDN processing
  - `input_task` (priority 5, core 0): Button handling

- **Components**:
  - `audio_driver`: ES8388 codec (I2C) + I2S audio interface
  - `fdn_reverb`: FDN reverb algorithm
  - `presets`: Reverb parameter definitions (room/plate/hall)
  - `input_handler`: GPIO button + LED control

## Hardware Pins (LyraT 4.3)

| Function | GPIO |
|----------|------|
| I2S BCK  | 5    |
| I2S WS   | 25   |
| I2S DO   | 26   |
| I2S DI   | 35   |
| I2C SDA  | 18   |
| I2C SCL  | 23   |
| KEY1     | 36   |
| KEY2     | 39   |
| KEY3     | 34   |
| LED      | 22   |

## Audio Config

- Sample rate: 44.1 kHz
- Bit depth: 16-bit
- Channels: Stereo
- Buffer: 512 samples per frame

## Component Dependencies

```
main → audio_driver, fdn_reverb, presets, input_handler
fdn_reverb → presets
input_handler → presets
```