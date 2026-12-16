# Mangrove Trees - support style design & implementation plan

Status: PLANNED (branch feature/mangrove-trees). Produced 14 Dec 2026 from a
3-agent recon over this repo's actual tree-support code + synthesis; line
numbers marked [verified] were checked against source, NEEDS-VERIFY items must
be confirmed before coding against them.

## The founding sketch
Jason's hand drawing of the canonical tree: `doc/mangrove-trees-sketch.png`
(14 Dec 2026). It shows the root crown with lobed fused plate feet, the
thin straight trunk, the shallow dish crown with its net of fine risers,
and the two bracing options drawn one per side: LEFT - a root from the
bed up to the branch; RIGHT - gussets from trunk to branch. Jason's rule
for choosing between them: **a per-branch filament cost equation**, not a
style setting. Bed-root cost grows with the branch's HEIGHT (long strut
to the bed + its own foot/brim; past some height it needs bracing itself);
gusset cost grows with the branch's REACH (anchored on the already-paid
trunk, no new foot, but only carries what is outboard of it). The slicer
computes both strut volumes, filters by printability (overhang angle) and
buckling, and places the cheaper one.

Second sketch, same night: `doc/mangrove-roots-sketch.jpg` - the root
system drawn wide: roots radiating in MULTIPLE directions from the
central trunk mass (front/behind/sides, the multi-directional crown of
spec item 6), lobed plate feet at the ends, and rung/ladder hatching
between paired members - rungs bridging two parallel struts, each rung a
fused truss node cutting the buckling length (the braid's win in orderly
form). Both sketches commit with this plan.

## Naming / family structure (Jason, 14 Dec late night)
"Mangrove" is the FAMILY, not one feature - the brand for the strut
technology itself (thin angled columns, fused on contact, never avoiding
their own family; see spec item 5b, the strut primitive). Products:
- **Mangrove Tree** - the support style in the dropdown. First product;
  what this plan builds. UI label "Mangrove Tree"; config value stays
  `mangrove` (internal key, never shown).
- **Mangrove Roots** - roots as a standalone capability for anything tall
  and thin. First candidate customer: the prime tower (the 14 Dec fleet-run
  tower fell to nozzle forces; 1-2 roots would have held it - the sceptic's
  minimal tower becomes viable again with roots). Later candidates: bracing
  for classic supports, tall thin model sections. NOT in scope for Stages
  0-2; the strut library built in Stage 1 is what makes it cheap later.
Docs/release notes speak of "Mangrove supports" / "the Mangrove family".

Placement pattern noted for later (Jason, same night) - **the bundle**
("DNA strand"): for a tall isolated overhang like a vase's flared lip,
instead of a forest of independent trees, N struts rise from one root
crown, converge/fuse into a single column through the empty middle
(material of N sticks, stiffness of the combined section, minimal nozzle
exposure), then diverge back out to N landing points spaced around the
lip. 4 -> 1 -> 4, an hourglass truss / gothic clustered pier. Converge
and diverge are just strut placements; the mid-span merge is the union
doing what it already does. Optional future twist: spiral the bundle for
torsional coupling. Variant (Jason, same night) - **the braid/vine**:
feet start spread wide (bed corners / around the object) where footprint
buys the most stability, struts lean in and CROSS each other on the way
up, fusing at every crossing. Each fused crossing is a truss node that
resets the buckling length - continuous bracing all the way up (the
1/L^2 win of staged tiers, happening every few cm), like a woven vine
where no fibre runs long enough to buckle alone. Top end (Jason, same
night) - **the canopy net ("acacia crown")**: near the contact surface,
branches keep subdividing into ever-finer struts until they form a tight
net of the finest printable members directly under the overhang, like a
flat-topped tree's crown. Justified by the deposition-load insight: loads
at the interface are grams-for-seconds, so members can be as fine as the
nozzle draws; many tiny contacts spread the part's weight and each snaps
away clean without scarring. The full structure is thus ONE primitive at
descending diameters: roots -> braided column -> branches -> net. Pure
placement policy on the Stage 1 strut library - no new geometry.

## The canonical silhouette (Jason, 14 Dec late night - THE defining image)
A side cut of a flat-topped acacia, with mangrove roots. That is the whole
style in one picture: mangrove roots splayed at the base; one deliberately
THIN trunk; no bushy middle and no branches out the far side (the no-wrap
rule is visible in the silhouette - the tree is one-sided where the model
demands it); then directly under the overhang the tree opens into a wide,
flat, SHALLOW crown - "just a slither" - a thin slab of ever-finer struts
netting the contact area like a table top. All branching budget is spent
in one plane where the part needs holding, none on depth or encirclement.
The original spec's "blanket" branching IS this acacia top. Every later
pattern (bundle, braid, canopy net) is this silhouette's parts recombined.

Why acacia, in Jason's words: the trunk goes STRAIGHT UP (shortest path to
altitude), then branches come out ~90 degrees and form a very shallow DISH
bowl. Crown-geometry rules that fall out of this: (1) the crown occupies
almost no vertical space - it lives just below the overhang, no deep cone
of branches under the part; (2) the dish beats a flat plate structurally -
the slight rise toward the rim gives arching action, branches gently in
compression under the deposition load rather than pure cantilever.
Implementation note: a true-90-degree THIN branch cannot print (layers
need the layer below; organic trees fatten horizontal branches instead,
which mangrove deliberately won't). So the dish is built at the shallowest
PRINTABLE climb angle for a thin member - visually still the dish, never
quite flat, and the dish wants to rise toward its rim anyway. (3) (Jason)
the shallow angle is exactly what brings the trunk->branch GUSSET (spec
item 5b's shelf-bracket knee brace) into play: the shallower the branch,
the longer its cantilever, so dish crown and knee braces are a matched
pair - the dish sets the angle, the gusset pays for it. Long shallow
branches get a strut from the trunk underneath, acacia top on shelf
brackets.

## The feature (Jason's spec)
A new tree-support style, "Mangrove":
- Trunk shrunk to 1/3-1/4 of normal diameter.
- Stability restored by mangrove roots: angled buttress struts from the trunk
  to the bed on the side AWAY from the model; roots are CONDITIONAL (1/2/3,
  only when the tree is tall/loaded enough to earn them).
- THE BRIMS MESH: each root's brim merges with the trunk's brim into one
  continuous ground plate, so trunk + roots behave as a single rigid base.
- Branches thin down with the trunk and branch MORE, blanketing the supported
  area. Rationale: supports carry deposition loads (a tip holds ~0.2mm of fresh
  plastic for seconds), never the finished part; the sizing floor is nozzle
  interaction and wobble, which the rigid root/brim base addresses from below.
- HARD RULE: branches never wrap/encircle model geometry - each branch may only
  approach from its own side. (The welded-cage complaint every tree user has.)
- Empirical anchor for the whole premise (14 Dec 2026): a minimised prime
  tower (5mm blocks) fell at Z33 during a 741-toolchange print. Post-mortem:
  the base was STILL STUCK to the bed - no peel. The column was knocked over
  by nozzle forces up high (lateral load x lever arm on an unbraced slender
  column). A taper or a mid-height buttress root would have saved it; a
  bigger brim would not. Nozzle interaction, not weight or adhesion, is what
  kills thin vertical structures - which is exactly what roots/tiers brace
  against and why thin branches above a rigid base are safe.
- Positioning: Tree Strong remains for structural prints; Mangrove is the
  home-printing default against support waste.

## Spec additions vs the plan below (planner ran before these landed)
1. BRIM MESHING is an explicit Stage 1 work item: the classic path's
   first-layer brim handling (TreeSupport.cpp:2135-2137) is per-foot; mangrove
   must UNION the root-foot brims with the trunk-foot brim into one plate
   (ClipperUtils union over the layer-0 brim polygons of a foot cluster).
2. Conditional roots: already aligned (plan skips roots when H < ~15mm).
3. Thinner branches: base_radius x1/3 in Stage 0 thins the whole tree; confirm
   tip radii still clear MIN_BRANCH_RADIUS and one support_line_width.
3b. CONSTANT-DIAMETER TRUNK (Jason): target is a ~5mm trunk that does NOT
   flare toward the bed - the downward diameter growth
   (diameter_angle_scale_factor) exists only to resist bending, and roots do
   that job now. Mangrove zeroes/minimises the downward growth in Stage 1
   (together with roots, never before them). Rationale: a 5mm PLA column is
   overbuilt in compression (carries kg, asked for grams); its only weak
   axis is bending from nozzle knock x lever arm, which tiered roots remove
   by shortening every unbraced span; the 20mm meshed base plate removes
   overturning. Flare material is the trunk's biggest hidden cost.
4. STAGED ROOT TIERS (Jason): a tall trunk gets roots at multiple attach
   heights (e.g. 100mm, 200mm...) on different strut angles, possibly sharing
   a plate foot/brim patch. Mechanics: bracing at intervals cuts the column's
   unsupported length; Euler buckling capacity ~ 1/L^2, so a mid-height tier
   roughly quadruples the trunk's capacity above it. Implement as repeating
   the root fan at h_a, 2*h_a, ... gated on remaining trunk height.
5. ROOT FUSION ON CONTACT (Jason, from watching real mangroves): roots that
   cross JOIN - they grow through each other, not around. Implementation is a
   deliberate absence: NO root-vs-root avoidance, ever; per-layer polygon
   union fuses crossings automatically and each crossing becomes a truss node
   (the fan becomes a lattice, stiffer than independent sticks). Future
   refinement: an upper-tier root may terminate ON a lower root and fuse
   there instead of reaching the bed (prop-root stacking) - shorter struts,
   same stiffness.
5b. THE UNIFYING ABSTRACTION - the strut is the ONLY new geometry (distilled
   from Jason's full theory, 14 Dec late): one primitive - an angled thin
   column between two anchor points, fused by per-layer union, never
   avoiding its own family. Every mangrove element is a placement of it:
   trunk->bed (root), root->root (truss node), trunk->branch (shelf-bracket
   knee brace - for long thin branches, e.g. 175mm reach off a 5mm trunk,
   a mid-span strut converts the cantilever into a braced beam, strut in
   compression, ~4x capacity for one stick; same mechanics as the Universal
   Mounting Bracket gusset), crown->two trunks (A-frame), treeA->treeB
   (cross-support when bed space is tight - one tree's root system may
   branch off to support a neighbouring tree). Stage 1 builds the strut
   primitive once; later variants are placement policy, not new geometry.
6. SHARED ROOT BASES / ROOT CROWNS (Jason): one plate anchor can emit 4-5
   struts in DIFFERENT directions - to the tree in front and the tree behind
   at once. Roots do not each need their own bed foot. Benefits: amortises
   the per-root bed cost (footprint + brim) across many struts, fewer plate
   contacts to remove (one crown pops off whole), and a base strutting two
   opposing trunks forms an A-frame - the trunks brace each other through it.
   Implementation: root placement becomes shared-site clustering - choose
   base sites on the bed, radiate struts to every trunk foot reachable
   within the printable angle cone; per-layer union fuses the converging
   struts into one branching crown automatically; one brim patch per base,
   meshed into the ground plate. Adhesion bonus (Jason): bed failure is PEEL
   - a single angled strut loads its foot from one direction (a peel lever),
   while a crown pulled from multiple angles cancels laterals through the
   base, leaving balanced shear, which adhesion resists best; opposing
   trunks hold each other's root down. Multi-direction crowns all but
   eliminate roots popping off the bed.

---

# Implementation Plan: "Mangrove Trees" Support Style (Kobra Slicer / OrcaSlicer fork)

Repo: `h:/VS Code/My Apps/Kobra-Slicer` (C++17, CMake, Catch2 v3 tests). Line numbers verified against source where marked **[verified]**; recon-only claims carry no mark; doubtful ones are flagged **NEEDS-VERIFY**.

## Host-engine decision (make this first, it shapes everything)

Two tree engines exist:
- **Classic BBS/Cura tree** — `src/libslic3r/Support/TreeSupport.cpp`; runs for `tree_slim`/`tree_strong`/`tree_hybrid`; dispatch: everything that is not `smsTreeOrganic` falls through at TreeSupport.cpp:1724-1731 to the node pipeline (detect_overhangs 1738 → generate_contact_points 1751 → drop_nodes 1759 → smooth_nodes 1762 → draw_circles 1767).
- **Organic (Prusa-lineage)** — `TreeSupport3D.cpp` + `TreeModelVolumes.*`; runs for `smsTreeOrganic`, and for `smsDefault` + tree type (SupportParameters.hpp:197-200 **[verified]**). All shipped Kobra profiles use `support_style=default`, so organic is what users get today.

**Decision: build Mangrove on the CLASSIC path, all three stages.** Reasons:
1. Stage 0 is ~7 edits there (is_strong alias + two scale factors) vs. new settings plumbing on organic.
2. Stage 2's no-wrap rule needs per-branch origin data. Classic `SupportNode` already carries its origin overhang (`overhang` ExPolygon, TreeSupport.hpp:127) and has explicit per-node movement code to constrain (drop_nodes 2990-3106). Organic's `SupportElementState` (TreeSupport3D.hpp:138-231) has **no** origin-side field and its influence-area machine is TBB-parallel + serial-pathing, a far riskier place for a new propagated constraint.
3. Stage 1 roots are synthetic per-layer circles — classic's `draw_circles` already assembles per-layer circle geometry (first-layer flare/brim at TreeSupport.cpp:2135-2137).

Trade-off to record in the PR: organic is the better-maintained engine here (ORCA fix comments throughout TreeSupport3D.cpp); if upstream ever deletes the classic path, Mangrove must be ported (organic hook points are listed in the appendix). Mangrove is a user-selected style, so not being the default engine is fine.

---

## Stage 0 — `smsMangrove` enum value: thin trunk + denser branches via existing knobs

**PREMISE CORRECTION (found by the 14 Dec implementation review, triple-
confirmed in source): `is_strong` does NOT suppress node merging.** The
merge pass in drop_nodes (~2920-2938) runs unconditionally for every tree
style; is_strong only restricts node movement (unweighted neighbour
directions, clamped move distance), which yields straighter, more separate
trunks as a side effect. Two consequences: (1) Stage 0's "more branches"
comes from the halved seeding + restricted movement, not from a no-merge
guarantee; (2) **Stage 2's opposite-normal merge gate is REQUIRED for the
no-wrap guarantee**, not belt-and-braces - the plan text below that calls
it secondary is superseded. Also found and fixed in Stage 0: the seeding
step has a bridge-length floor (`sample_step = max(point_spread,
max_bridge_length/2)`, line ~3434) that must halve along with point_spread
or the interior grid stays at tree_strong density at default settings.

Behavior **(retuned 15 Dec, see below)**: mangrove = tree_slim semantics
(aggressive convergence: distance-weighted drift toward neighbours, nodes may
move from the first layer below the contact, slim tip profile) + trunk radius
scaled to 1/3. No new config keys. Zero behavior change for every other style
(option-gated per AGENTS.md:50-57).

**RETUNE (15 Dec morning, after the first Airless-ball field slice):** the
original Stage 0 proxy (strong-tree movement + halved contact spread) carpet-
bombed the ball - 99g of support under a 51g model, bed covered, sphere
interior filled, 18h48m. Cause: doubled contacts on every downward lattice
face x no lateral convergence = one column per contact, thousands of columns.
Jason's verdict: "totally opposite to what I wanted... this ball could get
away with 2 trunks with multiple branches." Fix: mangrove moved from the
strong path to the slim path (consolidation is the design's heart - many
branches feeding few thin trunks) and the blanket density doubling was
removed entirely. Canopy densification returns later as a canopy-zone-only
feature (densify within a few mm below the surface), not a global grid knob.
The old premise text below is kept as history.

**SPEC SHARPENED (15 Dec, Jason, after the second ball slice - support down
99->62.6g but "still basically tree"):** the knob ceiling is reached; Stage 0's
proxy can only make thickets because the engine is bottom-up (contacts drift
and merge). The real target, stated on the ball: **"One trunk in each corner
around the model, with 2 or 3 roots coming out from the back side, the
non-model side, and then as it grows, branches coming out... the branches
should start coming out from the base of the trunk to pick up the start of
the curvature of the sphere, and then dart in through a gap to pick up the
inside, but no more than one trunk in every corner."** No acacia dish on a
sphere - the dish is geometry-dependent, not mandatory. This is placement-
first architecture: (1) place K corner trunks on free space, hard cap; (2)
route branch struts trunk->overhang patch through per-layer avoidance at a
printable climb, approaching only from the trunk's own side (no-wrap as a
structural property); (3) 2-3 roots per trunk on the non-model side; (4) all
members are the one strut primitive, rendered through the existing per-layer
machinery so interfaces/brims/toolpaths come free. Milestone 1: corner trunk
placement + vertical trunks + routed branches on the OUTER curvature only.
Milestone 2: gap-threading to interior contacts.

**First GUI A/B (14 Dec night, mushroom torture plate — 10x10x25 pillar under
a 40x40x5 slab, 0.12mm, C5 Pro ReForge 0.4):** Mangrove support 7.36 g +
1.02 g interface, 2.43 m, total print 52m29s. Tree Strong on the identical
plate: 5.84 g + 1.19 g interface, 1.93 m, 43m25s. On a broad flat overhang
Mangrove costs ~19% MORE support material and ~21% more time: many thin
trunks are nearly all perimeter (effectively solid), while a fat Tree Strong
branch is mostly sparse interior. The material win is NOT a Stage 0 property
on slab geometry — it comes on tall/narrow supports (the Airless-ball case),
and later from Stage 2 no-wrap and Stage 1 roots replacing bulk. Tooltip was
reworded the same night to claim gap access + clean release, not material.
Open tuning question for Jason: whether the halved contact spread should
apply only near the perimeter/canopy rather than across the whole interior
grid of a big flat region.

**Hard invariant: append at the enum tail everywhere.** GUI filter code indexes `def->enum_values[i]`/`enum_labels[i]` by raw enum int (Tab.cpp:2854-2857 **[verified]**); the string map, enum_values and enum_labels must stay order-identical with the enum.

Exact touch list:

1. `src/libslic3r/PrintConfig.hpp:180` **[verified]** — append `smsMangrove` after `smsTreeHybrid` (value 7). Optionally add `is_tree_mangrove(SupportType, SupportMaterialStyle)` helper next to `is_tree_slim` at 202-205 **[verified]**.
2. `src/libslic3r/PrintConfig.cpp:325-333` **[verified]** — add `{ "mangrove", smsMangrove }` as the LAST entry of `s_keys_map_SupportMaterialStyle` (serialization key for 3mf/JSON/presets; `CONFIG_OPTION_ENUM_DEFINE_STATIC_MAPS` at 334 picks it up).
3. `src/libslic3r/PrintConfig.cpp:6436-6462` — `support_style` def: append `"mangrove"` to enum_values (6446-6452) and `L("Mangrove")` to enum_labels (6453-6459); extend tooltip (6439-6444) with one sentence ("Mangrove: thin trunks stabilized by angled buttress roots; dense branch canopy"). Localization is automatic via gettext: `L()` + catalog regeneration under resources/i18n; English shows until .po files are updated — no code work.
4. `src/libslic3r/Support/SupportParameters.hpp:193` **[verified]** — add `|| support_style == smsMangrove` to the valid-tree-style list, or the style is silently reset to smsDefault → organic.
5. `src/libslic3r/Support/SupportMaterial.cpp:653` **[verified]** — add `smsMangrove` to the tree-style set that degrades to `smsGrid` in the normal-support fallback; also check the assert set at 746-752.
6. `src/libslic3r/Support/TreeSupport.cpp:650-651` **[verified]** — in the ctor: when style is mangrove, set `is_strong = true` (reuses merge suppression at 3018/3024/3067 — separate branches = the "more branches" look and stronger anchoring) and scale `base_radius` by 1/3 (default 5.0 mm diameter → 1.67 mm, above the 0.8 mm floor from MIN_BRANCH_RADIUS=0.4 at TreeSupport.hpp:436-439). Keep `diameter_angle_scale_factor` (648) unchanged for now — Stage 1 revisits bed flare.
7. `src/libslic3r/Support/TreeSupport.cpp:3405` **[verified]** — `point_spread = scale_(tree_support_branch_distance)`: divide by 2 when `m_support_params.support_style == smsMangrove` (denser seeding = more branches blanketing the area; option def at PrintConfig.cpp:6530-6538, default 5.0 mm).
8. `src/slic3r/GUI/ConfigManipulation.cpp:497` **[verified]** — add `smsMangrove` to `enum_set_tree`, else selecting it auto-resets to Default with no error (reset at 499-502).
9. `src/slic3r/GUI/Tab.cpp:2846` **[verified]** — add `smsMangrove` to the duplicated `enum_set_tree` filter, else the style never appears in the combobox.

Explicitly **no changes** at Stage 0:
- Profiles (`resources/profiles/**`) — value is additive; 646 files referencing `support_style` untouched.
- `Preset.cpp` (support_style already in print_options at 1086) and `PrintObject.cpp` (support_style already invalidates supports at 1233).
- Migration: `handle_legacy` (PrintConfig.cpp:8149+) only needed for renames/removals. Forward compat is the designed substitution path: old builds reading `support_style=mangrove` substitute the default with a ConfigSubstitution warning (Config.cpp:657-684, comment says enum additions are the expected case — **NEEDS-VERIFY**: confirm the comment/behavior once before relying on it in the release note).
- `Field.cpp` (1664-1681/1767-1775 key-string mapping), `GUI_Factories.cpp:90`, `Print.cpp` organic validations (1407-1414, 1581-1611 test `== smsTreeOrganic`, tail-append leaves them correct).
- ConfigManipulation.cpp:781-795 visibility: mangrove falls into `support_is_normal_tree` (783) and correctly shows tree_support_branch_angle/distance/diameter — desired.

---

## Stage 1 — Mangrove root struts at trunk ground contacts

### Where it hooks in
- **Trunk-foot discovery**: after `drop_nodes` (TreeSupport.cpp:2651+) and `smooth_nodes`, walk final nodes with `to_buildplate` on layer 0 (`to_buildplate` recomputed per drop at 2898 via `is_inside_ex(get_collision(0,...))`). Cluster layer-0 nodes within ~2×base_radius into "trunk feet" (post-Stage-0 trunks are unmerged, so several thin trunks may share a foot region).
- **Outward ("away from model") direction per foot**: vector from the nearest model-outline point to the foot. Classic has the primitives: `projection_onto` used in drop_nodes (~TreeSupport.cpp:2969, **NEEDS-VERIFY** exact line/signature) and the push-away helper `move_out_expolys` (600-628). Use layer-0..N model collision outlines (`TreeSupportData::get_collision`, 3673) sampled over the bottom ~20 layers so a foot beside a tall wall still points away from it.
- **Geometry realization**: new method `TreeSupport::generate_mangrove_roots()` called from `generate()` between smooth_nodes and draw_circles (pipeline order 1733-1779). It emits, per layer, extra circles (center, radius) appended to the same per-layer node/area lists that `draw_circles` (1767, branch_radius_scaled at 1985-2002) consumes — so roots inherit toolpath generation, roof/floor diffs, and the first-layer brim handling (2135-2137) for free. If draw_circles' input structure makes injection awkward, fallback: union root ExPolygons directly into the per-layer base areas inside draw_circles. **NEEDS-VERIFY**: which of the two is cleaner depends on draw_circles' exact input (per-layer node vectors vs. area polygons) — inspect before coding.
- **Collision/bed clipping**: every root circle must be diffed against `get_collision(0, layer)` (3673) and intersected with `m_machine_border` (set in ctor at 654-657 **[verified]**). A root that loses >~30% of its cross-section to clipping is dropped and re-aimed (next angular slot).

### Root maths (derivations, not magic numbers)
Let θ = root angle from vertical, capped at `θ_max = 45°` internal default, hard ceiling 50° (printable overhang limit; also ≤ the effective support self-support angle). Let H = trunk height (from the foot node's `dist_mm_to_top`, TreeSupport.hpp:109), r_t = thin trunk radius.

- **Attach height**: h_a = clamp(0.25·H, 5 mm, 30 mm). Roots are straight struts from attach point (on trunk surface) to bed.
- **Reach**: R = h_a · tan θ. With θ=45° and h_a=10 mm, feet land 10 mm out — comparable to the bp_radius flare footprint they replace (organic default bp 7.5 mm dia, TreeSupportCommon.hpp:240; classic analog is the first-layer enlargement at 2135-2137).
- **Count**: spec says roots on the side AWAY from the model, roughly one per side, scaling with model size. Fan n roots across the away-facing 180° arc centered on the outward direction: `n = clamp(2 + floor(H / 30mm), 2, 5)`, evenly spaced at 180°/(n+1) steps. (Scale driver is trunk height, the quantity that sets tipping moment; "model size" enters via H.)
- **Root radius**: r_r = max(r_t, support_line_width) — printable as at least one solid perimeter; per-layer horizontal step is layer_height·tanθ ≤ layer_height, far smaller than 2·r_r, so consecutive circles always overlap (continuous strut).
- **Junction strength / why roots carry the anti-tip load**: bending stiffness goes as d⁴ (I = πd⁴/64). Trunk at 1/3 diameter retains (1/3)⁴ ≈ 1.2% of normal bending stiffness — the trunk CANNOT resist tipping; the root tripod must. Two consequences: (a) the n≥2, 180°-fan geometry must bracket the outward direction so lateral loads in any away-half direction resolve into axial compression/tension in at least one root; the model-side half needs no roots because the trunk top is laterally located by the branches contacting the model side. (b) The trunk–root junction is the stress concentrator: add a **gusset band** — over layers [h_a − 2 mm, h_a + 2 mm], bump trunk circle radius by +50% (still ≪ normal trunk) so the joint doesn't snap at the weld line. Implement as a radius override in the same generate_mangrove_roots pass.
- **Stability floor**: if a foot's trunk has H < ~15 mm, skip roots entirely (short trunks don't tip; keeps small prints clean). Also skip when `m_raft_layers > 0` NEEDS-VERIFY raft interaction (first-layer special-casing at 2073/2135 is gated on `m_raft_layers == 0`).

### Stage 1+ spec addition: opportunistic brim meshing (Jason, 14 Dec late)
The support's first layer / brim joins ANY brim it comes near - object
brims included - not only its own family's. No targeting logic: a
proximity rule (close enough -> union into one continuous ground plate).
Empirical anchor: the 14 Dec Airless ball run - the part's sliver bed
footprint peeled off while the braced cone tower (10mm brim) stood; a
meshed plate lets small-footprint parts borrow the whole bed's grip,
and multi-angle pulls cancel into balanced shear (crown adhesion logic
at plate scale). Hard rule: brim-to-brim union ONLY, preserving the
brim-to-object gap - never weld the support plate to the object outline,
so part removal is unaffected (the plate peels as one sheet).

### Material pairing note (Jason, 14 Dec late): PETG<->PLA supports
On multi-head machines (C5 Pro: 4 heads, no shared melt path, no purge
cost) run the mangrove in PETG under PLA parts or vice versa: the two
barely bond, giving a zero-scar interface. Combined with the meshed
ground plate, removal inverts: lift the part and the whole root system
STAYS PLANTED on the bed - the support is struck like a stage prop, not
torn off the part. No code needed (support_interface_filament exists);
ship as a documented recommended pairing for mangrove on multi-head
printers.

### Also in Stage 1: suppress the first-layer flare for mangrove
Classic's layer-0 enlargement + auto brim (TreeSupport.cpp:2135-2137) widens trunk feet; with roots providing stability, gate the enlargement OFF (keep the brim) for `smsMangrove`, or the thin-trunk aesthetic and material savings vanish at the bed.

### New config keys (minimal surface)
One user knob: `tree_support_mangrove_root_angle` (deg from vertical, default 45, min 20, max 50). Everything else derived. Plumbing (mirrors the `tree_support_branch_*_organic` precedent):
- Def in `PrintConfig.cpp` near 6496-6620; field registration in `PrintConfig.hpp` ~975 block.
- Add to Preset print_options list (`Preset.cpp` ~1086/1276-1278 pattern).
- Add to support invalidation list (`PrintObject.cpp:1253-1261` pattern) → posSupportMaterial.
- GUI: append option line near Tab.cpp:2584; visibility only when style==mangrove in ConfigManipulation::toggle_print_fff_options (781-795).
- Backward compat: new key with a default ⇒ old 3mf/profiles load unchanged (AGENTS.md constraint); no handle_legacy entry needed.

---

## Stage 2 — No-wrap constraint (HARD RULE: no branch encircles model geometry)

Loops form when branches from opposite sides of a feature drift laterally and **merge** around it. Stage 0's is_strong already suppresses merging (TreeSupport.cpp:3018/3024/3067), which removes most loop formation; Stage 2 makes it a guarantee by constraining drift itself.

### Data each branch carries
Extend `SupportNode` (TreeSupport.hpp:49-184):
- `Point contact_anchor` — XY of the node's original contact point. Source: the node's own `overhang` ExPolygon centroid (field already exists at TreeSupport.hpp:127).
- `Vec2d origin_normal` — unit vector pointing AWAY from the model at contact: from the nearest point of the model collision outline on the contact layer (reuse `projection_onto` / `move_out_expolys` direction math, TreeSupport.cpp:600-628, ~2969) to `contact_anchor`, normalized. Degenerate case (anchor inside/atop the model, zero-length): mark normal invalid → node is unconstrained (interior supports can't encircle anything).

Attachment points:
- Set at tip creation in `generate_contact_points` (TreeSupport.cpp:3402+ **[verified]**).
- Propagated parent→child wherever next-layer nodes are constructed in `drop_nodes` (node ctor at TreeSupport.hpp:84-85 grows radius there; add the two fields to the same ctor path so propagation is automatic and by value — TBB-safe, no shared state; **NEEDS-VERIFY** which drop_nodes loops are tbb::parallel_for before touching them — tests/CLAUDE.md warns TreeSupport is parallelized).
- Combined on merge (2875-2954): merged node's normal = normalized sum; anchor = midpoint.

### The constraint, applied at two choke points
1. **Half-space clamp on drift** — in drop_nodes' lateral movement (move_to_neighbor_center 2990-3030; avoidance walk using get_avoidance/get_collision 3040-3082): after computing candidate `movement`, clamp the resulting position to the half-plane `{ p : (p − contact_anchor) · origin_normal ≥ −slack }` with slack = 2·node radius (lets branches hug their own side without crossing behind the feature). Clamping = project the violating component out of the movement vector. This keeps every branch on its contact's side of the model — the geometric meaning of "each branch approaches from its own side".
2. **Merge gate** — in the merge test (2875-2954): refuse the merge when `origin_normal_a · origin_normal_b < 0` (opposite sides) — opposite-side merges are exactly the closed loops. Same-side and invalid-normal merges stay legal (mangrove's is_strong already blocks most merging anyway; the gate matters if drop_nodes merges before the is_strong checks — **NEEDS-VERIFY** ordering of merge tests at 2875-2954 vs is_strong suppression at 3013-3067).
3. **Post-pass guard** — `smooth_nodes` (1759-1762) may relocate nodes after drop_nodes; re-apply the half-space clamp there, or verify it only interpolates between already-legal positions (**NEEDS-VERIFY**).

Keep the constraint OUT of `TreeSupportData` avoidance caches (get_avoidance 3684 caches per radius/layer, branch-agnostic) — it is per-node state, applied to movement, never to shared polygons.

Gate all of Stage 2 behind `style == smsMangrove` so tree_slim/strong/hybrid are byte-identical.

### Factor for testability
Put the two predicates in free functions in a header (e.g. `Support/MangroveGeometry.hpp`): `clamp_to_origin_halfplane(pos, anchor, normal, slack)` and `merge_allowed(normal_a, normal_b)` — pure geometry, unit-testable without slicing (recon 3's explicit recommendation, and it dodges the CI clipper flake).

---

## Test plan (per stage)

Harness facts: Catch2 v3.11.0 vendored; fixture pattern `Slic3r::Test::init_and_process_print({TestMesh::...}, print, {{key,val}...})` then assert on `print.objects().front()->support_layers()` (tests/fff_print/test_support_material.cpp:11-37; API tests/fff_print/test_data.hpp:67-82; TestMesh enum incl. `overhang` at 20-34). SupportLayer exposes `support_islands` ExPolygons + `support_fills` (src/libslic3r/Layer.hpp:280-300). **Zero existing tree-support tests** (grep over tests/ empty) — budget a smoke test first; the first `support_type=tree(auto)` fixture may surface harness gaps. Rules (tests/CLAUDE.md): WithinAbs/WithinRel never Approx; no REQUIRE off main thread; register new files in tests/fff_print/CMakeLists.txt; tag `[TreeSupport]` (tags→ctest labels via tests/CMakeLists.txt:50-53). CI runs tests on Linux aarch64 only (scripts/run_unit_tests.sh, build_all.yml:150-197) — use comparative A-vs-B assertions with tolerant matchers, never absolute golden numbers. Avoid `slice()`-to-gcode where possible (known CI clipper 'Coordinate outside allowed range' flake, test_printgcode.cpp:33-36). No CLI golden path: `--export-gcode` is commented out (PrintConfig.cpp:10761-10765).

**Stage 0 tests** (new `tests/fff_print/test_tree_support.cpp` + additions in tests/libslic3r):
1. Config round-trip: `"mangrove"` string parses, serializes, survives 3mf save/load (pattern tests/libslic3r/test_3mf.cpp:79); assert `ConfigOptionEnum<SupportMaterialStyle>` int value == 7 and string stays `"mangrove"` (pins the tail-append invariant forever).
2. Enum-order canary: static_assert / test that enum_values.size()==enum_labels.size()==keys_map.size() and each index maps to its enum int.
3. No-op guard: slice `TestMesh::overhang` with `support_style=tree_strong` on a build with and conceptually without the feature — in practice: assert tree_strong/organic/slim outputs (layer count + per-layer total island area) are unchanged vs. a committed pre-change capture of the same comparative quantities, or simpler: tree_strong vs tree_strong is deterministic and mangrove edits touch only mangrove-gated lines (document via diff review). Minimum: slice all three legacy tree styles and REQUIRE supports generate (smoke).
4. Mangrove smoke + thin trunk: slice overhang with `{"enable_support",1},{"support_type","tree(auto)"},{"support_style","mangrove"}`; REQUIRE support_layers() non-empty; near-bed largest island area ≤ ~(1/3)²·(same with tree_strong) · tolerance — derive expected ratio from `tree_support_branch_diameter` in-config, don't hard-code mm².
5. Density: count distinct support islands at the top interface layers; mangrove ≥ tree_strong (halved point_spread).

**Stage 1 tests**:
1. Roots exist: layer-0 support footprint (union area) for mangrove > the trunk-only cross-sections, with extra islands/lobes whose centroids lie on the anti-model side (sign test vs model bbox center).
2. Printability invariant: for each root strut (trace island centroids layer-to-layer), horizontal drift per layer ≤ layer_height · tan(configured root angle) + ε, `REQUIRE_THAT(..., WithinAbs(...))`; derive the bound from `tree_support_mangrove_root_angle` in the test, not a constant.
3. Option-gated: tree_strong output identical with the new key present at default (per-layer island-count + area comparison).
4. Collision: intersection area of every layer's root polygons with the model slice polygons == 0 (ClipperUtils intersection).
5. New-key 3mf round-trip.

**Stage 2 tests**:
1. Pure-geometry unit tests on the free functions (half-plane clamp: points inside/outside/boundary; merge gate: opposing/same/orthogonal/invalid normals) — no slicing, immune to CI flake. This is the HARD-RULE's primary regression net.
2. Encirclement integration test: slice a mesh with a vertical pillar/hole feature (`TestMesh::cube_with_hole` or `ipadstand`, test_data.hpp:20-34); for every layer assert no support island's **hole** contains a model slice contour (a support polygon with a hole around model geometry = a wrap). Clipper point-in-polygon over island interiors.
3. Side-fidelity: for a two-sided overhang fixture, supports under the +X overhang never cross to −X of the model (bbox half-plane check on island centroids).
4. Thread-safety: run the mangrove slice test under `--order rand` repeatedly in CI as-is; any assertion data collected inside TBB loops must be gathered into vectors and REQUIREd on the main thread (tests/CLAUDE.md).

All stages: run `build/tests/fff_print/fff_print_tests "[TreeSupport]" --order rand --warn NoAssertions`. Reserve `[NotWorking]` only as last resort per repo precedent.

---

## Risks, ranked, with mitigations

1. **Enum-order invariant breakage** (silent remapping of every later style in old 3mfs + GUI, Tab.cpp:2854-2857 indexes labels by enum int). *Mitigation*: append-only in all three lists; Stage-0 test #1/#2 pin string↔int mapping; PR checklist item.
2. **No-wrap rule not actually guaranteed** (smooth_nodes or an unnoticed merge path relocates nodes after the clamp; drop_nodes TBB parallelism corrupts per-node fields). *Mitigation*: value-copied per-node fields only; audit every node-creation and node-move site in drop_nodes/smooth_nodes (NEEDS-VERIFY items above) before coding; encirclement integration test on a holed mesh; pure-function unit tests.
3. **Thin trunk is mechanically or extrusion-wise unprintable** ((1/3)⁴ ≈ 1% bending stiffness; user min branch diameter 1.0 mm → 0.33 mm scaled radius silently clamps at MIN_BRANCH_RADIUS=0.4 → 0.8 mm dia, possibly under one extrusion width). *Mitigation*: floor scaled radius at `support_line_width` like the organic checks at Print.cpp:1602-1610; roots + gusset band carry anti-tip load; Stage-1 flare suppression only lands together with roots, never before.
4. **Missing one of the three duplicated style lists** (Tab.cpp:2846, ConfigManipulation.cpp:497, SupportParameters.hpp:193) → style invisible or silently reset to organic with no error. *Mitigation*: all three in the Stage-0 touch list; mangrove smoke test fails loudly if the style sanitizer resets it (output would match organic, trunk-ratio assert fails).
5. **First tree-support tests ever** — harness gaps (bed setup in full_print_config, CI clipper flake) can block the whole test plan. *Mitigation*: land a trivial `tree_strong` smoke test as its own first commit; prefer support_layers() polygon asserts over slice()/gcode(); comparative not absolute thresholds (CI is Linux-aarch64 only).
6. **Root struts collide with model or leave the bed** (synthetic geometry bypasses the node avoidance machine). *Mitigation*: mandatory diff against get_collision(0, layer) + intersect with m_machine_border per circle; drop-and-re-aim rule; Stage-1 test #4.
7. **Classic-path host obsolescence** (fork's defaults run organic; upstream investment is there). *Mitigation*: decision + organic port map recorded in PR description (appendix below); mangrove-specific logic kept behind `smsMangrove` checks and in separable functions.
8. **Forward compat surprise** (old Orca/Kobra opening a mangrove 3mf silently prints default-style supports). *Mitigation*: confirmed-by-design substitution path (Config.cpp:657-684, NEEDS-VERIFY the exact behavior once); release-note entry; nothing else needed per precedent.
9. **Material/stability regression from over-gating merges** (merging is also the material saver; is_strong + merge gate + half-space could inflate support volume or strand branches mid-air). *Mitigation*: is_strong already accepted for tree_strong users; compare mangrove support volume vs tree_strong in a documented manual verification slice (AGENTS.md "documented verification"); slack term in the half-plane clamp.
10. **Not a git repository in this environment** (**[verified]** by environment flags) — plan assumes commits/PRs happen elsewhere. *Mitigation*: confirm VCS location before staging commits; each stage is one reviewable commit.

---

## Appendix: organic-path port map (if the host decision is ever reversed)
Trunk radius: TreeSupportSettings::getRadius, TreeSupportCommon.hpp:545-552 (branch_radius 270, increase_per_layer 277); suppress bed flare: bp_radius 285-287, recommendedMinRadius 559-563, planned_foot_increase TreeSupport3D.cpp:1693-1697/1848. Roots: spawn at Branch::has_root extrusion (extrude_branch 2915, root cap 2943-2953), inject into per-layer slices 4109-4176, clip to getPlaceableAreas(0,..) 3926/3995/4003 and the bed-clip hack at 3599. No-wrap: half-space intersect in increase_single_area on `increased`/to_bp_data (1588/1632/1642), merge gate in merge_influence_areas (2351, can_merge 2070/2126-2134), new origin field in SupportElementState (TreeSupport3D.hpp:138-231) threaded through propagate_down (~215-230). All these line numbers are recon-reported, **NEEDS-VERIFY** before use. Density: generate_initial_areas 1246/1268/1191-1194.
