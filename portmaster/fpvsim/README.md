## Notes

An original FPV drone simulator written for handhelds (C, SDL2, OpenGL ES 3). A real 1000 Hz
rigid-body quadcopter model: Betaflight "Actual" rates, PID with airmode, motor lag, prop wash,
windmilling props in dives, ground effect and battery sag. Four maps (Outskirts, National Park,
Japan, Asylum at night), a 30-level campaign, races with best times, and free flight.

Any screen size works: the HUD and menus scale to the screen, wide screens see more to the sides.
On big screens the world can be drawn at a lower resolution (Settings → Render resolution).

Needs two analog sticks.

## Controls

| Button | Action |
|--|--|
| Left stick | Throttle (up/down), yaw (left/right) — Mode 2; Modes 1–4 in Settings |
| Right stick | Pitch (up/down), roll (left/right) |
| A | Arm / start the race / respawn after a crash |
| Y | Reset to the start (in a race: back to the last gate) |
| X | Camera: FPV / chase |
| L2 | Disarm |
| Start | Pause menu |
| Select + Start | Quit |

New to acro flying? Settings → Flight mode → Angle (self-level).

Settings and best times are kept in `fpvsim/conf/fpv/config.txt`.

## Compile

On an aarch64 Linux device or chroot with gcc and the SDL2 development headers:

```bash
gcc -O2 -std=gnu11 -o fpvsim.aarch64 src/main.c src/sim.c src/world.c src/textures.c src/maps.c src/map_*.c \
    $(sdl2-config --cflags --libs) -lm
```

OpenGL ES is loaded at run time through SDL, so the binary does not link to a GLES library.
