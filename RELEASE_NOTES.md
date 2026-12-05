# Kobra Slicer — Release Notes

## v1.2.2 - in progress, not yet released

Finer layers where a blend actually is, and a plainer account of how blends work.

### How a blend works, start to finish

This caught out the person who wrote the feature, so it is worth stating outright.

**Making a mix does not colour anything.** The Mix panel builds a new colour and adds it to
the filament row as an extra swatch, numbered above your real filaments. On a four filament
machine your blends are 5, 6, 7 and so on. That is all Mix does. Nothing on the model changes.

**You then paint with it, exactly like any other filament.** Select the blend's swatch and
paint. Until something is painted with it, the blend is only a colour sitting in a list, and
the tools below have nothing to work on.

**The printer has no such filament, so the slicer alternates layers instead.** A blend of
white and black at 1:3 prints one white layer to every three black. From any normal distance
the eye averages them and reads one colour. This is why it costs almost nothing on the
Creator 5 Pro: four independent nozzles mean a tool change is a mechanical swap, with no melt
zone to flush.

### Added

- **Finer layers on blends.** A tickbox that halves the layer height over the Z range carrying
  blend paint, and nowhere else. A blend's bands are as wide as the layer height, so halving it
  doubles the number of alternations in the same wall and the colour reads as a colour sooner.
  Doubling the layer count over the whole model would roughly double the print; this pays for
  it only over the blended band.

  **It halves the whole object across that Z band, not only the painted part.** A printed layer
  has one height for everything in it, so there is no way to run 0.1 on the boot and 0.2 on the
  trousers at the same height. If a blend sits between 10 and 40 mm, everything on that object
  between 10 and 40 mm prints at 0.1. Separate objects are unaffected.

  Ticked means that object is halved right now. The state is read back from the object rather
  than remembered, so it stays correct after saving and reopening. Unticking removes the
  ranges. They also appear in the object list, where they can be edited or deleted one at a
  time.

  **Half, and only half.** Two reasons, both hard limits rather than preferences. The Flashforge
  profiles set a minimum layer height of 0.08 mm, so a third of 0.2 mm is 0.067 mm and below
  what the machine will accept. And 0.1 divides 0.2 exactly, where 0.08 does not: at 0.08 you
  get two and a half sublayers per layer, so the band ends on a partial layer and the flow step
  lands mid wall. Half clears the floor and fits exactly.

  The range edges snap to the nearest layer boundary, which puts the change of layer height on
  a boundary where the colour changes anyway. A tool change primes the nozzle, so the step in
  flow costs nothing there. Landed mid colour it would show at the seam.

- **Shade slider.** Pick two filaments and drag one slider. It runs dark to light through all
  19 distinct ratios, showing the predicted colour as you go. Weights of 1 to 5 give 19 real
  ratios rather than 25, because 2:2 is 1:1 and 2:4 is 1:2 and those produce identical G-code.

- **Three ways of being looked at**, replacing the single backlit tick. The same stack of layers
  mixes by two completely different physics depending on how light crosses it, and the old flag
  could not tell the two lit cases apart.

  *Reflected* is an opaque surface in room light. The eye averages two patches side by side, so
  the maths is a mean in linear light and black with white at 1:1 reads about `#BCBCBC`.

  *Lit across layers* is an LED inside a wall. The layers are still side by side in your view,
  they do not stack in the light path, so the arithmetic is the same as reflected.

  *Lit through layers* is a flat backlit sign seen face on. Light passes through every layer in
  series, the transmittances multiply, and the dark filament dominates brutally. Black with
  white at 1:1 goes near black. This is the only case where the layers genuinely mix optically
  rather than the eye doing it.

  As before it changes the predicted swatch only. The layers alternate identically whichever is
  chosen, and a test checks that on every layer.

- **Match a colour.** Give it a target colour and it searches every pair at every ratio, plus
  the solids, and tells you how close the best one gets in plain words, from "spot on" to
  "nothing like it". Judged in OKLab, because nearest in RGB is not nearest to the eye.

- **Auto-match** does the same for every filament in an imported project at once, and only
  proposes a blend where one beats every solid by a clear margin.

### Fixed

- **The prime tower is off by default on the Creator 5 and C5 Pro**, where it never should have
  been on. The nine C5 process profiles set `enable_prime_tower` to 1, carried over from the
  AD5M Pro profile they were derived from. That is right for the AD5M Pro, which is a single
  nozzle machine with a filament station: every colour change drags the previous colour through
  one shared melt zone, and the tower is where that gets flushed out.

  The C5 and C5 Pro have four independent nozzles and `single_extruder_multi_material` is 0.
  Nothing is shared, so there is nothing to flush, and the machine runs its own purge on each
  head change regardless. The tower was printing roughly 40 mm3 per tool change to accomplish
  nothing.

  It hurt most with blends, which change tool on every single layer. It also blocked them
  outright: the prime tower requires every object on the plate to share one layer height
  profile, so halving the layers over a blend produced "The prime tower is only supported if
  all objects have the same variable layer height" and the plate would not slice.

  Tick it back on in Process if you want it. Nothing else about the profiles changed.

### Worth knowing before you rely on any of this

**Orientation beats layer height.** The visible width of a band is the layer height divided by
the cosine of the surface angle from vertical. A vertical wall at 0.1 mm shows a 0.1 mm band,
but the same layer on a 60 degree slope shows 0.2 mm. Roughly, stripes stop resolving past
about 69 cm at 0.2 mm and about 34 cm at 0.1 mm, so on a curved part the vertical sides can
look like solid colour while the domed top still gives it away. If a blend has to be
convincing, stand the blended face up.

**A smaller nozzle does not help as much as it sounds.** The 0.25 and 0.4 Flashforge profiles
share the same 0.08 mm minimum layer height. The 0.25 only lowers the maximum. It makes 0.08
comfortable rather than extreme, which is worth a few centimetres of viewing distance, not a
transformation.

**Finer layers will not slice with organic supports.** Variable layer height and organic tree
supports are mutually exclusive in Orca, and you get *"Variable layer height is not supported
with Organic supports."* Watch out for the style named **Default**: its full label is *Default
(Grid/Organic)* and the panel truncates it to *Default (Gri...*, so it looks like Grid, but for
a tree support type Orca resolves Default to organic and the rule catches it. **Tree Slim and
Tree Strong both work**, so does Tree Hybrid, and so do normal non-tree supports. Choose the
style explicitly instead of leaving it on Default.

**Windows remains the only tested platform.** Unchanged from v1.2.1.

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
