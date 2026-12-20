# Orbit Demo

A native C++ game that loads `Project/Orbit.art`. Move the player with WASD.
The player falls onto the ground, plays a positional sound on collision, and
the beacon plays a skeletal animation.

Build from the Artnae repository root with
`cmake -S Games/OrbitDemo -B build-orbit -DARTNAE_ROOT="$PWD"`, followed by
`cmake --build build-orbit --target OrbitDemo --parallel`. Run
`./build-orbit/OrbitDemo`. The build copies the project beside the executable.
Use `--frames 120` for a finite run, and optionally pass a project path first.
