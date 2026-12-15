# 02 - Board, movement, and pathfinding

## The short version

A selected piece can move to **any empty cell that is reachable through a
connected region of empty cells**. Movement is orthogonal (north, east, south,
west); diagonals are not steps. The route may turn corners. While a piece is
selected, hovering an empty cell draws the route in light blue. Releasing or
clicking the destination starts the ball rolling along that route.

This is not “same row or column”. A ball can go around a corner, as long as
the whole route is empty.

## Original implementation

The relevant functions are:

| Address | Name | Role |
| --- | --- | --- |
| `0x00517224` | `TAbstractBoard__Flood` | Start a flood fill |
| `0x00517278` | `TAbstractBoard__RecursiveFlood` | Recursive orthogonal flood |
| `0x00423594` | `TAbstractBoardField__AddNeighbourMoveDistance` | Distance relaxation |
| `0x004153b8` | `TBall__Move` | Follow the shortest path |
| `0x00425254` | `TAbstractBoardField__NextDirection` | Direction iterator |
| `0x00425b00` | `TAbstractBoardField__GetNeighbourField` | Neighbour lookup |

### Flood

`TAbstractBoard__Flood`:

```text
Flood(origin):
    reset all flood distances and parents
    assert origin->CanBeFlooded()
    origin->SetFlooded()
    RecursiveFlood(origin)

RecursiveFlood(field):
    for each orthogonal neighbour n of field:
        if n is regular/empty and n is not flooded:
            n->SetFlooded()
            n->AddNeighbourMoveDistance(field, distance + 1)
            RecursiveFlood(n)
```

The original is a recursive flood with a distance/parent record. The assert
strings confirm the rules:

- `TAbstractBoard::RecursiveFlood called with non-regular flood origin`
- `PreviouslyKnownDistance>Distance not valid in TAbstractBoardField::AddNeighbourMoveDistance`

Only regular/empty fields are floodable. Occupied fields, including specials,
block the flood. The source field itself is occupied, so the flood starts
there and expands into the surrounding empty region.

### Shortest path

`TBall__Move` requires both the source and target fields to be flooded:

```text
assert(Target->GetFlooded() && GetBoardField()->GetFlooded())
```

It then follows `NextShortestPathPoint` from the target back to the source,
reverses the list, and animates the ball through every segment. The path
includes the source and destination cells. Because every empty cell has the
same traversal cost, the result is a shortest 4-connected route.

The direction order is not important for correctness. It only decides which of
several equally short routes is chosen. The port uses BFS with the order
north, east, south, west.

## Port implementation

`Game::findPath(fx, fy, tx, ty)`:

1. Bounds-check both cells.
2. The source must contain a movable piece. Fans are immovable.
3. The target must be empty.
4. BFS from the source through empty cells only, using 4-neighbour steps.
5. When the target is reached, walk the parent pointers back and reverse.

`Game::reachableCells` runs the same flood without reconstructing a path. It is
used by the headless self-test and by the random-move simulator.

`Game::move` stores the full path in `MoveAnim`. The renderer interpolates the
piece through every segment, so a corner produces a visible turn rather than a
teleport. The animation duration is `max(0.12s, 0.065s * (pathLength - 1))`.

## Path preview

The original highlights the squares on the shortest path while the mouse is
over a reachable destination. The port draws:

- a light-blue line through the cell centres,
- a brighter core line with a soft halo,
- small dots on intermediate cells,
- two concentric rings on the destination.

The preview is drawn **under** the pieces, so only empty cells show it. If the
hovered cell is empty but unreachable, the port tints it red instead.

## Input

The original supports both input styles:

- click the piece, release, then click the destination;
- press on the piece, drag to the destination, release.

The port implements click/click. Drag support is on the fidelity backlog.

An invalid move plays `error.ogg` and shows the “Invalid Move…” hint. The port
pushes `Event::Invalid`; the UI can play the error sound.

## Tie-breaking and animation details

The original's distance flood is effectively a BFS. The port's BFS is
behaviourally equivalent for unweighted empty cells. The only observable
difference is which of several equal-length routes is chosen.

The ball is animated as a rolling marble. The port adds a small vertical bob
(`sin(pi * segmentFraction) * 1.2px`) to suggest rolling; this is a modern
presentation detail, not a claim about the original sprite animation.

## Verification

`--selftest` validates every reachable source/target pair on the starting
board:

- the path starts at the source and ends at the target;
- every step is orthogonal (`|dx| + |dy| == 1`);
- every intermediate cell is empty.

The same validation is repeated for the random-move simulation in each mode.
