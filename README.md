# Gray-Scott Reaction–Diffusion (C++ / OpenGL)

An interactive 2D Gray-Scott reaction–diffusion simulator for Windows. Both the
simulation and the drawing run in fragment shaders on the GPU. Each screen pixel
samples the chemical field directly with a cubic B-spline, so edges stay smooth
at any zoom. A side panel holds the controls.

It is a single source file with no third-party dependencies: plain Win32 for
the window and widgets, and OpenGL 3.3 core with a built-in function loader.

## Gallery

Each image shows one built-in pattern with one palette, captured from the app.

| | |
|---|---|
| ![Coral growth, Tokyo Night](docs/gallery/coral-growth_tokyo-night.jpg)<br>**Coral growth** · UI · Tokyo Night | ![Mitosis, Catppuccin](docs/gallery/mitosis_catppuccin.jpg)<br>**Mitosis** · UI · Catppuccin Mocha |
| ![Mazes, black and white](docs/gallery/mazes_black-white.jpg)<br>**Mazes** · Mono · Black & white (sharp edges) | ![Worms, Nord](docs/gallery/worms_nord.jpg)<br>**Worms** · UI · Nord |
| ![Spiral waves, Synthwave](docs/gallery/spiral-waves_synthwave.jpg)<br>**Spiral waves** · UI · Synthwave | ![U-Skate world, Mint](docs/gallery/u-skate_mint-light.jpg)<br>**U-Skate world** · Light · Mint |
| ![Negative bubbles, Inferno](docs/gallery/negative-bubbles_inferno.jpg)<br>**Negative bubbles** · Science · Inferno | ![My pattern, Neon](docs/gallery/my-pattern_neon.jpg)<br>**My pattern** · Science · Neon |
| ![Fingerprint whorls, ink and paper](docs/gallery/fingerprint-whorls_ink-paper.jpg)<br>**Wall · Fingerprint whorls** · Mono · Ink & paper (sharp edges) | ![Tree rings, Sunset](docs/gallery/tree-rings_sunset.jpg)<br>**Wall · Tree rings** · UI · Sunset |
| ![Spiral, Lavender](docs/gallery/spiral_lavender-light.jpg)<br>**Wall · Spiral** · Light · Lavender | ![Zebra stripes, Graphite](docs/gallery/zebra-stripes_graphite.jpg)<br>**Wall · Zebra stripes** · Mono · Graphite |
| ![Cheetah spots, Peach](docs/gallery/cheetah-spots_peach-light.jpg)<br>**Wall · Cheetah spots** · Light · Peach | ![Pattern map, Magma](docs/gallery/pattern-map_magma.jpg)<br>**Wall · Pattern map (feed × kill)** · Science · Magma |
| ![Cells to coral, Viridis](docs/gallery/cells-to-coral_viridis.jpg)<br>**Wall · Cells to coral (radial)** · Science · Viridis | ![Size gradient, Material Teal](docs/gallery/size-gradient_material-teal.jpg)<br>**Wall · Size gradient** · UI · Material Teal |

## Features

- **Screen-shaped grid.** The grid has the monitor's aspect ratio: full screen
  resolution, or 1/2, 1/3, 1/4, 1/6 or 1/8 of it. It wraps around at the edges
  (toroidal), and is stored in ping-pong `RG32F` textures.
- **Shader-only display.**
  - Cubic B-spline sampling (four bilinear taps)
  - Smooth colour mapping, or an anti-aliased threshold for crisp two-tone edges
  - Optional embossed relief with a movable light and specular highlight
  - Pan, zoom and optional tiling
- **34 palettes.** Each is a 256-entry ramp texture:
  - UI themes: Tokyo Night, Nord, Dracula, Catppuccin, Rosé Pine, Solarized,
    Gruvbox, One Dark, GitHub Dark, Material, Synthwave, Sunset, Sky, Emerald,
    Aurora
  - Light themes
  - Scientific maps: Viridis, Inferno, Magma and others
  - Mono: Grayscale, Graphite, Black & white, Ink & paper
  - Two-colour duotones
  - A custom two-colour ramp with colour pickers
- **Patterns.**
  - Classic Gray-Scott regimes: coral, mitosis, fingerprints, solitons, worms,
    mazes, holes, chaos, moving spots, spirals, U-skate world, negative bubbles
  - "Wall" presets in the spirit of Karl Sims' *Reaction-Diffusion Media Wall*
    at the Museum of Science, Boston: fingerprint whorls, tree rings, sunburst
    rays, spirals, zebra stripes, brain coral, cheetah spots and a feed × kill
    pattern map (see [Credits](#credits) for what this means)
- **Pattern controls.**
  - Feed, kill, size, diffusion rates, time step and steps per frame
  - Orientation: linear, concentric or random-swirl anisotropic diffusion, with
    strength and direction
  - Spatial variation: feed × kill map, radial or horizontal blend to a second
    pattern, size gradient
- **Painting.** Paint or erase chemical with the mouse.
- **Window.** Borderless full screen and a hideable mouse cursor.

## Requirements

- Windows 10 or 11
- A GPU with OpenGL 3.3 or later
- Visual Studio 2022 (or Build Tools) with the C++ desktop workload, to build

## Build

```
build.cmd            # Debug and Release
build.cmd Release    # Release only
```

Outputs `bin\Debug\GrayScott.exe` and `bin\Release\GrayScott.exe`.

## Controls

| Input | Action |
|---|---|
| Left-drag | Pan |
| Mouse wheel | Zoom about the cursor |
| Right-drag (or Ctrl + left-drag) | Paint V |
| Shift + right-drag | Erase |
| Space | Pause / resume |
| R | Reset with the selected seed |
| D | Add random drops |
| V | Reset the view |
| N / P | Next / previous pattern |
| [ / ] | Previous / next palette |
| S | Toggle sharp edges |
| I | Toggle invert |
| C | Hide / show the mouse cursor |
| H | Show / hide the control panel |
| F11 | Toggle full screen |
| Esc | Leave full screen |

## The model

Each cell holds two concentrations, U and V, updated with explicit Euler steps:

```
U' = U + dt * (Du * ∇²U + r * (-U·V² + F·(1 - U)))
V' = V + dt * (Dv * ∇²V + r * ( U·V² - (F + k)·V))
```

The Laplacian uses weights of 0.2 for edge neighbours, 0.05 for diagonals and
-1 for the centre cell. The default rates are Du = 1.0, Dv = 0.5 and dt = 1.0.

**Size.** The reaction-rate factor `r = 1 / size²` changes the pattern scale.
A slower reaction relative to diffusion gives larger features, which is how the
exhibit's Size slider works.

**Orientation.** Diffusion across the field direction θ is reduced by the
strength `a`, so features stretch along θ and stripes follow the field. The
reaction is slowed by `√(1 − a)` to keep the overall scale steady.

**Variations.**

- **Pattern map:** feed rises from bottom to top. Kill spans a band around the
  saddle-node curve `k = √F / 2 − F`.
- **Blends:** feed and kill cross-fade towards the pattern chosen in *Blend to*.

## Credits

**Karl Sims.** The "Wall" presets and the Size, Orientation and Variation
controls follow ideas that Karl Sims describes for his
[Reaction-Diffusion Media Wall](https://www.karlsims.com/rd-exhibit.html),
his [RD Tool](https://www.karlsims.com/rdtool-help.html) and his
[reaction-diffusion tutorial](https://www.karlsims.com/rd.html):

- a feed × kill pattern map
- a size control that changes diffusion relative to reaction
- orientation by anisotropic diffusion: random, radial or linear
- natural-pattern presets such as fingerprints, tree rings, brain coral and
  cheetah spots

This project shares no code with those works. Those pages give no settings
for the wall's presets, so every preset value here was chosen for this app.
The map warping and the colour palettes are this app's own too.

**Parameter sets.** The classic parameter sets come from the Gray-Scott
literature: Pearson (1993) and Munafo's *xmorphia* map.
