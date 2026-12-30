# NORRSKEN – a game for the Atari ST

UFOs are stealing the northern lights ("norrsken" in Swedish). You are a moose with a jetpack. Save them!

![The moose fights the mothership under the northern lights](docs/screenshot.png)

**[Watch the full playthrough on YouTube](https://www.youtube.com/watch?v=HzTqmTQHU6M)**

**[Play it in your browser](https://passiee.github.io/norrsken/)** – same game code, on computers and phones

## Running
- `dist/NORRSKEN.ST` – 720 kB floppy image that starts the game automatically (emulator, Gotek or real floppy)
- `dist/NORRSKEN.PRG` – the program itself, start it from the desktop

In Hatari: `hatari --joy1 keys dist/NORRSKEN.ST` (needs a TOS image; EmuTOS is free).
Requires an ST/STE with at least 512 kB and a colour monitor.

## Controls
Joystick in port 1, or arrow keys + space. Hold fire for autofire. `P` = pause, `Esc` = back/quit.

- Shoot down a whole wave and it drops a **cinnamon bun** (better weapon) or, every fourth time, **coffee** (extra life).
- After seven waves the mothership arrives. Beat it on all five levels to save the northern lights.
- The high score is saved to `NORRSKEN.HI` when you quit with `Esc` from the title screen.

## Building
`apt install gcc-m68k-linux-gnu mtools python3-pil`, then `make`.

- `src/start.S` – startup, interrupts, drawing routines in 68000 assembly
- `src/game.c` – game logic, sound player, title screen
- `tools/gen.py` – all graphics, sky and music (edit here and run `make`)
- `tools/elf2prg.py` – converts ELF to an Atari PRG

`make EXTRA=-DAUTOPLAY=9901` builds a version where the autopilot plays the real game (used for the video).

### Web version
`apt install clang lld binaryen`, then `make web`. It compiles the same `src/game.c` to WebAssembly.

- `web/platform.c` – replaces `src/start.S`: drawing routines, video chip and YM2149 sound chip
- `docs/` – the web page, served by GitHub Pages. To try it locally: `python3 -m http.server -d docs`

## License
MIT, see `LICENSE`.
