# 37: plan for sight between floors (Q28)

A plan only. No code has changed.

## Today

`HasLineOfSight` and `GetSightBlockers` answer only when both spots are on the same layer. A soldier on a balcony
cannot see the street.

## Goal

A straight line in 3D from the eye on one layer to the target on another. A floor, the ground, an object or a wall
in the way blocks it.

```plantuml
@startuml
start
:eye = height of the from spot + eye height;
:target = height of the to spot + target height;
while (next cell on the flat line) is (cell)
  :work out the line height where it enters and leaves the cell;
  :for every layer with a floor there;
  if (the line passes through that floor?) then (yes)
    :blocked;
    stop
  endif
  if (ground, object or wall of that layer reaches the line?) then (yes)
    :blocked;
    stop
  endif
endwhile (done)
:clear;
stop
@enduml
```

## Rules to settle

| Question | Recommendation |
|---|---|
| Is a floor thin, or solid down to the layer below? | Thin: only the surface blocks. Use walls for solid sides. |
| Looking down past your own floor edge? | Clear if the line leaves the cell before it drops below the floor. |
| Stair and ramp openings? | A cell with no surface is open air (already true for holes). |
| Cover between floors? | Unchanged: cover stays a same-layer query. |
| What do blockers return? | The spot with the layer that blocked. |

## Steps

| # | Step | Done when |
|---|---|---|
| 1 | Tests first: balcony to street, street to balcony, floor overhead, hole in the floor, wall below. | They fail. |
| 2 | Walk the line through all layers when `from.layer != to.layer`. | They pass; same-layer results do not change. |
| 3 | Let same-layer sight see floors and ground of other layers that reach into the line. | Behaviour change: needs your yes. |
| 4 | Benchmark, and update [the API page](37-battlefield-spatial-api.md). | Time recorded. |

## Cost

Each cell on the line checks every layer, so a map with 20 layers is up to 20 times slower than today. Skipping
layers whose height range the line never reaches keeps this small.
