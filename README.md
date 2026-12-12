# Gray-Scott Reaction–Diffusion (C++ / OpenGL)

An interactive Gray-Scott reaction–diffusion simulator for Windows. The
simulation runs on the GPU and is shown either as a flat 2D image or as a lit 3D
surface (height field, torus or sphere), with a side panel of controls.

It is a single source file with no third-party dependencies: plain Win32 for
the window and widgets, and OpenGL 3.3 core with a built-in function loader.

## Features

- GPU simulation: ping-pong `RG32F` textures, 9-point Laplacian, wrap-around
  (toroidal) edges, grid of 128², 256² or 512²
- Views: 2D image (pan, zoom, optional tiling and embossed relief), or 3D height
  field, torus and sphere with Blinn-Phong lighting and wireframe mode
- Presets: Coral growth, Mitosis, Fingerprints, Solitons, Chaos, Spiral waves,
  Holes, Negative bubbles
- Sliders: feed F, kill k, diffusion rates, time step, steps per frame, height,
  spin speed, light angle, specular, brush size
- Six colour palettes and five starting patterns
- Paint or erase chemical with the mouse in both 2D and 3D
- Borderless full screen

## Requirements

- Windows 10 or 11
- A GPU with OpenGL 3.3 or later
- Visual Studio 2022 (or Build Tools) with the C++ desktop workload, to build

## Build

```
build.cmd            # Debug and Release
build.cmd Release    # Release only
```

Outputs `bin\Debug\GrayScott3D.exe` and `bin\Release\GrayScott3D.exe`.

## Controls

| Input | Action |
|---|---|
| Left-drag | Orbit (3D) / pan (2D) |
| Mouse wheel | Zoom |
| Right-drag | Paint V |
| Shift + right-drag | Erase |
| Space | Pause / resume |
| R | Reset with the selected starting pattern |
| D | Add random drops |
| W | Toggle wireframe |
| M | Switch between 2D and 3D |
| H | Show / hide the control panel |
| F11 | Toggle full screen |
| Esc | Leave full screen |

## The model

Each cell holds two concentrations, U and V, updated with explicit Euler steps:

```
U' = U + dt * (Du * ∇²U - U·V² + F·(1 - U))
V' = V + dt * (Dv * ∇²V + U·V² - (F + k)·V)
```

The default diffusion rates are Du = 1.0 and Dv = 0.5 with dt = 1.0. The
Laplacian uses weights of 0.2 for edge neighbours, 0.05 for diagonals and -1
for the centre cell.
