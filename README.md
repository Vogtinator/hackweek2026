SUSE Hackweek 2026 3D Game on RPi Pico 2
----

My hackweek project this year was to figure out if and how much 3D graphics
can be done on a Pi Pico 2 (RP3520), without external help. This is the resulting game.

<img width="400" alt="20261204_175036_c" src="https://github.com/user-attachments/assets/dafbbf73-a78d-48cb-9586-41de0ce4a0ce" />

<img width="400" alt="20261204_175045c" src="https://github.com/user-attachments/assets/38710e09-098a-41fb-9190-b5e6703282fc" />

<img width="400" alt="20261204_175027" src="https://github.com/user-attachments/assets/34341c0b-f4d0-440a-b3c2-2babd29f4cb7" />

It generates a 640x480x60 VGA signal with 64 colors, only needing a few resistors
on top of the Pico 2 board and a VGA connector. 

Due to time constraints and the focus to just get something working, the code is a mess :D

Design
---

At first I tried to get video generation working, using an existing VGA library.

I tried https://www.breatharian.eu/hw/picovga/index_en.html first, but the monitor did not like the signal. After a lot of trial and error, I gave https://vanhunteradams.com/Pico/VGA/VGA.html a try (which has separate H- and VSYNC) and it started working immediately.

With video output working, I ported nGL over. The internal color format was RGB565, which needed to be changed to 8-bit XBGR5111.

The internal SRAM of the Pico 2 has a capacity of 520K, which won't fit two full 640x480 framebuffers + Z-buffer.
To save space, it renders at a resolution of 320x240 and the vga-pio library was modified to perform pixel doubling (in rgb.pio) and scanline doubling (using DMA for each row + an interrupt to set the next row).

The vga-pio library was also modified to output 2 bits per color (64 total) instead of just 1 (8 colors). To be able to use continuous GPIOs and pins, the assignment was changed from upstream.

How to build
---

`cmake -DPICO_BOARD=pico2_w -G Ninja && cmake`

then flash with `picotool load -ufvx build/pico_nGL.uf2`.

You can also build it against SDL3 for local debugging:

`cmake -DBUILD_NATIVE=ON -GNinja && ninja`

Asset regeneration is not hooked up in CMakeLists.txt, so after changes you need to run it manually, e.g.:

```
python3 nGL/tools/obj2ngl.py geeko/geeko2.obj geeko.h
python3 nGL/tools/tex2ngl.py geeko/hackweek.png hackweek.h
```

The .obj files are straight from the blender export, without normals, with triangulation.

How to run
---

The pinout is as follows:

Pin 19 -> HSYNC
Pin 20 -> VSYNC
Pin 21 -> ~600 Ohm resistor -> R
Pin 22 -> ~300 Ohm resistor -> R
Pin 23 -> GND (pins 5 and 10, ideally also the RGB GNDs on pin 6+7+8)
Pin 24 -> ~600 Ohm resistor -> G
Pin 25 -> ~300 Ohm resistor -> G
Pin 26 -> ~600 Ohm resistor -> B
Pin 27 -> ~300 Ohm resistor -> B

Some DuPont cables and a breadboard work just fine:

<img width="300" alt="20261203_184202" src="https://github.com/user-attachments/assets/11c9ad29-4e93-4f96-9d0a-e7e3fb9f587f" />

The resistor values don't matter too much, anything between 300 and 1.2k should be ok, just influences the brightness.

Controls are through the serial port, use e.g. `picocom -b 115200 /dev/ttyACM0`


Credits
---

The 3D model of the geeko was done by hand by @marv7000.
The hackweek "Geeky McFly" logo is from hackweek.opensuse.org.

nGL: https://github.com/Vogtinator/nGL
vga-pio: https://vanhunteradams.com/Pico/VGA/VGA.html
