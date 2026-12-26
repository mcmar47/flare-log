# Recorder button (proof of concept)

A small box for the changing table or kitchen. Hold the button, talk, let go: the note appears in the flare log like any other.
It has **not been run on a real board yet**. See "Tested so far".

**Board:** [Waveshare ESP32-S3-LCD-0.85](https://www.waveshare.com/esp32-s3-lcd-0.85.htm), about $15. Get the version without a battery
and leave it plugged in. It is small enough to be a choking hazard, so fix it down, out of the baby's reach.

## What it does

- Hold **PLUS** and talk, for up to 55 seconds. The ring turns red. Let go to save.
- **Saved** (green) means the server confirmed it has the note.
- **Kept** (amber) means it couldn't be sent. It waits in the board's memory, survives a power cut, and is sent later. Three fit.
- After 15 seconds the screen dims.
- Its key can only add notes. It can't read, change or delete anything, so a lost button doesn't expose the diary.

The microphones are always on, so that the first word isn't cut off, but only the last 0.3 seconds are held until you press.
Nothing is stored or sent without a press.

## Set up

1. **Give it a name.** In the app's `wrangler.jsonc`, set `"DEVICES": "Kitchen"`, then `npm run deploy`.
2. **Give it a key.** In the Cloudflare dashboard's Zero Trust section, create a service token under Access. Then add a policy to the
   app with the action **Service Auth** that includes that token. Make one token for each button, so you can turn one off alone.
3. **Fill in the settings.** Copy `main/config.example.h` to `main/config.h`, then add the Wi-Fi, address, name, token and time zone.
4. **Build and install** with [ESP-IDF 5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32s3/get-started/), with the board
   plugged in by USB:

       cd recorder
       idf.py build
       idf.py flash monitor

   If the board isn't found, hold BOOT while plugging it in.

## First test on a real board

1. The screen should be upright, with a dark "Hello" and then a light "Ready". If the colors look wrong, change `BGR` or `invert_color` in `board.c`.
2. Hold PLUS and talk. The dots should grow with your voice. If they stay at one dot, raise `MIC_GAIN_DB`.
3. Listen to that note on the web page. If it crackles, lower `MIC_GAIN_DB`.
4. Turn the Wi-Fi off, record a note, unplug the board, turn the Wi-Fi on and plug it back in. The note should arrive with its original time.
5. Record a full 55 seconds, then another straight after.
6. Try it from across the room, and with the baby crying.

## Good to know

- 2.4 GHz Wi-Fi only.
- A note is written to memory only if sending fails, so pulling the plug during "Sending" can lose that note.
- If the board has had no internet since it was plugged in, it doesn't know the time. A note kept in that state and then restarted
  gets the time it was sent instead.
- The Wi-Fi password, the key and any waiting notes are not encrypted on the board. If one is lost, delete its token.
- It can't tell who is talking. Notes are listed under the button's name.

## Tested so far

On a computer (`test/run.sh`): the sound handling, what counts as saved, retry timing, and storage with the power cut at every step of a save.
`test/run.sh screens` draws every screen. A computer-voiced note, packaged by this code, was sent to a live copy of the app,
transcribed and sorted. The firmware compiles.
NOT yet tested: the board itself, so the microphones, screen, lights, button, Wi-Fi and memory; and a real Cloudflare service token.
