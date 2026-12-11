<div align="center">

<picture>
  <img alt="Kobra Slicer logo" src="resources/images/KobraSlicer.png" width="15%" height="15%">
</picture>

[![GitHub Repo stars](https://img.shields.io/github/stars/A-to-PC/Kobra-Slicer)](https://github.com/A-to-PC/Kobra-Slicer/stargazers)

**Kobra Slicer** is an independent, unofficial fork of [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer), maintained by A to PC, built to add real, working upload-and-print support for the Anycubic Kobra 3 Max — over the printer's real local LAN protocol, on completely stock firmware, no Rinkhals or jailbreak required.

Everything OrcaSlicer already does — ultra-fast slicing, intelligent support generation, advanced calibration tools — stays intact. This fork adds a real, dedicated Anycubic print host and Kobra 3 Max profiles on top of it, rather than replacing anything.

<h3>

# About this fork

</h3>

</div>

Anycubic's own Kobra 3 Max ships with Anycubic Slicer Next, and stock firmware otherwise has no working path to print from a current OrcaSlicer build — this project exists to close that gap. The real story of how it got built, bug by bug, is documented day-by-day in the [Kobra 3 Max Journey](https://github.com/A-to-PC/Kobra-3-Max-Journey).

**Nothing has been taken out of OrcaSlicer.** This fork only adds: printers first, then features
on top. Every Anycubic-specific change is gated in code so it applies to Anycubic printers only,
and every other vendor's profiles, settings and behaviour are left exactly as upstream ships
them. If you run a Bambu, Prusa, Elegoo or anything else, you lose nothing by using this — you
simply gain the blended-colour tool, and the Anycubic support sits there unused.

The one honest caveat: "unchanged" is a statement about the code, not about testing. The only
hardware this project can test against is a Kobra 3 Max and a Flashforge Creator 5 Pro, so
everything else is expected to work rather than confirmed to. If something upstream behaves
differently here, that is a bug and worth [an issue](https://github.com/A-to-PC/Kobra-Slicer/issues).

> ✅ **Real-world reliability:** daily use as the maintainer's only slicer since 1 October 2026 — **zero errors. No mid-print halts, no print-head communication errors, nothing.** That includes **30+ hour prints that Anycubic Slicer Next had been failing partway through**. This is the maintainer's own experience on real Kobra 3 Max hardware, not a blanket guarantee for every setup — but it's why this is the only slicer still installed here.

> **Found a bug or got a feature request?** [Open an issue](https://github.com/A-to-PC/Kobra-Slicer/issues) — this fork is actively maintained, and feedback on the Kobra 3 Max print host is especially welcome.

# Main features

Inherited from OrcaSlicer, unchanged:

- **Advanced Calibration Tools** — temperature towers, flow rate, retraction & more.
- **Precise Wall and Seam Control** — adjustable outer wall spacing, scarf seams.
- **Sandwich Mode and Polyholes Support** — varied infill patterns, accurate hole shapes.
- **Overhang and Support Optimization** — printable overhangs, precise support placement.
- **Granular Controls and Customization** — fine-tuned speed, layer height, pressure, temperature.
- **Network Printer Support** — Klipper, PrusaLink, OctoPrint.
- **Mouse Ear Brims & Adaptive Bed Mesh**.
- **Wide Printer Compatibility** — Bambu Lab, Prusa, Creality, Voron, and more; every profile that ships with upstream OrcaSlicer is still here.

Added by this fork:

- **A real Anycubic Kobra 3 Max print host** — upload-and-print over the printer's own local MQTT protocol, built from genuine captured traffic, not guesswork.
- **Anycubic Kobra 3 Max / Kobra S1 Max / Kobra X profiles**, including real ACE Pro tray selection.
- **Blended colours** — paint a region with a colour your printer hasn't physically got, made by
  alternating layers between two of the filaments it has. Four filaments become ten colours, each
  with a range of shades. See below.
- **Finer layers where you paint them** — a toolbar tool that paints a region to print at a
  fraction of the layer height. No colour change and no second filament, so it works with a
  single filament loaded, which is where it is most useful: a single-colour print has no other
  way to smooth the top of a dome or a face. Blends can ask for the same thing per blend. See
  below.
- Multi-manufacturer support (Bambu, Elegoo, and every other vendor's profiles) is expected to keep working unchanged — every Anycubic-specific addition is gated in code to only affect Anycubic printers — but is not yet tested against real hardware beyond the Kobra 3 Max, since that's the only printer this project has to test with.

# Blended colours

Four loaded filaments give you four colours. This fork lets you paint with a fifth, sixth or
tenth: a **blend**, printed by alternating layers between two of the filaments you already have.
Black and white on alternate layers reads as grey.

Open the colour painting tool and there is a **Mix two filaments** panel under the swatches.
Click the first box and pick a filament, click the second and pick another, and the swatch
between them shows the colour you will get before you commit. Press **Mix** and it joins the row,
ready to paint with like any other colour.

**Ten colours, and many shades of each.** Ten is the count of distinct colours — four solids plus
the six pairs. Ratios from 1 to 5 a side then set the *tone* within each: 1:1 alternates every
layer, 1:3 gives one layer of the first filament to three of the second. The same pair at two
ratios are two different shades and can both exist at once. The limit on any one model is 16
painted states, so four real filaments leaves twelve blend slots.

Blends are saved in the project and travel in the 3MF, so a painted model reopens intact.

### It does not just make grey

Black and white alternated is not only a mid-tone. Printed at 0.2 mm and viewed **at a glancing
angle — around 50° — it reads as shiny brushed metal**, not as grey at all. Two things combine:
black PLA's reflectance climbs steeply toward grazing incidence, so those bands become specular
highlights rather than reading black, while the white bands stay diffusely bright. High specular
with the diffuse colour suppressed is what the eye calls metal. On top of that, the layer lines
are parallel bands of alternating reflectance — the same optical structure that makes brushed
aluminium look the way it does.

It is directional. Face-on the same surface is grey; at a glancing angle it is silver, and it
flips as you walk past. That makes it something to design for: orient a surface to be *seen*
obliquely and it reads chrome, with no metallic filament and no paint.

### Shading with ratios

Each pair is a ramp, not a single colour. Black and white at every available ratio:

| white:black | predicted |
|---|---|
| 5:1 | `#EBEBEB` |
| 4:1 | `#E7E7E7` |
| 3:1 | `#E1E1E1` |
| 2:1 | `#D5D5D5` |
| 1:1 | `#BCBCBC` |
| 1:2 | `#9C9C9C` |
| 1:3 | `#898989` |
| 1:4 | `#7C7C7C` |
| 1:5 | `#717171` |

Stacked up a vertical wall that is a gradient off two filaments, with no third colour loaded.

**Note how it is distributed, because it decides which pair to use.** The ramp is strongly
light-biased: the darkest reachable blend is `#717171`, and below that there is nothing until
solid black at `#000000`. One white layer in six still throws back a lot of light. The top of
the table is crowded too — 5:1, 4:1 and 3:1 are within ten levels of each other and hard to tell
apart. So black-and-white is the right pair for a single mid-tone and the wrong one for a smooth
gradient; pair black with a **mid-grey** instead and the ramp spreads evenly across the dark half.

### What it costs

On a multi-toolhead machine, very little — each colour has its own nozzle, so a change is a
mechanical swap rather than a purge. Measured on a 6h36m four-colour print:

| | no blend | one blended region | two blended regions |
|---|---|---|---|
| time | 6h 35m 54s | 6h 38m 54s | 6h 37m 47s |
| filament | 82.34 g | 83.45 g | 83.90 g |
| tool changes | 688 | 688 | 691 |

Two blended regions came out **faster than one**, because the second sits on the same layers in
the same two colours — one visit now serves both instead of the tool returning for a second trip.
The cost is not the blend; it is introducing a colour to a layer that was not already using it.

And on a full plate it all but disappears. Four copies of the same model, every shoe blended
grey instead of a solid colour:

| | solid colour | blended grey |
|---|---|---|
| time | 17h 24m | 17h 22m |
| filament | 221.72 g | **222.15 g** |
| tool changes | 688 | 692 |

**0.43 g — under a fifth of one percent** — and a time difference of two minutes in 17 hours,
which is well inside the error of the slicer's own estimate and should not be read as a saving.
The breakdown says where the 0.43 g went: the model is 106.45 g against 106.41 g, i.e. the same,
and the whole difference is prime tower. **Printing a region in a blended colour costs the same
as printing it solid.**

With four multi-coloured parts on the bed, every layer is already visiting every tool, so a
blended region asks for nothing new. The worst case for a blend is one blended region on an
otherwise single-colour part; the fuller the plate, the closer the cost runs to nothing.


# Known limitations

- **Blends read best on vertical walls, and separate as a surface tilts.** A vertical wall shows
  only each layer's own height, so at 0.2 mm the components are too fine to tell apart and the
  eye merges them. As the surface tilts, each layer steps outward and exposes a band of its top
  surface instead, roughly `layer height / cos(angle from vertical)` wide — 0.28 mm at 45°,
  0.40 mm at 60°, 0.77 mm at 75°. Past about 60° the individual colours start to read as bands
  rather than a blend, and on a flat top the blend is gone entirely: that face is whichever
  component printed last. Confirmed on the first test print — the near-vertical part of a boot
  read as grey while the rounded toe showed distinct layers.

  **Halving the layer height halves every one of those numbers.** At 0.1 mm a surface that
  separates at 60° holds to about 75°. Curved or organic work wants finer layers; a flat-sided
  part is fine at 0.2 mm.

- **The swatch is slightly optimistic about lightness when you halve the layers.** Observed on
  the first print: at 0.1 mm a white layer is thin enough to see the black beneath it. The
  prediction assumes opaque layers -- light bounces off and the eye averages two patches side
  by side, which is why black and white at 1:1 predicts about `#BCBCBC`. Once a layer passes
  light, some of it goes *through* into the layer below and the dark component counts for more.
  So a halved blend prints a shade darker than the preview shows. Not a fault in the result,
  which may well look better for it -- just something to allow for if you are matching a
  specific colour. Pick a ratio a step lighter than the swatch says.

- **Finer layers is the whole Z band, not the painted area.** A printed layer has one height
  for everything in it, so every part of the object at those heights prints at the finer height
  too. No layer-based slicer can do otherwise. It is worth it where the painted region is most
  of the cross section — a vase, a shade, a sign, a dome — and poor value on a small detail of a
  large part.

- **Finer layers changes two settings for you.** Supports stop using their own layer height as
  soon as a band is written, because otherwise the height changes at every support layer and the
  nozzle has to be parked and re-primed every two layers. And a 0.5 second retract-and-pause is
  inserted at each band edge so the nozzle restarts at zero pressure, skipped automatically
  wherever a tool change already does the job.

- **"Finer layers on blends" needs a support style that is not organic.** Variable layer height
  and organic tree supports cannot be used together, and the slicer refuses the plate with
  *"Variable layer height is not supported with Organic supports."*

  The catch is the style named **Default**, whose full label is *Default (Grid/Organic)* and
  which the panel usually truncates to *Default (Gri...*. It reads as Grid, but for a **tree**
  support type Orca resolves Default to **organic**, so it is caught by the same rule. Only
  these two styles are affected.

  **Tree Slim and Tree Strong both work**, as does Tree Hybrid, and so do normal non-tree
  supports. Pick the style explicitly rather than leaving it on Default and the two features
  coexist.

- **"Finer layers on blends" cannot be used with a prime tower.** A prime tower requires every
  object on a plate to share one layer height profile, so halving the layers over a blend on
  one object fails with *"The prime tower is only supported if all objects have the same
  variable layer height."* On the Creator 5 and C5 Pro this no longer arises, because the prime
  tower is now off by default on those profiles where it never did anything useful. On a
  machine that genuinely needs a tower, the two cannot be combined.

- **The blend swatch colour is predicted, not measured.** Two opaque filaments alternated are
  mixed by eye rather than by pigment, so the prediction averages in linear light — black and
  white come out near `#BCBCBC`. That is the right physics for opaque filament at normal wall
  thickness, and the wrong answer for thin or translucent walls where light passes through one
  layer into the next. Trust a printed swatch over the preview.

- **Blends are for multi-toolhead machines** — which the Kobra 3 Max with an ACE Pro is not. On
  a single-nozzle multi-material printer every colour shares one nozzle, so each alternation is
  a real filament change and a purge: the ~240 changes that cost three minutes on four toolheads
  would be hundreds of grams of waste and hours of time. The feature is available regardless and
  the Mix panel says so before you use it; the economics are yours to weigh.

- **Print-time estimates can drift noticeably from actual print time**, especially on gyroid/
  variable sparse infill and heavily cornering geometry. This is a known, already-reported
  upstream OrcaSlicer limitation ([#7576](https://github.com/OrcaSlicer/OrcaSlicer/issues/7576),
  [#15790](https://github.com/OrcaSlicer/OrcaSlicer/issues/15790)) — the estimate comes from the
  slicer's own internal time model, not the printer's real firmware motion planning/acceleration/
  buffering, and the mismatch isn't specific to this fork or to Anycubic printers. Not something
  Kobra Slicer patches independently; tracked upstream, and this fork will pick up whatever fix
  lands there.

- **Kobra Slicer's Kobra 3 Max profile runs some speeds — notably overhang speed — slower than
  Anycubic's own Slicer Next defaults.** This is deliberate, not a bug: it comes from real
  calibration against this printer, not stock values. If you're coming from Slicer Next, prints
  will take noticeably longer than you're used to on the same model. In exchange: 3 days of
  printing on the slower profile with zero creaking or cracking from the machine, versus constant
  creaking/cracking before — a real, noticeable mechanical and quality improvement, not just a
  number going up. If print speed matters more to you than that, the overhang speed settings are
  just normal process settings and can be raised back up like any other.

# Wiki

Most slicer settings and general usage are unchanged from upstream, so [OrcaSlicer's own wiki](https://www.orcaslicer.com/wiki) is still a genuinely useful reference for those. This fork doesn't have a separate wiki of its own yet.

# Download

📥 **[Download the Latest Release](https://github.com/A-to-PC/Kobra-Slicer/releases/latest)**

Windows installer, from the [releases page](https://github.com/A-to-PC/Kobra-Slicer/releases).

# How to install

## Windows

Download and run the installer from the [releases page](https://github.com/A-to-PC/Kobra-Slicer/releases/latest).

- *If you have trouble running the build, you might need to install the following runtimes:*
    <details>
    <summary>Troubleshooting</summary>

  - [MicrosoftEdgeWebView2RuntimeInstallerX64](https://go.microsoft.com/fwlink/p/?LinkId=2124703) — required for the in-app web views.
  - [vcredist2019_x64](https://aka.ms/vs/17/release/vc_redist.x64.exe) — this may already be installed if you've had Visual Studio on this machine before. Check `%VCINSTALLDIR%Redist\MSVC\v142` if unsure.
    </details>

## macOS

Download the `.dmg` from the [releases page](https://github.com/A-to-PC/Kobra-Slicer/releases/latest), open it and drag the app into Applications.

**The macOS build is not signed or notarised**, so the first launch is refused with *"cannot be opened because the developer cannot be verified"*. That is Gatekeeper objecting to an app from a developer who has not paid Apple for a certificate. It is not a sign that the download is broken or tampered with.

To open it the first time:

1. Right-click, or Control-click, the app in Applications and choose **Open**.
2. Choose **Open** again in the dialog that appears.

macOS remembers the decision, so this is once only. If the dialog offers no Open button, which happens on recent macOS versions, clear the quarantine flag in Terminal instead:

```sh
xattr -dr com.apple.quarantine /Applications/OrcaSlicer.app
```

Note the app inside the DMG is still called **OrcaSlicer**, not Kobra Slicer. That name comes from upstream's macOS packaging scripts and has not been changed yet. It is the right build, it just has the wrong name on the icon.

## Linux

Download the AppImage for your architecture, make it executable, and run it:

```sh
chmod +x KobraSlicer_Linux_x86_64_V1.2.3.AppImage
./KobraSlicer_Linux_x86_64_V1.2.3.AppImage
```

Use the `aarch64` file instead on ARM machines. If it will not start, install FUSE (`sudo apt install libfuse2` on Ubuntu), which AppImages need and recent distributions no longer ship by default.

Linux builds are produced by CI and published with each release, as x86_64 and aarch64 AppImages. macOS is built the same way when GitHub has a runner free, and added to the release when it lands, so it sometimes arrives a day late.

**Windows is the only platform this project tests against.** The Linux and macOS builds compile and nothing more is known about them — nobody here owns a Mac, and Linux has not been smoke-tested. They are published because an untested build someone can try beats no build at all. If you run either, please say so in an [issue](https://github.com/A-to-PC/Kobra-Slicer/issues) or a [discussion](https://github.com/A-to-PC/Kobra-Slicer/discussions), working or not.

## Example printer/filament/process settings

[`example-profiles/`](example-profiles/) has Jason's own real, print-tested Kobra 3 Max
settings (printer overrides, PLA filament profile, 0.2mm process profile) — not defaults,
just a known-working starting point if you'd rather start from confirmed real settings than
the stock profile.

# How to Compile

This fork's own build script: `run_slicer_build.bat`, at the repo root. General OrcaSlicer build instructions (dependencies, toolchain setup) at the [OrcaSlicer Wiki — How to build](https://www.orcaslicer.com/wiki/how_to_build) page still apply, since the underlying build system is unchanged from upstream.

# Klipper Note

If you're running Klipper, it's recommended to add the following configuration to your `printer.cfg` file.

```gcode
# Enable object exclusion
[exclude_object]

# Enable arcs support
[gcode_arcs]
resolution: 0.1
```

# Supporting this project

This fork doesn't run its own separate sponsorship — if you'd like to support the underlying engine this is built on, OrcaSlicer's own sponsors are listed on [their repository](https://github.com/OrcaSlicer/OrcaSlicer). To report an issue or contribute to Kobra Slicer specifically, use [this repository's own issues](https://github.com/A-to-PC/Kobra-Slicer/issues).

## Some Background

Open-source slicing has always been built on a tradition of collaboration and attribution. [Slic3r](https://github.com/Slic3r/Slic3r), created by Alessandro Ranellucci and the RepRap community, laid the foundation. [PrusaSlicer](https://github.com/prusa3d/PrusaSlicer) by Prusa Research built on Slic3r and acknowledged that heritage. [Bambu Studio](https://github.com/bambulab/BambuStudio) in turn forked from PrusaSlicer, and [SuperSlicer](https://github.com/supermerill/SuperSlicer) by @supermerill extended PrusaSlicer with community-driven enhancements. Each project carried the work of its predecessors forward, crediting those who came before.

[OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) began in that same spirit, drawing from BambuStudio, PrusaSlicer, and ideas inspired by CuraSlicer and SuperSlicer, and has since grown into the most widely used and actively developed open-source slicer in the 3D printing community.

Kobra Slicer continues that same tradition one step further: a fork of OrcaSlicer, built specifically to give the Anycubic Kobra 3 Max the real, direct print workflow its own stock firmware doesn't otherwise offer.

The original OrcaSlicer logo was designed by community member [Justin Levine](https://github.com/jal-co). Kobra Slicer's own logo and icon set were built for this fork specifically.

# License

- **Kobra Slicer**, like OrcaSlicer, is licensed under the GNU Affero General Public License, version 3.
- The **GNU Affero General Public License**, version 3 ensures that if you use any part of this software in any way (even behind a web server), your software must be released under the same license.
- Includes a **pressure advance calibration pattern test** adapted from Andrew Ellis' generator, which is licensed under GNU General Public License, version 3. Ellis' generator is itself adapted from a generator developed by Sineos for Marlin, which is licensed under GNU General Public License, version 3.
- The **Bambu networking plugin** is based on non-free libraries from BambuLab. It is optional and provides extended functionality for Bambu Lab printer users.
