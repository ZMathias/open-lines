# Arcade Lines 1.81 — Reverse-Engineering Notebook

This directory is the open-source companion to the port. It records what the
original Windows binary actually does, with addresses, class names, and the
reasoning behind each behaviour that the port reproduces.

The goal is not to ship the original game. It is to make the reimplementation
auditable: every non-obvious rule in `src/game.cpp` should have a matching note
here, and every note should point at a named function or vtable in the Ghidra
database.

## Target

| Item | Value |
| --- | --- |
| Executable | `Arcade Lines.exe` (unpacked original analyzed as `Arcade Lines.original.exe`, SHA-256 `c0cb18a5c194ee97b9d1c9a2ad7d9b6dce3799aa9e6123c3bc08bfc92c8bacfe`) |
| Version | 1.81 |
| Compiler | Borland C++ Builder 4 (`x86:LE:32:default`, `borlandcpp`) |
| Image base | `0x00400000` |
| Ghidra project | `/home/archvm/workspace/arcadelines.gpr` + `/home/archvm/workspace/arcadelines.rep` |
| Symbol definition file | [symbols.json](symbols.json) (`112` functions, `14` vtables) |
| Code size | `8,231` local functions in Ghidra (`arcadelines.rep`); `8,703` procedures / `13,702` defined strings in REA `binary_overview` |

The binary keeps Borland RTTI records in the code segment. A class record is
30 bytes before its name string, and the vtable points back to the record at
`vtable - 0x0c`. This is why the class names below can be recovered even though
the executable has no exported symbols.

## Chapters

1. [Binary map and class catalogue](00-binary-map.md)
2. [File formats and asset pipeline](01-file-formats.md)
3. [Board, movement, and pathfinding](02-board-and-movement.md)
4. [Balls and special pieces](03-balls-and-specials.md)
5. [Scoring, combos, and time bonuses](04-scoring-and-combo.md)
6. [Spawning, probabilities, and the schedule](05-spawning.md)
7. [UI composition and audio](06-ui-and-audio.md)
8. [Open questions and verification backlog](07-open-questions.md)
9. [Live oracle: verified 1.81 behaviour](08-live-oracle.md)
10. [Session handoff and recovery](09-session-handoff.md)
11. [Resolved defects and investigation record](10-open-issues.md)

## Ghidra naming convention

The persisted database uses readable names instead of `FUN_004xxxxx`. The
convention is `Class__Method` for functions and `Class__vtable` for vtables.
Ghidra's style checker warns about the double underscore; that warning is
intentional, because it keeps the class boundary visible in the decompiler and
matches the notes in this book.

### Renamed functions (112 in `symbols.json`)

| Address | Name | Meaning |
| --- | --- | --- |
| `0x004153b8` | `TBall__Move` | Move ball along shortest flooded path; vtable `+0x2c` |
| `0x00417df4` | `TColoredBall__FitsTogetherWith` | Color/two-color row matching; vtable `+0x44` |
| `0x00417fa4` | `TAbstractJoker__FitsTogetherWith` | Wildcard row matching; vtable `+0x44` |
| `0x004188f0` | `TPaintBucketJoker__Dissolve` | Repaint 5x5 area, cascade row checks, play `splash.ogg`; vtable `+0x48` |
| `0x00419720` | `TDynamiteBarJoker__Dissolve` | Mark most frequent row color for fireball explosion; vtable `+0x48` |
| `0x0041979c` | `TPaintBucketJoker__RepaintNeighbors` | Repaint Chebyshev-2 neighbors with `randomBallColor` |
| `0x00419acc` | `TBall__BlowToField` | Start `TMovingMotor` (`pushmotor`) slide for fan-blown ball |
| `0x00419e3c` | `TMagnetJoker__ProcessAction` | Unused magnet per-turn stub returning 0; vtable `+0x50` |
| `0x00419e44` | `THourGlassJoker__Dissolve` | Add 15s and play `hourglass.ogg`; vtable `+0x48` |
| `0x00419f90` | `TPropellerJoker__ProcessAction` | Per-turn fan blow via `TAbstractBoardField__NextAxis` + `fan.ogg`; vtable `+0x50`, NOT `+0x48` |
| `0x0041afe0` | `TTwoColorBall__TriggerHint` | Offer hint for two-color ball; vtable `+0x4c` |
| `0x0041b06c` | `TSimpleJoker__TriggerHint` | Offer hint for joker; vtable `+0x4c` |
| `0x0041b0f8` | `TPaintBucketJoker__TriggerHint` | Offer hint for paint bucket; vtable `+0x4c` |
| `0x0041b184` | `TDynamiteBarJoker__TriggerHint` | Offer hint for dynamite; vtable `+0x4c` |
| `0x0041b210` | `TPropellerJoker__TriggerHint` | Offer hint for propeller; vtable `+0x4c` |
| `0x0041b29c` | `THourGlassJoker__TriggerHint` | Offer hint for hourglass; vtable `+0x4c` |
| `0x0041b328` | `TMultiplicatorJoker__TriggerHint` | Offer hint for multiplier; vtable `+0x4c` |
| `0x0041b3b4` | `TMagnetJoker__TriggerHint` | Offer hint for magnet; vtable `+0x4c` |
| `0x0041b440` | `TBall__GetMaxInstancesOnBoard` | Default max instances on board = 10000; vtable `+0x54` |
| `0x0041bea4` | `TBall__IsMovable` | Default movable = 1; vtable `+0x24` |
| `0x0041bec4` | `TColoredBall__IsJoker` | Returns 0; vtable `+0x30` |
| `0x0041bed4` | `TColoredBall__IsColored` | Returns 1; vtable `+0x38` |
| `0x0041bee4` | `TBall__GetScoreMultiplier` | Default multiplier = 1; vtable `+0x40` |
| `0x0041bef0` | `TBall__DissolveNoop` | No-op dissolve used by regular/two-color/joker/mult/propeller/magnet; vtable `+0x48` |
| `0x0041bef8` | `TBall__TriggerHintNoop` | No-op hint trigger; vtable `+0x4c` |
| `0x0041bf00` | `TBall__ProcessActionNoop` | Default per-turn action returning 0; vtable `+0x50` |
| `0x0041c0f8` | `TAbstractJoker__IsColored` | Returns 0; vtable `+0x38` |
| `0x00423594` | `TAbstractBoardField__AddNeighbourMoveDistance` | Orthogonal flood distance relaxation |
| `0x00425234` | `TAbstractBoardField__NextAxis` | Calls topology `+0x18`; iterates 4 orthogonal directions (`0->4->1->5->-1`) |
| `0x00425254` | `TAbstractBoardField__NextDirection` | Calls topology `+0x1c`; iterates 4 line axes (`0..3`) |
| `0x00425b00` | `TAbstractBoardField__GetNeighbourField` | Return neighbor field in given direction |
| `0x00425f24` | `TRegularBoardField__Constructor` | Board grid field constructor |
| `0x00425ff4` | `TAbstractBoardField_TSquareState__NextAxis` | Orthogonal step: `-1->0->4->1->5->-1` |
| `0x00426088` | `TAbstractBoardField_TSquareState__NextDirection` | Direction step: `-1..2 -> +1 else -1` |
| `0x00430504` | `TFivepGame__GetIntSetting` | Read integer game/level configuration setting |
| `0x00492780` | `TFivepGame__Constructor` | Main game session constructor |
| `0x0049d10c` | `TFivepGame__SetGraphicsSize` | Switch Small/Medium/Big skin |
| `0x0049d408` | `TFivepGame__Destructor` | Main game session destructor |
| `0x0049d948` | `TFivepGame__StepTurnState` | Turn state machine states 0..8 driving clears, propellers, spawns, `EndMove` |
| `0x0049e2d0` | `TFivepGame__DragMove` | Mouse drag move; resets click counter, enters state 8, plays `error.ogg` on invalid; vtable `+0x24` |
| `0x0049e754` | `TFivepGame__ClickMove` | Two-click move; offers hint 9 at 15 clicks, `error.ogg` + hint 27 on invalid |
| `0x0049f788` | `TFivepGame__StartNewGame` | Reset board, place start balls, refill preview, enter state 1 |
| `0x0049feb4` | `TFivepGame__OpenHighScores` | Configure `THighScoreForm` handlers and URLs |
| `0x004a1238` | `TFivepGame__OnTimerTick` | 1 Hz tick: time countdown, `timeout.ogg` for `<11s`, idle random particle glint, state watchdog |
| `0x004a2194` | `TFivepGame__ShowTrialNagIfUnregistered` | Show trial reminder/confirmation if unregistered |
| `0x004a2348` | `TFivepGame__SaveLastGame` | Write checksummed `lastgame.txt` |
| `0x004a2610` | `TFivepGame__LoadLastGame` | Read and resume `lastgame.txt` |
| `0x004a2a7c` | `TFivepGame__ResolveDissolveAndScore` | Dissolve rows, play `explode.ogg` OR `plop_away.ogg`, `combo.ogg`, 600pt `TPersonalLetter`, combo2 hint, `(delta/combo)x<combo>` popup |
| `0x004a3b24` | `TFivepGame__ProcessPropellers` | Iterate board balls calling vtable `+0x50`; yields per blown ball |
| `0x004aa158` | `TFivepGame__SetState` | Transition turn state; triggers `InjectBalls` if idle on empty board |
| `0x004aa360` | `TFivepGame__InjectBalls` | Near-full throttle, inject preview queue, refill, play `plop.ogg` |
| `0x004aecc0` | `TSettings__GetIntValue` | Read integer value from persistent settings |
| `0x004b2a90` | `TPreviewBallBuffer__InjectPreview` | Drop queued preview balls onto random empty cells |
| `0x004b2d5c` | `TPreviewBallBuffer__Refill` | Generate preview balls (special hints fire on `InjectPreview`) |
| `0x004bdcdc` | `TBallFactory__AddAvailableBall` | Register weighted ball template |
| `0x004be7c0` | `TBallFactory__CreateNewBall` | Weighted LCG roll with `do-while` board cap (vtable `+0x54`) & trial check rejection |
| `0x004c0340` | `TFivepStatistics__EndMove` | Increment move count; if no clear this move & `combo>1` record `comboHist[combo]` and reset combo |
| `0x004c03f8` | `TFivepStatistics__EndGame` | Finalize end-of-game statistics and combo flush |
| `0x004c06a4` | `TFivepStatistics__Reset` | Reset all game statistics |
| `0x004c07d4` | `TFivepStatistics__GetScore` | Return current score |
| `0x004c07e4` | `TFivepStatistics__Constructor` | Initialize statistics maps and counters |
| `0x004c0bd4` | `TFivepStatistics__RecordRowLengths` | Set `comboClearedThisMove=1` and increment `rowLengthHist` map |
| `0x004c17f0` | `TFivepStatistics__GetTotalMoves` | Return total moves (`+0x1d8`) |
| `0x004c1c44` | `TDissolvedStructure__GetMaxMultiplier` | Return highest multiplier in row |
| `0x004c1f60` | `TDissolvedStructure__GetMostFrequentColor` | Count colored & two-color components to choose dynamite color |
| `0x004c2068` | `TFivepStatisticsContainer__Destructor` | Free game/all-time statistics |
| `0x004c2664` | `TFivepStatisticsContainer__AddDissolvedStructure` | Add dissolved structure and bump combo |
| `0x004c3428` | `TFivepStatisticsContainer__GetDissolvedStructure` | Index dissolved structure list |
| `0x004c3570` | `TFivepStatisticsContainer__HasDynamite` | Return 1 if dissolved batch contains dynamite |
| `0x004c4180` | `TFivepBlitAnimatorFactory__CreateSimpleColoredBallBlitter` | Create regular ball blitter |
| `0x004c6f08` | `TFivepBlitAnimatorFactory__CreateSimpleJokerBlitter` | Create joker blitter |
| `0x004c8570` | `TFivepBlitAnimatorFactory__CreateHourGlassBlitter` | Create hourglass blitter |
| `0x004c9bd8` | `TFivepBlitAnimatorFactory__CreatePaintBucketBlitter` | Create paint bucket blitter |
| `0x004cb240` | `TFivepBlitAnimatorFactory__CreateDynamiteBlitter` | Create dynamite blitter |
| `0x004cc8a8` | `TFivepBlitAnimatorFactory__CreateMagnetBlitter` | Create magnet blitter |
| `0x004cdf10` | `TFivepBlitAnimatorFactory__CreatePropellerBlitter` | Create propeller blitter |
| `0x004cfc0c` | `TFivepBlitAnimatorFactory__CreateMultiplicatorBlitter` | Create multiplier blitter |
| `0x004d98b0` | `TSaveFile__WriteChecksummed` | Write `lastgame.txt` with checksum |
| `0x004d9e0c` | `TSaveFile__ReadChecksummed` | Read and verify `lastgame.txt` checksum |
| `0x004df49c` | `TAbstractJoker__IsJoker` | Returns 1; vtable `+0x30` |
| `0x004df61c` | `TPropellerJoker__IsMovable` | Returns 0 (immovable); vtable `+0x24` |
| `0x004df624` | `TPropellerJoker__GetMaxInstancesOnBoard` | Returns 2 (board cap for fans); vtable `+0x54` |
| `0x004df978` | `TMultiplicatorJoker__GetScoreMultiplier` | Return 3/6/9 multiplier; vtable `+0x40` |
| `0x004e019c` | `TBallList__GetTemplateByHandle` | Lookup ball template by factory handle |
| `0x004e17d4` | `TBallList__GetRandomFreeHandle` | Select random free handle from ball list |
| `0x004e4188` | `TFivepLevel__AdvanceSpawnSchedule` | Step `increaseNMoves`/`stepsBallInc` schedule |
| `0x004e4200` | `TFivepLevel__ResetSpawnSchedule` | Reset spawn schedule to start values |
| `0x004e4314` | `TFivepLevel__GetMinimumRowSize` | Return minimum row length |
| `0x004e4324` | `TFivepLevel__IsTimeBased` | Return time-based flag |
| `0x004e436c` | `TFivepLevel__AddTime` | Add seconds to `timeLeft` (`+0x16c`) |
| `0x004e55c8` | `TLevelContainer__LoadLevels` | Load encrypted `.fpl`/`.fpt` level files |
| `0x004e69b8` | `TLevelContainer__Constructor` | Construct level container |
| `0x004e7334` | `TFivepLevel__Constructor` | Default level and factory values |
| `0x004e75f0` | `TFivepLevel__PopulateSelectionDialog` | Populate `TLevelDisplayFrame` controls from `TFivepLevel` |
| `0x004e76d8` | `TFivepLevel__ApplySelectionDialog` | Read `TLevelDisplayFrame` controls into `TFivepLevel` |
| `0x004e77c4` | `TFivepLevel__InitializeBallFactory` | Build weighted ball factory table |
| `0x004e8268` | `TFivepLevel__RandomBallColor` | `rand() % (regularColors - 1)` for paint bucket |
| `0x004eab54` | `TFivepStatistics__UpdateScore` | Compute move score, combo multiplier, and time bonuses |
| `0x004eafc8` | `TFivepStatistics__PopulateStatisticsForm` | Populate `TFivepStatisticsForm` labels and `TChart` series (with `' x'` combo labels) |
| `0x00505730` | `TRegistrationForm__OnSubmitClick` | Handle registration dialog submission |
| `0x00514878` | `TAbstractBoard__ContainsBallHandle` | Check whether board contains given ball handle |
| `0x00515c04` | `TAbstractBoard__DeserializeChildObject` | Deserialize child board object by class name |
| `0x00517224` | `TAbstractBoard__Flood` | Start orthogonal BFS/flood distance fill |
| `0x00517278` | `TAbstractBoard__RecursiveFlood` | Recursive orthogonal flood |
| `0x0051731c` | `TAbstractBoard__SearchAndDissolveRow` | Scan lines from ball, dissolve runs, call `+0x48` |
| `0x00517ed8` | `TAbstractBoard__DissolveAndCollectBall` | Recursively collect matching run in one direction |
| `0x00518108` | `TAbstractBoard__IsBoardFull` | Return 1 if no empty or dissolving cells remain |
| `0x005181d8` | `TAbstractBoard__ExplodeColor` | Mark every ball containing target color for explosion |
| `0x00518464` | `TAbstractBoard__GetNextBallHandle` | Iterate active ball handles on the board |
| `0x00519680` | `TAbstractBoard__CountMatchingInstances` | Count board balls matching template class name for spawn cap |
| `0x0051dd74` | `THintManager__OfferHint` | Trigger hint cloud offer for given hint ID |

### Labelled vtables (14 in `symbols.json`)

| Address | Label |
| --- | --- |
| `0x00698310` | `TSimpleColoredBall__vtable` |
| `0x00698268` | `TTwoColorBall__vtable` |
| `0x006981c4` | `TSimpleJoker__vtable` |
| `0x00698128` | `TAbstractJoker__vtable` |
| `0x00698084` | `TPaintBucketJoker__vtable` |
| `0x00697fe0` | `TDynamiteBarJoker__vtable` |
| `0x00697f3c` | `TMultiplicatorJoker__vtable` |
| `0x00697e98` | `TMagnetJoker__vtable` |
| `0x00697df4` | `TPropellerJoker__vtable` |
| `0x00697d50` | `THourGlassJoker__vtable` |
| `0x0069cfb0` | `TFivepLevel__vtable` |
| `0x0067d720` | `TFivepBlitAnimatorFactory__vtable` |
| `0x00647de4` | `TRegularBoardField__vtable` |
| `0x0064a31c` | `TAbstractBoardField_TSquareState__vtable` |

## Persisted analysis artifacts and rebuilding

1. The canonical symbol definitions live in [symbols.json](symbols.json)
   (`111` functions, `14` vtables), applied by
   [`tools/ApplyArcadeLinesSymbols.java`](../../tools/ApplyArcadeLinesSymbols.java).
2. The persisted Ghidra 12.1.4 project lives at
   `/home/archvm/workspace/arcadelines.gpr` + `/home/archvm/workspace/arcadelines.rep`,
   built from `/home/archvm/opt/arcade/game/Arcade Lines.original.exe` via:

   ```bash
   JAVA_HOME=/usr/lib/jvm/java-27-openjdk \
     /home/archvm/ghidra121/support/analyzeHeadless \
     /home/archvm/workspace arcadelines \
     -import "/home/archvm/opt/arcade/game/Arcade Lines.original.exe" \
     -scriptPath /home/archvm/workspace/arcade-lines-port/tools \
     -postScript ApplyArcadeLinesSymbols.java /home/archvm/workspace/arcade-lines-port/docs/re/symbols.json
   ```

3. Note on REA `.snapshot` files: under REA 6.8.0, metadata mutations
   (`annotate_native_function`) invalidate immutable snapshot export
   (`evidence_integrity_mismatch`), and `0x00417fa4` is not auto-created as a
   function entry in an un-scripted REA import, so an annotated `.snapshot`
   cannot be exported via `close_binary`. Use `/home/archvm/workspace/arcadelines.rep`
   with `ApplyArcadeLinesSymbols.java` for persisted Ghidra symbols, or
   `export_evidence_bundle` inside interactive REA sessions.
4. The RTTI records can be re-derived by searching for the class-name strings
   and subtracting `0x30`; the vtable is the dword at `record + 0x28` when the
   record is reached from a vtable's `-0x0c` slot.

The `.fpl` decryption and `.als` parsing are independent of Ghidra and are
documented in [01-file-formats.md](01-file-formats.md).
