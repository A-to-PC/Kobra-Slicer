# Tree Strata — plan

Tree Strata replaces Tree Strong in the support style list. The saved key stays
`tree_strong`, so old projects open unchanged; only the label and the behaviour
change.

## What it must do (Jason's design, 20/12/2026)

0. **The trapping rule (Jason, 20/12/2026).** Support may stand on the bed under
   the part where it stays open to the outside (under a low overhang such as
   a bridge roof). It never stands where the part closes around it (inside
   the Airless Ball). A branch goes outside to inside only, never outside to
   inside to outside again. Each tree works one side of the model: a tree
   holding the back never sends a branch past the middle of the model
   towards the front, under any circumstance (his tree magnet frames). For a
   low overhang, a trunk may start partly under it, holding the low overhang
   with that part and carrying on up for the higher ones.
1. **One trunk from the bed.** A trunk rises from the bed nearly straight up
   and may bend. It may stand under the part where the support stays open to
   the outside (rule 0), never where the part closes around it, and no
   support wraps around the part. The code enforces this; there is no
   setting for it.
2. **Branches like a tree.** The trunk splits into thinner branches only where
   the angle makes it necessary. The branch angle is the safe branch angle
   setting (`tree_support_branch_angle`), not a fixed number.
3. **Acacia tops.** Every branch end that touches the part opens into a small
   acacia-style top, shaped to whatever it holds: flat, curved, or any shape
   the overhang needs. One trunk can feed hundreds of tops. Like one arm with
   a hundred hands at different spots along it: tops come off all along a
   branch, at different heights, not only at its end. One tree can stand in
   the middle of several objects (five, say) and hold all of them at once.
   Tree Strata is built for the whole plate from the start, not one object at
   a time (today the slicer builds support per object, `Print.cpp` ~2347).
   It never works one object at a time; anyone who wants support per object
   uses one of the other styles.
8. **Skip object still works.** A shared tree always prints while any object
   it holds is still printing; it stops only when every object it holds has
   been skipped. Skipping one object removes that object and the tree keeps
   holding the others. (Today support prints inside its object's skip label,
   `EXCLUDE_OBJECT_START/END`.) Klipper's skip-object has no "skip when all of
   these are skipped" on its own, so this needs the tree labelled with the
   objects it holds and the printer side to act on it.
4. **A bowl under the overhang.** Like a dinner plate held on a pencil: the
   branches fan out and up, splitting again and again, so the crown is a bowl
   built from tiny bowls at the tips up to larger bowls lower down. Tops sit at
   whatever heights the model needs. Whatever the tops and the crown look
   like, the whole tree must never be able to fall over.
5. **Inside overhangs.** Reached from an outside trunk: a branch leaves the
   trunk at the safe branch angle, passes in through the part's opening, turns
   up and opens into a small top. Kept thin enough to break up and come out
   through the hole.
6. **Thickness by calculation.** Tips start as thin as possible. Each trunk
   grows only as much as the model's height, the weight it holds and the number
   of branches it carries need — thin, but never thin enough to tip over.
6a. **Reaching the middle: trunk-to-trunk bridges.** Where an overhang is too far
   in to reach at the safe angle from one side, a tree stands outside on each
   side, a branch bridges flat across between the two trunks under the
   overhang (a bridge prints because both ends are held), and acacia branches
   grow up from that bridge to the overhang. Roots on the trunks only if they
   need them to stand.
7a. **Never on the model.** No support stands on the model; every trunk starts
   on the bed. The acacia crown is the flat, near-90-degree reach that gets
   over to an overhang instead. Every top that a flat layer prints on gets a
   roof (dense contact layer).
7b. **Standing up.** How wide each trunk's foot is on the bed is worked out by
   calculation and proven by testing. Where a tree needs more to stand,
   Mangrove-style roots spread out at its base.
7c. **No settings of its own.** If the calculations are right, Tree Strata
   needs no settings of its own. It still follows the general support
   settings (top Z distance, roof layers, support filament, threshold angle,
   safe branch angle), so it stays easy to remove and supports what they are
   set to support.
7. **Trunk shape.** A wall that follows the trunk's outline (it need not be a
   circle), filled with grid or whichever fill prints fastest. The fill only
   holds the support up.
8. **Support ceiling.** Support uses at most half of the part's own filament
   (Jason, 21/12/2026: "25% of model filament is max allowed to be used by
   support", then "make it 50%", then "25% is the sort after number with 50%
   max if it is enogh"). Built: when the support comes out over 50%, it is
   rebuilt from fewer contact points, keeping the spots that stick out furthest
   past the layer under them, until it fits. The 25% target (trim to 25% unless
   more is required) waits on what counts as required.

## Jason's reference picture

`H:\Documents\Meshy\Projects\project_e97c92c2-4eb6-40a4-8e61-7d18d37e7e81\acacia-mangrove\acacia-mangrove-concept.png`
(his "acacia and mangrove mash up", kept out of the repo): one trunk, a wide flat acacia crown that
splits again and again into hundreds of fine tips, and mangrove prop roots splaying out wide at the
base, each ending in many small feet on the ground.

Second picture: `H:\Documents\Meshy\Projects\project_e97c92c2-4eb6-40a4-8e61-7d18d37e7e81\photo-tree\beebright-acacia-support-backward-bend.png`
("sort of, best I could get meshy to do"): the support tree stands beside his tree photo frame,
bending back away from it, mangrove roots spread at its base, and long branches reach across to
small flat pads under each frame. Nothing stands on the model or between it and the bed.
Jason on that picture: "clearly support closer to object, so only half away from object would get
roots if needed and not that many, and branches towards the object one branch per part needing
support which turns into an acacia top under the overhang". So: the tree stands close to the
object; roots, where needed, only on the half facing away from the object, and only a few; one
branch towards the object for each part that needs support, opening into an acacia top under
that overhang.

## How it is measured

- **Airless Ball** (Jason's `Airless Ball.3mf`, C5 Pro Strata 0.12 mm). Before,
  with Tree Strong: 11h 25m, 172 g, 49.3% of the support path inside the ball's
  outline on its own layer (trapped). His Sphere print: 6h 38m, 69 g, 0.8%.
  Tree Strata must bring the inside share down to near zero for trunks from the
  bed.
- **Tree magnet frames** (`all-portrait.stl`, 325 x 108 x 323 mm upright) on
  K3M 0.4 Stainless: no support island may enclose a part contour.
- **Unit tests** for the rules themselves (nothing where the part closes
  around it, support allowed under a bridge, no tree crossing the middle),
  red on the old code and green on the new.
- Time and filament against Tree Slim and Tree Strong on the same models.

## Built so far (30/12/2026, dev build, uncommitted)

Atlas's choices while Jason slept, for him to test:

- **Closed in** counts only the part within 1 mm below a branch, and never a point over the part
  itself (that is a collision the normal avoidance handles). Figures (Elsa, Belle, Cinderella) get
  support again.
- **Stem strength:** radius at least the bigger of 0.8 mm (neck) and 0.2 x (mm to the top)^0.75,
  foot flared 1.5x over the bottom 3 mm. Worst stem bend (L^3/r^4) went from 14,000-17,000 to about
  600-800.
- **Own side:** when a branch is moved out from under the part, the far side of the middle counts as
  blocked, so it leaves on its own side.
- **Plate-aware:** Strata steers round the other parts on the plate and the other copies of the same
  part, feet included. Identical Strata parts are not shared, and moving a part re-makes the support.
- **Measuring:** count only G1 moves with X/Y. Unretracts (G1 E alone) are not printed filament;
  counting them inflated every support share before 30/12 about 2.5x.
