# Endless Runner

Jump over approaching obstacles as the track accelerates. Distance is
shown in the HUD. Press R after a collision to restart.

Controls: Space or W to jump.

```sh
cmake -S . -B /tmp/artnae-runner-build -DARTNAE_ROOT=/path/to/Artnae
cmake --build /tmp/artnae-runner-build --target EndlessRunner --parallel
/tmp/artnae-runner-build/EndlessRunner
```

Requires CMake 3.22+ and a C++20 compiler. The build copies Project beside
the executable. Pass a different .art file to load another project, or
--smoke for a timed launch.
