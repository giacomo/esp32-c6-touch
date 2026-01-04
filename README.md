# SmartRadio for ESP32-C6 Touch LCD

## Overview
SmartRadio is a voice-controlled radio and AI assistant demo for the ESP32-C6 Touch LCD platform. It features:
- Touchscreen UI (LVGL)
- Voice recording and AI chat (OpenAI Whisper, ChatGPT, TTS)
- Internet radio playback
- Local MP3/PCM playback (TODO)
- WiFi configuration and status

## Features
- Record voice and transcribe using OpenAI Whisper
- Chat with ChatGPT or Claude (configurable)
- Text-to-speech (TTS) with direct PCM playback
- Internet radio streaming (playlist)
- Responsive UI with chat bubbles and status

## Getting Started

### Hardware Requirements
- ESP32-C6 Touch LCD board (with ES7210/ES8311 audio)
- MicroSD/TF-Card (FAT32)
- Speaker and microphone connected
- WiFi network

### Software Requirements
- Arduino IDE (ESP32 board support)
- Required libraries: LVGL, ArduinoJson, HTTPClient, SD, WiFi, etc.

### Setup
1. **Flash the firmware** to your ESP32-C6 board using PlatformIO or Arduino IDE.
2. **Prepare the TF-Card:**
   - Format as FAT32 if needed.
   - Copy the file `playlist.json` to the root of the TF-Card. This file contains the radio station list.
3. **Insert the TF-Card** into the board.
4. **Power on the device** and connect to WiFi (follow on-screen instructions).

### Usage
- Tap the microphone button to start/stop recording.
- Speak your request (e.g., "Play radio", "Was läuft auf Bayern 3?", "Wie wird das Wetter?").
- The system will transcribe, answer, and play the response via TTS.
- Use the UI to switch between AI services or radio stations.

## WiFi AP Mode (Access Point)

If no WiFi credentials are configured or your network is unavailable, SmartRadio will automatically start in **Access Point (AP) mode**. In this mode:

- The device creates its own WiFi network (e.g., `SmartRadio-Setup`).
- Connect to this network with your phone or computer.
- Open a browser and go to `192.168.4.1` to access the WiFi setup portal.
- Enter your WiFi credentials to connect the device to your home network.
- API keys for OpenAI/Claude can be here configured.
- After setup, the device will reboot and connect to the configured WiFi.

This makes initial setup and reconfiguration easy, even without a serial connection.

## File Structure
- `SmartRadio.ino` - Main application
- `ai_service.h` - AI pipeline (Whisper, ChatGPT, TTS)
- `audio.h` - Audio playback/recording
- `ui_aibot.h` - Chat UI
- `playlist.json` - Radio station list (copy to TF-Card!)
- `config.h`, `storage.h`, etc. - Configuration and helpers

## Notes
- **playlist.json is required** on the TF-Card for radio functionality.
- API keys for OpenAI/Claude must be configured (see UI or `storage.h`).
- For best results, use a high-quality SD card and stable WiFi.

## TODO

- [] Add umlaut fonts to the chat list (for proper German/European character display)
- [] Add more languages (multilingual UI and AI support)
- [] Add MP3 music player (local file playback)
- [] Save time to RTC (real-time clock integration)
- [] Add a mini game app (fun/bonus feature)


## Resources
- Waveshares - Libraries https://www.waveshare.com/wiki/ESP32-C6-Touch-LCD-1.83#2._Install_Libraries

## License
MIT License

---

For questions or contributions, open an issue or pull request.
