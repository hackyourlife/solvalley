Sol Valley
==========

This is a very simple tool to view the terrain of Sol Vally from
Metroid Prime 4. It implements an efficient rendering algorithm using GPU based
tessellation and dynamic LODs.


Hardware Requirements
---------------------

- Graphics card with OpenGL 3.2+
- At least around 1GB RAM for the viewer

The viewer runs at 60FPS on an AMD Radeon 780M iGPU with around 1GB RAM
consumption in total.


Build Requirements
------------------

- Linux with git, gcc and make
- glfw3
- glslang
- [bin2o](https://github.com/hackyourlife/bin2o)


Runtime Requirements
--------------------

You need the Sol Valley terrain file from Metroid Prime 4. This is the _only_
TERR file in any PAK archive of the game. If you want to search for it, the ID
is as follows: `642e0b65-ff58-44f6-a2d2-39fd3c981e80.TERR`

If the viewer finds this file in the CWD, it loads it. Otherwise you have to
provide it as the first command line argument to the viewer.


Building
--------

Just run `make` to get the compiled binary. By default, this will build a debug
version with lots of debug output and it will enable ASAN. If you want to get
minimal debug output and no ASAN, build with `make NDEBUG=1`.


Usage
-----

- Left mouse button + drag = move camera
- Arrow key up = move forward
- Arrow key down = move backward
- Hold space to move faster
- Enter = toggle wireframe
- ESC = exit the viewer
