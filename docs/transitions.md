# Scene transitions

Constellations provides five scene transitions, all generated on the GPU with no bundled video. Add them in OBS under
**Scene Transitions → +**.

## Tiling Transition

Every shape tiles the plane edge to edge, so when the tiles reach full size
there is no uncovered pixel anywhere on the canvas — no seams, no background
showing through.

### Transition types

| Type | What it does |
| --- | --- |
| **Cover** | Coloured tiles build up until they fill the screen, the scene swaps underneath them, then they break up again. |
| **Keyhole** | The tiles are a mask: they open as windows onto the incoming scene and grow until it has taken over. **Invert mask** flips it, so the outgoing scene is what sits inside the shrinking tiles. |
| **Wave** | A solid band of coloured tiles sweeps across the canvas, leaving the incoming scene behind it. The band thickness is set in pixels. |
| **Dissolve – Crop Shrink** | Each tile crops the outgoing scene into a shrinking shape. The image stays put and gets cut away. |
| **Dissolve – Scale Shrink** | Each tile squeezes the outgoing scene down into a shrinking shape. The image shrinks with the tile. |

Both dissolves have an **Incoming scene arrives as tiles** option: instead of
the next scene simply sitting behind the transition, it grows back in tile by
tile, with the tile colour showing in the gap between the outgoing and incoming
shapes.

### Shapes

| Shape | What it is |
| --- | --- |
| **Square** | A square lattice. |
| **Hexagon** | Pointy-top hexagons on a triangular lattice. |
| **Triangle** | Equilateral triangles, two per lattice rhombus. |
| **Diamond** | A triangle joined to its own mirror image along the base, so it points up and down. At the same tile size it is as wide as a triangle and √3 times taller than it is wide. |
| **Brick** | Rectangles twice as wide as they are tall, every other row slid half a brick along. Running bond, and no aligned columns anywhere. |
| **Octagon** | Regular octagons on a square lattice. Octagons cannot close the plane alone; what they leave at each lattice corner is a small square standing on its point, and that is a tile in its own right, so the sweep carries two tile sizes at once. |
| **Cairo Pentagon** | The Cairo tiling: pentagons with two right angles and three of 120°, four to a turn around each four-fold point. |
| **Mosaic** | Squares that quarter themselves, twice, on their own hash, mixing three tile sizes in one sweep. Large slabs and fine detail arrive together. |
| **Shatter** | The Voronoi cells of a jittered lattice — irregular, organic cells that break the canvas up like glass rather than a grid. |
| **Circle** | The one shape that cannot tile. |

Everything but `Circle` closes up perfectly with no overlap, whatever the tile
size, grid rotation or origin. Circles are the exception — no arrangement of
circles can tile a plane — so they are placed on the hexagonal lattice and grow
past their own cell, overlapping their neighbours until the last gap closes.
They reach full coverage at exactly the same moment the other shapes do.

Every tile grows by scaling about its own centre, so the area covered tracks
the square of the scale for all of them, mixed tile sizes included: `Mosaic`
and `Octagon` finish in step with the rest rather than leaving their small
tiles behind.

**Grid Rotation** turns the lattice itself, independently of the sweep
direction: 30° turns flat-top hexagons into pointy-top ones, a few degrees off
axis stops squares looking like a spreadsheet.

### Direction and origin

| Direction | Order the tiles take their turn |
| --- | --- |
| Inside Out | Nearest the origin first, working outwards |
| Outside In | Furthest from the origin first, closing in |
| Mirrored In | Two fronts start at opposite edges and meet at the origin |
| Mirrored Out | One front leaves the origin and travels both ways at once |
| Directional (angle) | A straight sweep along the chosen angle — 0° is left to right, 90° is top to bottom |

**Origin Centre X/Y** moves the point everything is measured from, and it can be
pushed outside the frame (−50% to 150%) for off-centre effects. The sweep is
always measured out to the furthest corner of the canvas as seen from wherever
the origin is, so an offset origin never cuts the transition short: the last
tile still finishes exactly as the transition ends.

### Other settings

- **Tile Size** — in pixels at your canvas resolution.
- **Tile Colour** / **Tile Colour (end of sweep)** — tiles fade between the two
  across the sweep. Set both the same for a flat colour.
- **Tile Source** — Cover and Wave only: a source shown inside the tiles in place
  of the tile colour. It is laid across the whole canvas, cropped to fit without
  distortion, and the tiles are windows onto it. Where the source is see-through
  the tile colour shows, so the scene switch stays hidden. The source only plays
  while a transition is running.
- **Grout Width** / **Grout Colour** — Cover and Wave only: a border in the grout
  colour around every tile, so the tiles read as separate pieces even when the
  screen is fully covered.
- **Colour Variation** — randomly lightens and darkens each tile so the fill is
  not perfectly flat.
- **Per-Tile Duration** — how long a single tile's own animation lasts, as a
  share of the whole transition. Low values give a sharp travelling edge; 100%
  animates every tile at once. This is not the length of the transition itself,
  which OBS sets.
- **Order Randomness** — blends the ordered sweep towards a shuffle.
- **Easing** — linear, ease in and out, or ease out. This shapes the order tiles
  launch in, not the transition clock, so the wavefront still accelerates away
  and settles while every tile grows at the same steady rate.
- **Tiles leave in reverse order** (Cover) — the effect collapses back towards
  where it started instead of the wave carrying on through.

If the transition looks choppy, the usual cause is that there are not enough
frames to animate in rather than anything in these settings: OBS's default 300 ms
at 60 fps is only 18 frames, and a tile set to 35% has about 5 of them to grow
in. Raising the transition duration in OBS buys every tile proportionally more
frames, and is the most effective single change.

## Vortex Transition

A spiral portal, generated per pixel rather than played back from a video file,
so it scales to any canvas, recolours to your palette, and takes its speed from
whatever duration OBS is set to.

It runs in three phases:

1. **Open** — a portal tears open at the centre over the outgoing scene, its rim
   ragged and lit, with rays dragged inwards towards the hole. It grows until it
   has swallowed the canvas.
2. **Hold** — a full screen spiral turns. This is where the scenes are swapped,
   under an overlay that is opaque from edge to edge, so the cut never shows.
3. **Reveal** — the incoming scene erodes back in from the centre through dark
   smoke tendrils.

The arms come from sampling noise in log-polar space: a constant angular offset
per unit of log(radius) is a logarithmic spiral, so the arms fall out of the
coordinate system rather than being warped into place afterwards.

### Settings

| Setting | What it does |
| --- | --- |
| **Spiral Arms** | How many arms. Low counts read as a few broad sweeps, high counts as fine filaments. |
| **Twist** | How tightly the arms wind in. 0 makes them straight spokes. |
| **Spin** | Turns the vortex makes over the whole transition; negative spins the other way. Driven by the transition clock rather than wall time, so it looks the same every play. |
| **Detail** | Noise frequency along the arms. |
| **Edge Roughness** | How far the opening portal's rim is torn up. 0 gives a clean circle. The tear scales with the portal, so it stays the same fraction of the rim the whole way out. |
| **Intensity** | Overall brightness of the generated light. |
| **Core Colour** | What the hot centres blow out to when the vortex flashes. |
| **Core Bleed** / **Core Blend** | How far the core colour reaches down into the arms when the vortex flashes, and how abruptly it takes over. 50% on both is the original look; turn the bleed up for a wide white-hot flash, down to keep the core colour to the brightest points. |
| **Vortex Colour** | The body of the arms. |
| **Vortex Colours** / **Colour Mix** | The body can mix up to four colours instead of one. Leave the count at 1 for a single flat colour; raise it and colours 2–4 appear alongside a **Colour Mix** setting for how they are spread — *Along the arms* drifts between them on the arms themselves, so different arms and different stretches of one arm take different colours; *Centre to edge* runs the palette out from the eye as a gradient; *Banded arms* is the same field snapped to flat bands of one colour each. |
| **Centre X/Y** | Where the portal opens. Can be pushed outside the frame (−50% to 150%); the portal is always sized to the furthest corner from wherever it sits, so an offset centre never leaves a corner of the outgoing scene showing when the scenes swap. |
| **Portal Open** / **Reveal Start** | The phase split, as a share of the transition. Reveal Start is held above Portal Open so the hold is never empty. |
| **Smoke Scale** / **Smoke Softness** | Size and edge width of the tendrils the incoming scene comes back through. |
| **Swirl the scenes into the vortex** | Off by default. Screws the outgoing scene down into the centre and unwinds the incoming one back out of it, instead of leaving both flat behind the vortex. The first and last frame are untouched either way. |

## Matte Cutout Transition

A single shape cuts the outgoing scene away to the incoming one: an iris wipe
in its plainest form, and with the bands behind its edge turned up, a stinger.
The tiling transition's Keyhole mode does something related with a whole
lattice of small shapes; this is one shape, which frees it to be one that could
never tile.

Every cutout is one field over the canvas, saying how far the front has to
travel before each pixel changes scene. A shape that grows is its own gauge —
the scale at which its outline passes the pixel — so the polygons come out as
true pixel distances square to their edges, and the bands trailing the front
are concentric copies of the shape. A sweep is the distance along the sweep with
the edge's own profile taken off it. Either way the front only has to run from
the lowest value on the canvas to the highest, which is found by sampling the
canvas edge, so an offset centre, a turn, a spin or a stretch never cuts the
transition short.

### Shapes

| Shape | What it is |
| --- | --- |
| **Circle**, **Square**, **Triangle**, **Diamond**, **Hexagon**, **Octagon** | The plain shapes, grown about the centre. |
| **Star** | Any number of points from 3 to 12, with **Star Depth** setting how far in the inner corners sit. At full depth it is the regular polygon. |
| **Heart** | A square on its point with a disc on each upper edge. |
| **Cross (X)** | Two crossed bars. Turn it 45° with **Angle** for a plus. |
| **Wave – Sine Sweep** | A wavy edge sweeping across the canvas. |
| **Wave – Curling Crest** | Waves that rise gently and fall away steeply, each with a lip hanging over its face, rolling across the canvas. |
| **Wave – Radial Ripple** | A circle whose outline ripples as it grows. |
| **Clock** | A hand sweeping round from twelve o'clock; **Segments** gives it more than one. |
| **Spiral** | Arms winding out from the centre; **Spiral Turns** sets how many times they wind between the centre and the far corner. |
| **Blinds** | Bars that open from their middles, across the canvas. |
| **Zigzag** | A sawtooth edge sweeping across. |
| **Custom Image – Shape** | Your own image's silhouette, grown like the built-in shapes. Its opaque pixels are the shape, or for an image with no transparency, its bright ones. It is traced as seen from the image's centre, so holes and overhangs are filled in — a shape with a hole grown about its centre would grow the hole too, and never close. |
| **Custom Image – Luma Wipe** | Your own image laid over the canvas, used as an order: dark areas change scene first, light ones last. |

The three waves and the zigzag have **Wave Height**, **Wavelength** and **Wave
Drift** — how many wavelengths the edge slides along over the transition, so it
rolls as it travels.

### Direction and motion

**Inside Out** grows the cutout from the centre with the incoming scene inside
it. **Outside In** closes the outgoing scene down onto the centre with the
incoming scene arriving from the edges. For the sweeps, the clock and the luma
wipe it runs the wipe backwards.

- **Angle** turns the shape; for the sweeps it is the direction of travel, 0°
  left to right and 90° top to bottom, the same convention as the tiling
  transition.
- **Spin** — turns the shape makes over the transition.
- **Aspect Stretch** — the shape's width over its height. 178% makes a circle a
  16:9 oval.
- **Centre X/Y** — where the shape grows from, −50% to 150%.
- **Easing** — linear, ease in and out, ease out, ease in, or **Overshoot**,
  which runs past and settles back.
- **Pause Length** / **Pause Size** — holds the cutout still part way through
  at a set size: the cartoon iris that stops on a circle before it closes. An
  overshoot shows best with a pause, which gives it something to settle onto.

### Edge and bands

Behind the front, in order: a **Border** in one colour, then up to four **Echo
Bands** in their own colours, then the incoming scene. **Edge Softness**
feathers every one of those edges, and **Glow** lights the front itself. Set
the border and echoes to 0 for a plain cutout.

The front is run past the field's range at both ends by the feather and the
glow, so neither leaves anything on the first or last frame.

### Presets

**Iris Out**, **Cartoon Iris**, **Star Stinger**, **Spinning Hexagon**,
**Heart Pop**, **Rolling Wave**, **Clock Wipe** and **Blinds**, each setting
the shape, motion and bands together. Editing any of them afterwards puts the
list back to Custom; the centre and the mask image are left alone.

## Text Crawl Transition

The canvas is cut into rows, and a ticker bar carrying your text slides along
each one, rows staggered. The outgoing scene is ahead of the bar and the
incoming one behind it. The text is laid out with Qt like Text Tiles, so any
installed font works.

| Setting | What it does |
| --- | --- |
| **Text** / **Uppercase** / **Font** / **Letter Spacing** | The phrase repeated along each bar. |
| **Separator** / **Word Gap** | Drawn between repeats (such as • or ★), with this much space either side as a share of the text height. |
| **Rows** / **Direction** | How many rows, and whether the bars run left to right, right to left, or alternate. |
| **Row Offset** / **Row Shift** / **Seed** | Where each row's text starts: a seeded random point, a stair-step of this share of a repeat per row (50% gives a brick pattern), or aligned. |
| **Text Drift** / **Drift Variation** | How far the text slides along its bar over the transition, as a share of the canvas width, and how much each row's pace differs so the rows slide past each other. |
| **Easing** / **Stagger** | How each bar moves, and how long the last row waits after the first. |
| **Bar Length** / **Text Size** | Each bar's length as a share of the canvas width, and the text's height as a share of the row. |
| **Bar Color** / **Text Color** / **Palette** | Or a palette's background for the bars and Color 1 for the text. |

Every row's bar starts just off the canvas and ends just past it, and the
stagger is taken out of each row's own time, so both ends are exactly one
scene.

## Text Cover Transition

Text Crawl's sibling: each row's bar is a whole line. The lines slide in until
they cover the canvas, hold while the scenes swap underneath, then slide on out
the other side, leaving the incoming scene behind them.

It has Text Crawl's settings, with **Hold** in place of **Bar Length**: how
long the lines cover the screen, as a share of the transition. Text Drift is on
by default here, so the held screen keeps moving. Stagger applies
to the slide in and the slide out separately, so every row is in place for the
whole hold.

## How the transitions are tested

CI runs every suite below on each pull request: the CPU tests directly, and the GPU checks on a software rasteriser
under Xvfb.

### Testing the shaders' own code

Each effect keeps its math — everything that is not a texture fetch — in a
`*_math.effect` file beside it, which the effect `#include`s. The CPU tests
compile those same files as C++, through `tests/hlsl.hpp`, a small shim with
just enough HLSL for them, with the effect's uniforms declared as plain globals
the test sets the way the plugin does. So the tests check the geometry the
shader actually runs rather than a copy of it, and a change to the shader is a
change to what is tested. The parts worked out on the CPU once a frame —
sweep extents, phase clocks, ramp widths — are plain C in `src/*-math.c`,
shared by the plugin, the tests and the GPU checks.

`tests/test-tiling.cpp` checks the two properties the tiling transition depends
on: that each shape covers the canvas completely at full scale (across tile
sizes, grid rotations and origins, including origins outside the frame), and
that every tile's turn falls inside the transition so nothing is left
unfinished. It also checks that tiles never overlap, that the coverage ramp is
as wide as each shape's metric needs, and that cover is opaque either side of
the scene swap.

`tests/test-vortex.cpp` checks that the vortex starts on an untouched outgoing
scene and ends on an untouched incoming one for every pixel and every setting,
that the portal is opaque edge to edge for the whole hold so the scene swap
cannot show, that the noise wrapped around the circle actually meets itself and
leaves no seam, and that the portal is always sized past the furthest corner of
the canvas. Wherever the shader settles a pixel from its radius alone and skips
the noise, the test checks that the answer is the one the noise would have
given, on every pixel. The colour path is checked the same way — a single colour
comes back exactly as it went in, a mix never invents a colour outside the two
entries it sits between, and both core sliders land on the values the look was
tuned at when left at their defaults.

`tests/test-mirrors.cpp` covers the shader math the plugin needs on the CPU as
well, so it exists in C too: the matte field, which the plugin samples along the
canvas edge to find the front's range. It holds the C copy to its shader over
every shape.

### Testing the C

`tests/test-matte.c` links `src/matte-math.c`, which holds the geometry and the
clock the plugin builds the matte cutout's uniforms from. It checks that both
ends are exact for every shape, both directions, any centre on or off the
canvas, turn, spin, stretch and band layout; that each shape is what it says —
the polygons are 1 on their own outline, a star at full depth is the polygon;
that the grown shapes scale about their centres and every field is monotone
along rays from it, which is what lets the range be found from the canvas edge
alone; that the clock starts at 0 and finishes at 1 with the pause holding; and
that image silhouettes trace sensibly, holes filled.

None of these needs OBS or a GPU:

```sh
cmake -S tests -B build_tests
cmake --build build_tests
ctest --test-dir build_tests --output-on-failure
```

### On a graphics device

The GPU checks render on a real device, so ctest runs them under the `gpu`
label. On a headless machine run them under Xvfb:

```sh
cmake -S . -B build -DENABLE_GPU_TESTS=ON
cmake --build build
xvfb-run -a ctest --test-dir build --output-on-failure -L gpu
```

`tests/gpu-check.c` renders the tiling effect over every transition type, shape
and direction. It paints the outgoing scene red, the incoming scene blue and
the tiles green, so anything else on screen — most importantly a black pixel —
means a gap or a bad sample.

`tests/matte-check.c` and `tests/vortex-check.c` render the
other two effects: both ends exact, and nothing missing in between. The matte
check also renders each shape with hard edges mid-transition and compares every
pixel's scene against `matte_field()` evaluated on the CPU, which holds the
field's C copy to the compiled shader on a real device. The vortex check holds
the hold opaque: not a pixel of either scene may show while the swap happens
underneath.

`tests/plugin-check.c` goes the furthest. It loads the built plugin into libobs
and drives every transition the way OBS does — created as a source, given two
scenes, set through its properties with every preset, and rendered through
`obs_source_video_render()` — so it runs the plugin's own code between the
settings and the shaders. A uniform the effect does not declare, a preset that
does not round trip, or a matte mask image that never arrives shows up here.
