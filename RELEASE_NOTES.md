# Kobra Slicer — Release Notes

## v1.2.3 - 11/12/2026

Blended regions slice correctly again, and a mix can use three filaments.

> ### Why 1.2.2 was withdrawn
>
> 1.2.2 was tested, printed from, and approved for release. Changes were then made to the
> code after that approval and before the release build. They had not been asked for, and
> they were not known about until the release was already public and a new model was put
> through the installed slicer.
>
> That slicer had a fault. A blended colour region could be left out of the sliced G-code
> completely. Where the blend covered only part of a layer the rest of that layer still
> printed and the fault could pass unnoticed. Where it covered a whole cross section, that
> part of the model was absent and the print had a void in it. On the test piece, two 6 mm
> sections of a 30 mm part had no toolpaths at all, stepping straight from Z 2.05 to Z 8.25
> and from Z 20.05 to Z 26.25, with filaments 2, 3 and 4 extruding nothing.
>
> The downloads were pulled the same morning it was found. If you installed 1.2.2, replace
> it with this build. Nothing approved for release will be touched again between the approval
> and the build.

### Fixed

**A blended region is no longer dropped from the slice.** When you paint with a blend, the
slicer resolves it to a real filament on each layer. The region for that real filament was
only being created if you had also painted that same filament directly somewhere else on the
model. If you had not, the blend's area was cut out of the base region and nothing was put
back in its place, so the toolpaths for it were never generated. On a model where the blend
covers the full cross section the layer came out empty and vanished from the file.

A blend now registers every filament it resolves to, so the regions exist whether or not those
colours appear anywhere else. Same test piece, same paint: 218 layers with no gap, against 101
layers and two voids before.

This was only ever visible on a model painted with a blend and nothing else. Any model that
also used the blend's component colours as flat paint had the regions created for that reason
and sliced correctly, which is why it was not caught sooner.

### Added

Not planned for this release, and not on the roadmap for a while yet. It was brought forward
and built straight after the fix, because a release that had to be pulled should come back
with more in it than the thing that was wrong with it. Consider it an apology.

**A mix can use three filaments.** The Mix panel has a third slot. Leave it empty for the
usual two filament blend and nothing changes. Fill it and you get a three way mix, with a
layer count for each of the three so you can weight it however you like, for example two
layers of one to one each of the others.

The shade slider is for two filament mixes only. With three filaments there is no single axis
to slide along, so the three layer counts replace it. A three way mix is named for its parts,
2/4/1, with the ratio appended when the layers are not even, 2/4/1 2:1:1.

Picking the same filament in two slots is refused, as it always was. To go back to two
filaments, open the third slot and choose the empty swatch at the top of the list.

### Still true from 1.2.2

Everything in the 1.2.2 notes below applies, including the two behaviour changes a layer
height band brings with it and the known limitations. Windows is the only tested platform.

## v1.2.2 - 10/12/2026 (withdrawn, see 1.2.3 above)

Finer layers where you ask for them, with or without a blend.

> ### Windows and Linux at release, macOS to follow
>
> **macOS is not in this release yet.** Both Mac architectures compiled, but the job that
> combines them into a universal build could not get a runner -- GitHub cancels a macOS job it
> cannot place rather than queueing it, twice in a row here, fifteen minutes each with no
> machine ever assigned. It is a capacity problem on their side, not a build failure. The DMG
> will be added to this same release once a runner is available; on past form that is the
> middle of the afternoon, Australian eastern time.
>
> ### Windows is the only tested platform
>
> The Windows installer was built, installed and printed from before this release went out.
> **The Linux builds are produced by CI and have never been run by anyone.** They compile; that
> is the whole of what is known about them. The same will be true of the macOS build when it
> arrives: nobody on this project owns a Mac.
>
> They are published because an untested build someone can try beats no build at all. If you
> run either, please say so in an [issue](https://github.com/A-to-PC/Kobra-Slicer/issues) or a
> [discussion](https://github.com/A-to-PC/Kobra-Slicer/discussions), working or not.

### How a blend works, start to finish

Worth stating plainly, because it is not obvious and it caught out the person who wrote it.

**Making a mix does not colour anything.** The Mix panel builds a colour and adds it to the
filament row as an extra swatch, numbered above your real filaments. On a four filament
machine your blends are 5, 6, 7 and so on. Nothing on the model changes.

**You then paint with it**, like any other filament. Until something is painted with it, a
blend is only a colour in a list.

**The printer has no such filament, so the slicer alternates layers.** White and black at 1:3
prints one white layer to every three black. From a normal distance the eye averages them.
On the Creator 5 Pro this costs almost nothing: four independent nozzles mean a tool change
is a mechanical swap with no melt zone to flush.

### Finer layers

A blend's bands are as wide as the layer height, so halving the layer height halves them and
the colour reads as a colour sooner. The same is true of plain layer lines on a curve.

**On a blend:** tick *Finer layers over its Z band* in the Mix panel. The setting belongs to
the blend, so a deliberately striped shirt can stay coarse while a hat on the same model goes
fine.

**Without a blend:** there is a new **Finer layers** tool in the toolbar. Paint the top of a
dome, a face, anywhere the layer lines show, and that part prints in thinner layers. No colour
changes, no second filament is needed, and it works with a single filament loaded — which is
the case it is most useful for, since a single-colour print has no other way to smooth a
shallow curve. It has its own paint channel, like seam and support painting, and travels in
the 3MF.

**Each painted region gets its own band.** Two boots at different heights produce two bands,
not one covering the leg between them. Regions closer together than two layers are treated as
one, because paint is rarely a solid sheet of triangles and a comb of alternating layer
heights is worse than doing nothing.

**It is the whole Z band, not the painted area.** A printed layer has one height for
everything in it, so every part of the object at those heights is halved too. There is no way
around that in any layer-based slicer. It earns its cost where the painted region is most of
the cross section — a vase, a shade, a sign, a dome — and is poor value on a small detail of a
large part.

**Half, and only half, for blends.** The Flashforge profiles set a minimum layer height of
0.08 mm, so a third of 0.2 mm is below what the machine accepts. And 0.1 divides 0.2 exactly
where 0.08 does not: at a third you get two and a half sublayers per layer and the band ends
on a partial one. The paint tool offers a third and a quarter as well, and says so when the
result falls under your printer's minimum.

### Two things it changes for you

Both happen without asking, because the alternative is worse.

**Supports stop using their own layer height** as soon as a band is written. Left independent,
the sequence inside a 0.1 band reads object, object, support at 0.2, object, object — a layer
height change at every support layer, each one a step in flow that needs the nozzle parked and
re-primed. That is a park every two layers for the height of the band. Orca already turns the
same setting off when a prime tower is enabled, for the same reason.

**A 0.5 second pause at each band edge.** A layer height change is a step in volumetric flow
and the nozzle is still pressurised for the height it is leaving, so the first extrusion at the
new height is wrong until it settles. Retracting and pausing drops the pressure to zero first.
It is skipped automatically wherever a tool change already parks the head, so blends never see
it. Adjustable under *Quality → Pause on layer height change*, with a threshold so adaptive
layer height does not pause on every layer.

### Also in this release

- **Shade slider** in place of the ratio buttons. Pick two filaments, drag one slider. It runs
  dark to light through all 19 distinct ratios, showing the predicted colour. Weights of 1 to 5
  give 19 real ratios rather than 25, because 2:2 is 1:1 and 2:4 is 1:2 and those produce
  identical G-code.

- **Three ways of being looked at**, replacing the single backlit tick. *Reflected* is an
  opaque surface in room light, where the eye averages two patches side by side. *Lit across
  layers* is an LED inside a wall: the layers are still side by side in your view, so the
  arithmetic is the same. *Lit through layers* is a flat backlit sign seen face on, where light
  passes through every layer in series and the dark filament dominates. It changes the
  predicted swatch only; the layers alternate identically either way.

- **Match a colour.** Give it a target and it searches every pair at every ratio plus the
  solids, then says how close the best one is in plain words. Judged in OKLab, because nearest
  in RGB is not nearest to the eye. **Auto-match** does the same for every filament in an
  imported project at once.

- **The prime tower is off by default on the Creator 5 and C5 Pro.** The nine C5 process
  profiles set it on, carried over from the AD5M Pro profiles they were derived from. That is
  right for the AD5M Pro, a single nozzle machine with a filament station where every colour
  change drags the previous colour through one shared melt zone. The C5 has four independent
  nozzles and nothing shared, so there is nothing to flush, and the machine purges on each head
  change by itself. Measured 1-for-1 on four plates of the same model: 16 hr 22 m with the
  tower, 14 hr 44 m without. Tick it back on in Process if you want it.

### What is planned next

These were on the list before Orca 2.5 landed, and the order has not changed. No dates, and
anything here may be dropped if it turns out not to work.

| | |
|---|---|
| Infill density painter | Paint a region to print at a different infill density, the same way layer height is painted now. |
| Fixed layer start and end at the tool change position | Every layer begins and ends where the head docks, so there is no travel to the dock at a tool change. On a print with hundreds of changes that adds up. |
| Colour-aware seam hiding | Put the seam where the colour already changes, so the start mark lands on a boundary instead of in the middle of a face. |
| Region reordering within a layer | Print regions that use the same head together, so there are fewer tool changes per layer. |
| Per-head calibration from a printed chart | Each hotend flows slightly differently. Read a printed chart and write the per-head corrections into the profile instead of dialling them in by hand. |
| Photo wrap | Map an image onto a model and generate the paint regions from it, quantised to the colours and blends actually available. |
| Mangrove tree supports | Fewer, thinner branches and a root system that anchors the trunk, rather than six thick pillars touching the model. |
| Layer time ceiling for ASA and ABS | Large flat layers that take too long cool below the bonding temperature before the nozzle returns. A maximum layer time would speed those layers up automatically. |

**Base version.** This release is built on Orca 2.4.2. The plan is to finish the features above
on that base and then merge to the 2.5.x line as a release of its own, with no new features in
it, so that any breakage is obviously the merge rather than a feature. Features first, base
change second, because debugging both at once is how you lose a week.

### Known limitations

- **Finer layers will not slice with organic supports.** Variable layer height and organic tree
  supports are mutually exclusive in Orca. Watch for the style named **Default**: its full label
  is *Default (Grid/Organic)* and the panel truncates it, so it looks like Grid, but for a tree
  support type Orca resolves it to organic. **Tree Slim, Tree Strong and Tree Hybrid all work**,
  as do normal non-tree supports.

- **Finer layers cannot be used with a prime tower.** A prime tower requires every object on a
  plate to share one layer height profile. This no longer arises on the C5, where the tower is
  now off by default.

- **The swatch is slightly optimistic about lightness when you halve the layers.** At 0.1 mm a
  white layer is thin enough to see the black beneath it, so some light passes through instead
  of bouncing off and the dark component counts for more than the prediction allows. A halved
  blend prints a shade darker than the preview shows. Not a fault in the result -- it may look
  better for it -- but worth allowing for if you are matching a specific colour. Observed on the
  first test print, not yet measured.

- **Blends read best on vertical walls.** Visible band width is the layer height divided by the
  cosine of the surface angle, so a 0.1 mm layer on a 60 degree slope still shows a 0.2 mm band.
  Orientation matters more than layer height: stand the blended face up.


## v1.2.1 — 04/12/2026

Backlit blends, and what the first test print turned up.

> ### ⚠ Windows is the only tested platform
>
> The Windows installer was built, installed and used on a real machine before this release
> went out. **The macOS and Linux builds are produced by CI and have never been run by anyone.**
> They compile; that is the entire extent of what is known about them. Nobody involved in this
> project owns a Mac, and Linux has not been smoke-tested either.
>
> They are published because an untested build someone can try beats no build at all — but go
> in expecting to be the first person to ever launch it. **If you run either one, please say so
> in an [issue](https://github.com/A-to-PC/Kobra-Slicer/issues) or a
> [discussion](https://github.com/A-to-PC/Kobra-Slicer/discussions), working or not.** That is
> the only way either platform ever stops being untested.
>
> macOS and Linux artifacts are added to this release as the builds finish, so they may appear
> an hour or two after the Windows one.

### Added

- **Backlit (lit from inside).** A checkbox in the Mix panel for a lamp, a shade, or anything
  with an LED behind it. Light passing *through* alternating layers behaves completely
  differently from light bouncing off them: the stack acts as a filter stack rather than as
  patches side by side, so the darker filament dominates and black/white 1:1 predicts near-black
  instead of near-`#BCBCBC`. Ticking the box switches the swatch to that model.

  **It changes the prediction only.** The layers alternate identically either way, so the flag
  cannot alter a slice — there is a test that checks exactly that on every layer. The setting is
  saved per blend and travels in the 3MF, so one model can carry a lit shade and a solid base.

  Needs thin or translucent walls to mean anything. Solid black passes no light at all; natural,
  amber, red and green are the useful ones.

### Found on the first test print

- **Black and white alternated is not just grey — at a glancing angle it reads as brushed
  metal.** At roughly 50° the black bands turn specular (reflectance climbs steeply toward
  grazing incidence) while the white stays diffusely bright, and the layer lines supply the
  parallel-groove structure that makes brushed aluminium look the way it does. Face-on the same
  surface is grey. It flips as you walk past, so it is something to design for rather than a
  curiosity. Documented in the README.

- **A ratio ramp is strongly light-biased.** The darkest blend reachable from black and white is
  `#717171`, with nothing between that and solid black, and the light end bunches badly. Full
  table in the README. Black-and-white is the right pair for one mid-tone and the wrong one for
  a gradient — pair black with a mid-grey for that.

### Fixed

- **The Mix panel painted raw widget ids on its colour swatches.** The two slots showed `300`
  and `301`, and the result swatch `302`. The shared swatch control paints its index as a label
  — correct for the filament swatches, where the index *is* the filament number — but the Mix
  widgets pass an index purely to stay unique, so the id landed on the button. Present in
  v1.2.0.

- **The filament picker showed the wrong numbers.** Opening a Mix slot listed the loaded
  filaments as `401`, `402`, `403`, `404` instead of 1 to 4. Worse than the above, being wrong
  information rather than obvious nonsense. Also present in v1.2.0.

### Installing

Everything here is **unsigned**. Code signing costs money per year on both Windows and macOS,
and this is free software from a one-person fork. Nothing is wrong with the download — but each
OS complains in its own way, and macOS complains misleadingly, so here is how to get past all
three.

**Windows** — SmartScreen shows *"Windows protected your PC"*. Click **More info**, then
**Run anyway**. That is the whole of it.

**macOS** — the message you may get is *"KobraSlicer is damaged and can't be opened. You should
move it to the Bin."* **It is not damaged.** That is simply what macOS says about an unsigned,
un-notarised app that arrived with a quarantine flag, and binning it is exactly the wrong move.
Either right-click the app and choose **Open** (rather than double-clicking), or clear the flag
from Terminal:

    xattr -dr com.apple.quarantine /Applications/KobraSlicer.app

If it still refuses, go to **System Settings → Privacy & Security**, scroll to the bottom, and
press **Open Anyway** next to the blocked app. The build is universal, so it runs natively on
both Apple Silicon and Intel.

**Linux** — the AppImage needs to be made executable first:

    chmod +x KobraSlicer-*.AppImage
    ./KobraSlicer-*.AppImage

On Ubuntu 22.04 and newer you may get `dlopen(): error loading libfuse.so.2`. AppImages need
FUSE 2, which recent Ubuntu dropped. Either install it —

    sudo apt install libfuse2        # libfuse2t64 on Ubuntu 24.04

— or skip FUSE entirely and let the AppImage unpack itself:

    ./KobraSlicer-*.AppImage --appimage-extract-and-run


## v1.2.0 — 04/12/2026

Blended colours: paint a region with a colour the printer does not physically have.

### Added

- **Mix, in the paint tool.** Open the colour painting gizmo and under the filament swatches
  there is a **Mix two filaments** panel. Click the first box and choose a filament, click the
  second and choose another, and the swatch between them shows the colour you will actually
  get. Press **Mix** and it joins the row as a new swatch, already selected, ready to paint
  with. **Undo last mix** takes the most recent one back off.

- **Ratios, 1 to 5 a side.** Each filament in a blend owns a number of layers per cycle. 1:1
  alternates every layer; 1:3 gives one layer of the first to three of the second, a quarter
  tone rather than a half. The same pair at two different ratios are two different colours and
  both can exist at once.

- **Four filaments become ten colours, and a great many shades.** Ten is the number of
  distinct COLOURS: the four solids plus the six pairs. The ratios do not add colours — 2/4 at
  1:1, 1:2 and 1:3 are all black-and-white — they add TONE within each of those ten. One pair
  gives nineteen usable ratios, so each of the six is a ramp rather than a single value.

  The limit on any one model is the painted-state ceiling: 16 states, so four real filaments
  leaves twelve blend slots. Those twelve can be six different colours, or six shades of one,
  or any mix. Shading a single surface wants the latter.

- Blends are saved in the project and travel in the 3MF (`mixed_filament_defs`), so a painted
  model reopens with its blends intact.

### How it works, and what it costs

A blend prints by alternating layers between its two filaments. On a multi-toolhead machine
that is close to free, because each colour has its own nozzle and a change is a mechanical
swap rather than a purge.

Measured on a 6h36m four-colour print, 477 layers:

| | no blend | one blended region | two blended regions |
|---|---|---|---|
| time | 6h 35m 54s | 6h 38m 54s | **6h 37m 47s** |
| filament | 82.34 g | 83.45 g | 83.90 g |
| tool changes | 688 | **688** | 691 |

One blended region cost three minutes — 0.76% — and **not one extra tool change**: both of its
components were already in use on those layers, so it simply took a different one of the tools
the layer was already visiting.

**Two blended regions came out faster than one.** The second sits on the same layers in the
same two colours, so one visit now serves both instead of the tool returning for a second trip.
The cost of a blend is not the alternation; it is introducing a colour to a layer that was not
already using it.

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

### Know before you use it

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

- **The swatch colour is predicted, not measured.** Two opaque filaments alternated are mixed
  by eye, not by pigment, so the prediction averages in linear light — black and white come out
  near `#BCBCBC`. That is the right physics for opaque filament at normal wall thickness. For
  thin or translucent walls, where light passes through one layer into the next, the answer is
  different and much darker. Trust a printed swatch over the preview.

- **Single-nozzle multi-material machines are the wrong hardware for this** — which includes
  the Kobra 3 Max with an ACE Pro. There, every colour shares one nozzle, so each alternation
  is a real filament change and a purge. The 240-odd changes that cost three minutes on four
  toolheads would be hundreds of grams of waste and hours of time. **The feature is still
  available on those printers** — it is your filament — but the Mix panel says so plainly
  before you use it.


### Note

v1.1.0 shipped without an entry here. This file jumps from 1.0.1 to 1.2.0 for that reason, not
because a version was skipped.


## v1.0.1 — 03/10/2026

Small fix, no behaviour change for existing Kobra 3 Max users.

### Fixed

- The upload's own analytics/telemetry payload hardcoded `printer_type` to "Anycubic Kobra 3
  Max" regardless of which printer was actually connected. It now reads the printer's own
  real, self-reported model (from its `/info` response) instead, falling back to "Anycubic
  Kobra 3 Max" if the printer doesn't report one. This doesn't change upload/print behaviour on
  a K3M — it's a telemetry-accuracy fix, not a gate — but it's a step toward testing Kobra
  Slicer against other printers in the Kobra range, since the printer upload path itself (same
  Anycubic Link/MQTT protocol family) is shared across the lineup. Kobra X and others are not
  yet confirmed working end-to-end; this just removes one known inaccuracy blocking an honest
  test.

## v1.0.0 — 01/10/2026

Kobra Slicer is an OrcaSlicer fork adding real, direct-from-slicer support for the Anycubic
Kobra 3 Max — upload and print over the printer's own MQTT connection, no intermediate app,
no Rinkhals/jailbreak required. Built and maintained independently by A to PC; not affiliated
with or endorsed by Anycubic.

### What's new

- **Real upload-and-print** for the Anycubic Kobra 3 Max, direct from the slicer — confirmed
  end-to-end against real hardware, not a theoretical integration.
- **ACE Pro multi-colour tool-changing** — confirmed via a real multi-colour print, correct
  tray-to-tray switching watched live on the physical printer.
- **Pre-print options** matching Anycubic's own Slicer Next "Start Print" dialog: bed
  levelling, resonance compensation, time-lapse, flow calibration.
- **"First colour override" selector** in the upload dialog (previously labelled plainly
  "Anycubic ACE Pro," which read as representing every tray in a multi-colour print — it only
  ever sets the first material's tray; later colour changes during printing are handled
  automatically from the sliced file itself, independent of this dialog), laid out as a
  horizontal row of trays rather than a stacked list for better readability with several ACE
  Pro trays.
- **Windows installer**, built with Inno Setup: correct per-machine install path, Start Menu
  and desktop shortcuts, a real uninstaller, Kobra Slicer's own branding throughout.

### Tested and verified

- Close to two full days of printing directly from Kobra Slicer to a real Kobra 3 Max, with
  zero issues traceable to Kobra Slicer itself. One upload stall was traced to the local
  network's DHCP server dropping a lease mid-session — a network fault, not a slicer or
  printer fault.
- Full machine and slicer calibration done from scratch: flow ratio 0.915 → 1.0, pressure
  advance 0.05 → 0.078, max volumetric speed 18 → 9.7mm³/s.
- Gcode output measured directly against Anycubic's own Slicer Next with byte-identical
  settings on the same model: Kobra Slicer's corner handling produces noticeably shorter
  segments immediately after sharp direction changes (0.44mm average vs. 1.20mm), independent
  of resolution/arc-fitting/wall-transition settings, which were confirmed identical in both
  outputs' own config dumps.
- A full torture-test print, honestly reported: bridging held, fine text stayed legible, and
  the model's most common community fail point (a thin spring/flower-trunk detail) stayed
  attached — but with a real layer-adhesion defect on that same feature. A mid-print filament
  runout (unplanned) recovered cleanly in roughly five minutes with no visible print defect.
- A targeted reprint — nozzle temp +10°C (220°C→230°C) and overhang speed reduced from
  30→20mm/s above 50° and 10→7mm/s above 75° — fixed the layer-adhesion defect and the 50°+
  overhang sagging (down to 1-2 layers at 60°, where it had been consistently worse). The
  steepest 75° overhang continued to sag somewhat even at the slowest speed tier tested.
  Retraction was also dropped 0.2→0.18mm in this round, aimed at stringing — direction was
  backwards for that goal (less retraction generally means *more* stringing, not less) and was
  corrected in the next round below.
- A second reprint — nozzle temp raised another 10°C (230°C→240°C initial layer) and
  retraction corrected to 0.22mm (up from the stock 0.2mm, the right direction to reduce
  stringing) — produced a further real, photographed improvement: clearer embossed text,
  cleaner bridging on the long arch, and the thin spring/flower-trunk detail (the original
  fail point) stayed attached and intact. Confirmed independently on a second, unrelated
  model (a smooth-curved-surface design from a different series) with flawless base text —
  the cleanest layer quality seen on this printer so far, though with one open, unexplained
  observation: a few small yellow dots on layer one, not seen on an earlier print from the
  same series. "Clean for what printed it" — good enough to stop chasing the torture-test
  model further and only revisit tuning if a real issue shows up on an actual project print.

### Known limitations

- **Only tested against a real Anycubic Kobra 3 Max.** Bambu, Elegoo, and the other
  manufacturer profiles shipped in this fork should work — every Anycubic-specific code path
  (gcode header, tool-change handling, pressure-advance override, tray-select dialog) was
  checked and confirmed properly gated so it cannot affect other brands — but none of them
  have actually been run against real hardware. Treat this as "should work, not yet verified,"
  not a tested claim.
- **75° overhangs still sag somewhat**, even after calibration and the speed/temperature
  tuning above. Use supports for very steep overhangs on this printer/filament combination —
  this looks like a real physical limit at that angle, not a bug to chase further.
- **Windows only.** macOS and Linux builds are not currently produced for this release.
- **No plain "Upload" action for the Kobra 3 Max** — only "Upload and Print" is offered.
  A plain upload (found by accident) left the printer's display stuck at "handshake"; Anycubic
  Slicer Next turns out to have no standalone upload action for this printer either, so there's
  no real firmware state for a plain upload to settle into. The button's been removed rather
  than left broken — this isn't a missing feature, it matches what Anycubic's own software
  actually supports.

### Known gaps, deferred to a later release

- OrcaSlicer's own calibration-generator functions (cornering, input shaping, VFA) write test
  overrides directly onto the live active print profile in memory rather than a disposable
  copy, confirmed by reading the source — upstream OrcaSlicer behaviour, not introduced by
  this fork. Whether this is unintended or a deliberate design choice (relying on the normal
  "unsaved changes" prompt as the safety net) hasn't been confirmed against any upstream
  issue tracker or maintainer statement. Not urgent either way for this release — calibration
  here was done safely by discarding the resulting prompt afterward. A disposable-copy
  approach is logged as a possible improvement for 1.1.0 regardless of which it turns out to be.
- Viewing Kobra LAN Monitor's live camera/status feed from inside Kobra Slicer itself (instead
  of needing the separate app open alongside the slicer) is planned, not yet built.

---

*How this got built: this release is the result of a human/AI collaboration — Jason (A to PC)
directing every real-world test, calibration run, and hardware decision, with Claude handling
the code changes, firmware/source investigation, and documentation. Every claim above is tied
to a real test run against physical hardware, not simulated or assumed.*
