# Original movement / pathfinding

Arcade Lines does **not** restrict a move to a straight line. A selected piece
can roll to any empty cell that is reachable through a connected region of
empty cells, turning corners as needed. While a piece is selected, hovering an
empty cell draws the route in light blue.

## What the original binary does

The relevant code is in the `FivepClones` board classes:

- `TAbstractBoard::Flood` and `TAbstractBoard::RecursiveFlood`
  - start from the selected piece's board field
  - recursively visit neighbouring fields
  - only empty/regular fields are floodable
  - the selected field itself is occupied, so the flood starts there and
    expands into the surrounding empty region
- `TAbstractBoardField::AddNeighbourMoveDistance`
  - propagates move distances through neighbouring fields
  - asserts that a newly found distance is not greater than a previously known
    one (a Dijkstra-style relaxation)
- `TAbstractBoard::DistanceVectorPair`
  - stores the distance/parent information used to reconstruct a route
- `TBall::Move`
  - requires the target field and the source field to be flooded
  - follows `NextShortestPathPoint` to walk the shortest route
  - animates the ball along that route

The board is a square grid, and the flood directions are the four orthogonal
directions (north/east/south/west). Diagonals are never used as movement steps.

## Port implementation

`Game::findPath` is a breadth-first search over 4-connected empty cells:

1. The source must contain a movable piece (fans are immovable).
2. The destination must be empty.
3. BFS starts at the source and expands through empty cells only.
4. The first time the destination is reached, the parent pointers are followed
   back to the source and reversed.
5. The resulting path includes both the source and destination cells.

`Game::reachableCells` performs the same flood without reconstructing a path,
and is used by the headless self-test and random-move simulator.

`Game::move` stores the full path in `MoveAnim` and the renderer interpolates
the piece through every segment, including corners. `drawMovePath` draws the
light-blue route preview, including a destination ring and intermediate dots.

Because every empty cell has the same traversal cost, BFS produces the same
shortest route as the original distance-propagation algorithm. If multiple
shortest routes exist, the exact choice may differ, but the move is equivalent.
