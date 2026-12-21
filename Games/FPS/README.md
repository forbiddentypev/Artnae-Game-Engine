# FPS Explorer

A first-person target-tagging arena. Collect the orange beacons by keeping
the center marker on them. Pillars and arena boundaries block movement.
After collecting all beacons, press R to reset.

Controls: WASD to move, mouse to look, hold the center marker on a beacon to
collect it, Escape to release or recapture the mouse.

```sh
cmake -S . -B /tmp/artnae-fps-build -DARTNAE_ROOT=/path/to/Artnae
cmake --build /tmp/artnae-fps-build --target FPS --parallel
/tmp/artnae-fps-build/FPS
```

Requires CMake 3.22+ and a C++20 compiler. The build copies Project beside
the executable. Pass a different .art file to load another project, or
--smoke for a timed launch. Mouse capture requires a windowed video backend.
