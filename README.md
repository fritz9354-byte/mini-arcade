# Mini Arcade

A tiny handheld for the **ESP32-C3** with a built-in **72x40 OLED** and just **one button** (the BOOT button).

- **Tap** = next
- **Hold** = select

![status](https://img.shields.io/badge/board-ESP32--C3-blue)

**Video (build, assembly and install):** https://youtu.be/6IRRasFZ4mE

## What it does

- **Arcade:** about 27 games (Flap, Dino, Snake, Pong, Breakout, Pinball, Hangman and more)
- **Morse:** lessons and a Morse-code text input
- **Buddy and Pet:** a desk buddy and a little pet to look after
- **Clock:** clock, timer and stopwatch
- **LINK:** chat and 2-player games between two devices over ESP-NOW (no router needed)
- **WLAN (optional):** time sync, weather and an AI chat (Groq). Wi-Fi name, password and API key are entered on the device or via a phone setup page and stored only on the device, never in the code.
- Menus in **English and German**

## What you need

- An ESP32-C3 board with a 72x40 OLED (the small boards with the 0.42" display)
- A USB cable
- Optional: print the case from the `Case/` folder (STL files)

## Install

1. Install the [Arduino IDE](https://www.arduino.cc/en/software) and the **esp32** board package.
2. Install the library **U8g2** (Library Manager).
3. Download the repository (green *Code* button > *Download ZIP*) and unzip it. Open `mini-arcade/mini-arcade.ino` from the unzipped folder (the sketch folder `mini-arcade` contains all `.ino` files; its name must match the main `.ino` file, so do not rename it or move files out of it).
4. Settings under *Tools*:
   - Board: **ESP32C3 Dev Module**
   - Partition Scheme: **Huge APP (3MB No OTA/1MB SPIFFS)**
5. Upload.

## Wi-Fi setup (optional)

In the menu go to *MORE > SETTINGS > WLAN*. *PHONE SETUP* opens a hotspot called `MINI-ARCADE`. Connect with your phone, open `192.168.4.1` and enter your Wi-Fi, city and (for the AI chat) a free [Groq](https://console.groq.com) API key. `FORGET WLAN` and `FORGET KEY` delete the data again.

Note: the LINK chat is not encrypted, so do not write private things there.

## Project layout

- `mini-arcade/` - the Arduino sketch (open `mini-arcade/mini-arcade.ino`)
- `mini-arcade/mini-arcade.ino` - button handling, drawing helpers, shared types
- `mini-arcade/g*.ino` - the games
- `mini-arcade/m1`...`m9` - menus, clock, buddy, pet, keyboard, LINK, Wi-Fi, languages
- `Case/` - STL files for the enclosure

## License

Copyright (c) 2026 fritz9354-byte

Licensed under [Creative Commons Attribution-NonCommercial 4.0 (CC BY-NC 4.0)](https://creativecommons.org/licenses/by-nc/4.0/). This covers the code and the STL files.

You may use, copy, change and share it for **non-commercial** purposes. You may **not** use it commercially (for example selling devices, cases or printed parts made from it). See `LICENSE`.

### Credit (required)

If you share this project or your own changes of it (code, STL files, photos of printed cases), you **must**:

1. Name the original author: **fritz9354-byte**, and link to the original: https://github.com/fritz9354-byte/mini-arcade
2. Link to the license (CC BY-NC 4.0).
3. **Say if you changed anything** (for example: "based on Mini Arcade by fritz9354-byte, modified").
4. Not suggest that the original author endorses your version.

Please keep the copyright notice at the top of `mini-arcade.ino` and in this README.
