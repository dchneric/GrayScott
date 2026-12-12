# Gray-Scott Reaction–Diffusion (C++ / OpenGL)

An interactive 2D Gray-Scott reaction–diffusion simulator for Windows. Both the
simulation and the drawing run in fragment shaders on the GPU. Each screen pixel
samples the chemical field directly with a cubic B-spline, so edges stay smooth
at any zoom. A side panel holds the controls.

It has no third-party dependencies: plain Win32 for the window and widgets,
and OpenGL 3.3 core with a built-in function loader. The same executable can be
exported as a Windows screensaver (`.scr`) that plays a playlist of scenes.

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
    pattern map (see [Credits](#credits) for what this means) [8, 9]
- **Pattern controls.**
  - Feed, kill, size, diffusion rates, time step and steps per frame
  - Orientation: linear, concentric or random-swirl anisotropic diffusion, with
    strength and direction
  - Spatial variation: feed × kill map, radial or horizontal blend to a second
    pattern, size gradient
- **Painting.** Paint or erase chemical with the mouse.
- **Window.** Borderless full screen and a hideable mouse cursor.
- **Saved presets.** *Save preset…* stores the current pattern and colours
  under a name. Saved presets appear as "Saved · name" in the Pattern list and
  in the screensaver dialog.
- **Screensaver export.** See [Screensaver](#screensaver).

## Requirements

- Windows 10 or 11
- A GPU with OpenGL 3.3 or later
- Visual Studio 2022 (or Build Tools) with the C++ desktop workload, to build

## Build

```
build.cmd            # Debug and Release
build.cmd Release    # Release only
```

Outputs `bin\Debug\GrayScott.exe` and `bin\Release\GrayScott.exe`. The
Common Controls v6 manifest (modern-looking buttons and sliders) is embedded
in the exe with `/MANIFEST:EMBED`, so the exe and every exported `.scr` work
on their own, with no `.manifest` file beside them.

Prebuilt binaries are on the
[Releases page](https://github.com/dchneric/GrayScott/releases).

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

## Screensaver

Click **Screensaver…** in the panel to open the playlist dialog:

1. **Pick scenes.** Choose from "Current settings", the built-in presets or
   your saved presets. Optionally pick a different palette, and set how many
   seconds the scene runs. Then click *Add to playlist*.
2. **Arrange the playlist.**
   - Reorder, remove, or change an entry's length.
   - Choose the simulation resolution (the full desktop or a fraction of it).
   - Optionally shuffle the order and fade through black between scenes.
3. **Save the `.scr`.** Choose where to write it, then click *Export .scr*.
   *Test* runs it full screen; move the mouse to stop.

The screensaver loops over the playlist, starting each scene from new random
seeds. To install it, right-click the `.scr` and choose **Install**, or select
it in Screen Saver Settings.

**How export works.** No compiler is needed. A `.scr` is an ordinary Windows
executable with a different extension. Export copies the running
`GrayScott.exe` to the chosen path, then embeds the playlist in the copy as an
`RCDATA` resource (with `UpdateResource`). The copy reads that resource when
Windows starts it:

| Argument | What it does |
|---|---|
| `/s` | Full screen across all monitors. Any key, click or mouse move exits. |
| `/p <hwnd>` | Runs the small preview in Screen Saver Settings. |
| `/c` | Shows which scenes the screensaver contains. |

Running `GrayScott.exe /s` plays the playlist last edited in the dialog.

**Where settings are kept.** Saved presets and the last playlist are UTF-8
text files in the same folder as `GrayScott.exe`: `presets.ini` and
`screensaver.ini`. Keep the exe in a folder you can write to (not
`Program Files`), or saving fails with a message. An exported `.scr` does not
need either file, because its playlist is inside it.

**Example.** [`examples/screensaver.ini`](examples/screensaver.ini) is a
scheduled playlist of the eight Media Wall-style scenes, played in order
(shuffle off) for 45–90 s each, about 8 minutes per loop. To use it, copy it
next to `GrayScott.exe`, open **Screensaver…** and click *Export .scr*. A
ready-made `GrayScott.scr` built from it is attached to the
[latest release](https://github.com/dchneric/GrayScott/releases/latest).

| # | Scene | Palette | Seconds |
|---|---|---|---|
| 1 | Wall · Fingerprint whorls | Mono · Ink & paper | 45 |
| 2 | Wall · Tree rings | UI · Sunset | 60 |
| 3 | Wall · Spiral | Light · Lavender | 60 |
| 4 | Wall · Zebra stripes | Mono · Graphite | 45 |
| 5 | Wall · Cheetah spots | Light · Peach | 45 |
| 6 | Wall · Pattern map (feed × kill) | Science · Magma | 90 |
| 7 | Wall · Cells to coral (radial) | Science · Viridis | 90 |
| 8 | Spiral waves | UI · Synthwave | 60 |

## Source layout

| Folder | Contents |
|---|---|
| `src/main.cpp` | Entry point: picks the app or the screensaver mode from the command line |
| `src/gl/` | OpenGL function loader (`GLApi`), WGL context (`GLContext`), shader programs (`Program`) |
| `src/render/` | GLSL sources (`Shaders`) and the display pass (`Renderer`) |
| `src/sim/` | GPU simulation and seeding (`Simulation`); `Engine` combines the simulation, the renderer and a random source |
| `src/core/` | Parameters (`Params`), built-in presets and palettes plus saved presets (`Library`), `Playlist`, and the text format (`SceneIO`) |
| `src/ui/` | Win32 helpers: fonts, DPI, input box, colour picker (`UiKit`) |
| `src/app/` | The interactive window (`AppWindow`), side panel (`ControlPanel`) and screensaver dialog (`ScreensaverDialog`) |
| `src/saver/` | Screensaver runtime (`Screensaver`) and `.scr` packaging (`SaverPackage`) |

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

**The model.** The Gray-Scott reaction comes from Gray and Scott [1, 2].
Pearson's numerical study [3] made it a standard example of Turing-type
pattern formation [4]. Munafo's *xmorphia* [5] maps its feed–kill parameter
space.

**Parameters and numerics.** The diffusion rates, time step, 3 × 3 Laplacian
weights and the Coral growth and Mitosis values come from Sims' tutorial [6].
The other classic presets take their names and values from Neila's WebGL
demo [7]: Fingerprints (its "Default"), Solitons, Pulsating solitons, Worms,
Mazes, Holes, Chaos, Chaos and holes, Moving spots, Spots and loops, Spiral
waves (its "Waves") and U-Skate world. Negative bubbles uses Pearson's
parameter region [3, 5].

**The "Wall" presets.** These and the Size, Orientation and Variation controls
follow ideas that Karl Sims describes for his Reaction-Diffusion Media Wall at
the Museum of Science, Boston [8], and for his RD Tool [9]:

- a feed × kill pattern map
- a size control that changes diffusion relative to reaction
- orientation by anisotropic diffusion: random, radial or linear
- natural-pattern presets such as fingerprints, tree rings, brain coral and
  cheetah spots

This project shares no code with those works. Those pages give no settings
for the wall's presets, so every Wall preset value here was chosen for this
app. So were the warping of the pattern map along the saddle-node curve and
the spiral seeding.

**Palettes.** The palettes approximate the colours of published editor themes
and colour maps [10–17]. Each is reduced to a few evenly spaced stops.

## References

1. P. Gray and S. K. Scott, "Autocatalytic reactions in the isothermal,
   continuous stirred tank reactor: Isolas and other forms of
   multistability," *Chemical Engineering Science*, vol. 38, no. 1,
   pp. 29–43, 1983.
2. P. Gray and S. K. Scott, "Autocatalytic reactions in the isothermal,
   continuous stirred tank reactor: Oscillations and instabilities in the
   system A + 2B → 3B; B → C," *Chemical Engineering Science*, vol. 39, no. 6,
   pp. 1087–1097, 1984.
3. J. E. Pearson, "Complex patterns in a simple system," *Science*, vol. 261,
   no. 5118, pp. 189–192, 1993. doi:
   [10.1126/science.261.5118.189](https://doi.org/10.1126/science.261.5118.189)
4. A. M. Turing, "The chemical basis of morphogenesis," *Philosophical
   Transactions of the Royal Society of London. Series B*, vol. 237, no. 641,
   pp. 37–72, 1952. doi:
   [10.1098/rstb.1952.0012](https://doi.org/10.1098/rstb.1952.0012)
5. R. P. Munafo, "Reaction-diffusion by the Gray-Scott model: Pearson's
   parametrization" (*xmorphia*), web resource.
   <https://mrob.com/pub/comp/xmorphia/>
6. K. Sims, "Reaction-diffusion tutorial," web resource.
   <https://www.karlsims.com/rd.html>
7. P. M. Neila, "Gray-Scott" WebGL experiment, *jsexp*, 2012. GitHub
   repository. <https://github.com/pmneila/jsexp>
8. K. Sims, *Reaction-Diffusion Media Wall*, interactive installation,
   Museum of Science, Boston, MA, 2016.
   <https://www.karlsims.com/rd-exhibit.html>
9. K. Sims, "RD Tool: Reaction-diffusion explorer tool," web application and
   help page. <https://www.karlsims.com/rdtool-help.html>
10. S. van der Walt and N. Smith, "mpl colormaps" (Viridis, Magma, Inferno),
    2015. <https://bids.github.io/colormap/>
11. Arctic Ice Studio, "Nord" colour palette. <https://www.nordtheme.com/>
12. Z. Rocha et al., "Dracula" theme. <https://draculatheme.com/>
13. Catppuccin organisation, "Catppuccin" (Mocha flavour).
    <https://catppuccin.com/>
14. Rosé Pine organisation, "Rosé Pine" theme. <https://rosepinetheme.com/>
15. E. Schoonover, "Solarized," 2011.
    <https://ethanschoonover.com/solarized/>
16. P. Pertsev, "Gruvbox" colour scheme. <https://github.com/morhetz/gruvbox>
17. Tailwind Labs, "Tailwind CSS default colour palette" (basis of the Sunset,
    Sky, Emerald, Aurora and Light palettes).
    <https://tailwindcss.com/docs/colors>
