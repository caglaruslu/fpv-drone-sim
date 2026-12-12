# FPV Drone Sim

An original FPV quadcopter simulator for retro Linux handhelds (made on an R36S). Native C, SDL2 + OpenGL ES 3:
runs at the R36S screen's full 78 fps on its Mali-G31, uses about 80 MB of RAM, and works at any screen size.
The flight model is a real rigid-body quad simulation stepped at 1000 Hz, not an arcade approximation.

![gameplay](media/gameplay.gif)

## Install

- **PortMaster**: unzip `fpvsim.zip` (from Releases) into your `ports` folder (`/roms/ports` or `/roms2/ports`),
  then restart the frontend. Ports → **FPV Drone Sim**.
- **From source** on the device (aarch64, gcc and the SDL2 development files): `bash build.sh ./fpv-bin && ./fpv-bin`
  from this folder (it needs `font.bin` in the working directory).

License: MIT (see `LICENSE`). The HUD font is rendered from DejaVu Sans Mono (Bitstream Vera license).

## Controls (default: Mode 2)

| | |
|---|---|
| Left stick | throttle (up/down), yaw (left/right) |
| Right stick | pitch (up/down), roll (left/right) |
| A | arm / start the race / respawn after a crash |
| Y | reset to the start (in a race: back to the last gate) |
| X | camera: FPV / chase |
| L2 | disarm (motors off) |
| Start | pause menu (restart, spawn point, settings) |
| Select + Start | quit |

Throttle default is **Centre = hover**: the spring-centred stick holds a hover (it follows the
battery voltage as the pack sags), up is more power (finer near the centre), down goes to zero.
After arming, the motors stay at idle until you push the throttle up once. Settings has "Full range"
(centre = 50%, like a real radio; pull the stick down once after arming) and "Up only".

New to acro? Settings → Flight mode → **Angle (self-level)** first.

**Yaw turns** (Settings): *Level* (default) turns around the vertical even when the quad is tilted, so a
fast-cruising quad carves a flat turn; *Body* is real Betaflight acro (yaw around the quad's own tilted axis:
with a high camera tilt a yaw also rolls the view). Default rates: roll/pitch centre 70, max 560 deg/s, expo 50% (gentle near the centre, quick at full stick). Field of view 120 deg.
High camera tilt (Settings → Camera tilt) means flying pitched far forward: full throttle then mostly pushes you forward, not up.

## What is simulated (src/sim.c)

- Sticks → 30 Hz RC smoothing → Betaflight **"Actual" rates** (centre sensitivity, max rate, expo).
- Rate PID with feedforward and I-term relax, working in angular-acceleration units, then an
  **airmode mixer** in the thrust domain (full roll/pitch authority at zero throttle, scaling when motors
  saturate). Yaw is mixed last and may lift the collective only a little (7% of max thrust per motor), so a hard
  yaw at zero throttle no longer throws the quad upwards.
- Four motors with spin-up/spin-down lag; thrust ∝ rpm², thrust command curve `T = c^1.5` (fits bench
  data and gives a realistic idle), 5.5% idle.
- Thrust loss with airspeed through the props (zero thrust near pitch speed), quadratic body drag per
  body axis, linear rotor drag in the rotor plane.
- **Windmilling props**: with air coming up through the spinning props (dives, pull-outs, flat falls) they
  push like an autogyro rotor, even at idle, so the quad can carve and pull out of a dive at zero throttle
  (about 1.7 g at 100 km/h with the belly turned 40 deg into the airflow).
- **Prop wash** when sinking into its own wake (vortex-ring regime), fading with sideways speed.
- Ground effect, gyroscopic term, yaw from prop reaction torque + rotor acceleration.
- **Battery**: internal resistance sag (about 2.7 V at full throttle on 6S), state of charge, current.
- Collisions: five spheres (motors + centre) against the terrain (hills and slopes), water and boxes
  (including sloped roofs), with bounce, friction and tumbling; hard hits count as a crash, and so does
  landing in water.

Four drones: 5" Freestyle 6S (700 g, thrust/weight ≈ 6.8), 5" Racer 6S, 3" Cinewhoop 4S, Tiny Whoop 1S.
Numbers come from published thrust-stand data, quadrotor identification papers and CFD drag studies.

`src/test_sim.c` is a headless check of the model (hover throttle, top speed, 0–100 km/h, step
response, stick directions, terminal velocity, ground contact, ...). Run it on the console:

```bash
cd src && gcc -O2 test_sim.c sim.c -lm -o /tmp/test_sim && /tmp/test_sim
```

Typical results for the 5" Freestyle: hover at 20% throttle, 130 km/h top speed, 0–100 km/h in 1.0 s,
roll step 10–90% in 36 ms with 3% overshoot, flat-fall terminal speed 87 km/h disarmed, about 54 km/h armed at idle.

## Sound

Synthesised live from each motor's actual rpm (44.1 kHz): blade-pass frequency and harmonics for a
tri-blade prop, slightly detuned per motor, prop hiss that grows with rpm³ and wind noise with
airspeed. Because each motor is separate you hear flips, punch-outs and prop wash.

## Maps and modes

Four maps:

| Map | What is there |
|---|---|
| **Outskirts** (day) | airfield and hangar, container yard and gantry crane, a three-floor bando with a dive shaft, town towers with an 8 m canyon, bridge and river, ruined aqueduct, forest, giant oaks, 100 m radio tower |
| **National Park** (day) | lake under a 100 m cliff with sea stacks, an 85 m waterfall you can fly behind, a red-rock canyon with a 94 m timber trestle, giant redwoods, hoodoos, fire lookout ridge |
| **Japan** (day) | temple with a pagoda, torii paths, castle on a walled mound, bamboo, rice paddies, viaduct with a train, a volcano |
| **Asylum** (night) | a derelict asylum, chapel and clock tower in a dead forest; the drone's headlight lights the way, gates glow |

- **Levels**: a 30-level campaign for beginners upwards (level 1 is one huge gate; no level gate is smaller than 12 x 8 m) that runs across the maps (1–10 Outskirts, 11–17 Park, 18–24 Japan,
  25–30 Asylum). Finishing a level unlocks the next; best times are saved.
- **Free flight**: any map, spawn points in the pause menu.
- **Race**: two races per map, best times saved.

**Signal range**: fly far beyond the edge of the map and the video breaks up into static (and hiss);
keep going and the signal is lost and you are put back.

Gate types (`src/world.h`): frame on posts, floating hoop, flat pad to dive down through (floating when
high up), and bare openings in structures (windows, roof holes).

## Files

| | |
|---|---|
| `src/sim.c/.h` | flight physics (no SDL; reusable) |
| `src/world.c/.h` | map engine: terrain, chunks, ground paint, collision boxes, gates, prop library |
| `src/map_*.c`, `src/maps.c` | the maps (one file each) and the list of them |
| `src/textures.c/.h` | the 19 procedural 256x256 textures |
| `src/main.c` | renderer, HUD, sound, input, menus, race logic |
| `src/gl_load.h` | the OpenGL ES functions, loaded at run time through SDL (no link to a GLES library) |
| `src/video.h` | gameplay-clip recorder (`fpv-bin --video shots.txt out` → out.mp4 + out.raw sound; script format at the top of the file) |
| `src/test_sim.c`, `src/test_world.c` | headless checks of the physics and of every map |
| `build.sh` | compiles on the device (gcc + SDL2 development files) |
| `launch.sh`, `app.json`, `icon.png` | launcher for a custom R36S "Apps" menu: builds if the sources changed, then runs |
| `font.bin`, `tools/mkfont.py` | HUD font atlas and its generator |
| `portmaster/` | the PortMaster package (`fpvsim/`) and `build-portable.sh` (builds against glibc 2.27 on the console) |

Settings and best times: `$XDG_DATA_HOME/fpv/config.txt`, else `~/.local/share/fpv/config.txt`.

Debug screenshot (add `--res WxH` to draw to an offscreen screen of that size, to check other screen sizes):
`fpv-bin --shot /tmp/a.bmp 140 <scene>` with scene = `menu`, `free`, `chase`, `race0..2`, `settings`,
`help`, `pause`, `cam:x,y,z,yaw,pitch[,fov]` or `poster:x,z,h,yaw,pitch,roll,dist,az,el,fov,lead,streaks,title`
(the drone up close with wind streaks, for store art; the PortMaster cover is
`m0:poster:240,-374,60,190,30,-20,0.75,18,14,55,0.6,170,1`). It also prints the triangles, draw calls and
milliseconds of that frame. `fpv-bin --perf` looks around from a grid of points over the whole map
(1944 views at 140°) and prints the slowest ones.

## How the world is drawn (src/world.c, src/main.c)

- **Terrain**: a 257x257 height grid (8 m cells, 2 km square) in 16x16 chunks. Each chunk has a full
  version and a far version (every 4th height); skirts hide the seams. Physics, ground paint and props
  all use exactly the triangles that are drawn.
- **One vertex buffer, one texture**: every static thing of a map is in one indexed buffer; the textures
  are layers of one array texture, with the layer stored per vertex. A chunk is a handful of draw calls,
  and a far group of 4x4 chunks is one call per layer.
- **Layers per chunk**: structures (any distance), small props and cut-out textures like fences (near
  only; they sink into the ground at the edge of their range), ground paint and shadows (clipped onto
  the terrain triangles; overlapping shadows darken a pixel once), water.
- Only chunks in view are drawn, near ones first. Light is baked into vertex colours; fog hides the far edge.
- **Budget** on the R36S (frame time 12.8 ms at 78 Hz): keep the slowest view of `--perf` under 11 ms,
  which means roughly 60,000 triangles and 230 draw calls in view. Cost follows the number of vertices
  sent, even off-screen ones, so culling matters more than anything.

## Making a map

A map is one file `src/map_<name>.c` with a `MapDef` (see `src/world.h`, which documents every
call): a height function, a ground colour function, a `build()` that places things with the prop
library (`add_box`, `add_roof`, `add_cyl`, `add_fence`, `add_pine`, `decal_road`, ...), tracks
(gates) and spawn points. Add it to `src/maps.c`. Then, on the console:

```bash
gcc -O2 -o /tmp/test_world src/test_world.c src/world.c src/sim.c src/textures.c src/maps.c src/map_*.c -lm && /tmp/test_world
```

It checks that every spawn point rests, every gate opening is clear and detects a pass, and that no
spot has more collision boxes than the physics can take. Then look at it with `--shot` and measure it
with `--perf`.

Rules of thumb: things under about 8 m that need not be seen from far get `F_DETAIL`; only big ground
paint gets `far = 1`; small clutter gets neither collision nor shadow.

While it runs, the game sets the gamepad sticks' kernel "fuzz" filter to 0 (finer stick steps) and
restores it on exit.
