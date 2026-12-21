# Snake

A grid-based snake game using Artnae's native runtime. Eat the orange food,
avoid the board edges and your own body, and press R to restart after a crash.

Controls: WASD or arrow keys to turn.

Build with CMake 3.22+ and a C++20 compiler:

```sh
cmake -S . -B /tmp/artnae-snake-build -DARTNAE_ROOT=/path/to/Artnae
cmake --build /tmp/artnae-snake-build --target Snake --parallel
/tmp/artnae-snake-build/Snake
```

The build copies Project beside the executable. Pass a different .art file
as the first argument to use another project. Use --smoke for a timed launch.
