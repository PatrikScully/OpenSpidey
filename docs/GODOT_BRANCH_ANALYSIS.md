# Godot branch analysis (2026-12-09)

What the unmerged Godot siblings contain, and how they could be merged into
`godot-rewrite`. Nothing here deletes a branch; the unmerged refs stay.

## The family

All Godot work descends from the 10-13 checkpoint `1c2d8a7a`
(`checkpoint/godot-rewrite-2026-10-13`, an ancestor of `godot-rewrite`). Off
that base three lines exist:

| Line | Ref | Files changed vs base | State |
|------|-----|----------------------|-------|
| O, the verified line | `godot-rewrite` (was `checkpoint/godot-rewrite-2026-10-14-afternoon`) | 723 | active, gates pass, Dec 2026 |
| A, the saved checkpoint | `checkpoint/godot-rewrite-2026-10-14` @ `a80e17b8` | 161 | sibling snapshot, Oct 2026 |
| B, the parallel baseline | `par/actors` … `par/translucency` (all six at `57221d2f`) | 198 | sibling snapshot, Oct 2026 |

A and B are two snapshots of the same parallel line, 48 files apart (2136
insertions, 44 deletions from A to B, 39 of them in `modern/`). B carries four
touched files more than A. Neither is an ancestor of O, and neither tree appears
anywhere in O's history.

## What the siblings add over O

Compared against the merge base, the checkpoint touches 161 files: 114 that O
also changed and 47 that O never touched. The parallel baseline adds four more
(51 unique files). The O-untouched files are edits to files O still holds at
their 10-13 state, for example:

- `Scripts/Actors/GodotActorPlayerScriptCommands.cs`, `GodotActorPlayerScriptHost.cs`,
  `GodotActorSpeechCommands.cs`, `GodotActorRegistry.cs`, `GodotControlActor.cs`,
  `GodotHostageActor.cs`, `GodotPlatformActor.cs`, `GodotThugActor.cs`,
  `GodotThugScriptCommands.cs`, `GodotLevelObjectRuntime.cs`
- `Scripts/Actors/GodotScorpionEncounterModel.cs`, `GodotScorpionEncounterResources.cs`,
  `GodotScorpionTailModel.cs`
- `Scripts/Audio/GodotSpeechPlayer.cs`, `Scripts/Effects/GodotJonahFootprintShadow.cs`,
  `Scripts/Gameplay/GameSessionState.cs`, `GodotMissionLevelTransitions.cs`,
  `GodotMissionLibraries.cs`, `GodotScorpionApproachModule.cs`, `LevelSession.cs`,
  `StoryLevelSession.cs`, `StoryLevelSession.Player.cs`,
  `Scripts/Import/ImportedAnimatedModel.cs`, `PsxMaterialLibrary.cs`,
  `Scripts/Player/GodotPlayer.cs`

So this is not missing features under new names; O has its own versions of all
of these. It is a second, older implementation of the same subsystems.

## Conflict surface

`git merge-tree` against `godot-rewrite`:

- A (`a80e17b8`): 81 conflicting files.
- B (`57221d2f`): 92 conflicting files, including add/add conflicts inside
  `OpenSpidey.Core/Actors/Scorpion` where both lines wrote different versions of
  the same new files.

Concentrations: `Scripts/Actors` (12+), `Core/Actors/Scorpion` (9), `Scripts/Player`
(7), `Scripts/Gameplay` (7), `OpenSpidey.Tests` (3+).

## Why a mechanical merge is risky

1. The sibling code is Oct-era. O moved on for two months (story transitions,
   checkpoint reload, pause menu, boss FX, campaign completion). Oct APIs no
   longer match Dec APIs in the touched subsystems, so even the clean 47 files
   will not compile as-is.
2. The add/add conflicts mean both lines invented the same files independently;
   there is no "theirs is newer" rule that produces a correct result.
3. O is the line the gates and the resume docs verify. A bad resolution silently
   regresses verified behaviour.

## Merge options

1. **Hand merge on a scratch branch (recommended).** Branch
   `godot-rewrite-merge-parallel` from `godot-rewrite`, merge B (it subsumes A),
   and resolve with a written policy per category:
   - O-untouched files (51): take the sibling side as the starting point, then
     re-apply whatever O's later subsystem work requires to compile; compile and
     gate after each subsystem (Actors, then Scorpion, then Gameplay/Import).
   - Both-changed files (81/92 conflicts): keep O's version as the base and
     re-apply only the sibling intent that is a genuine improvement, checked
     against `docs/CHECKPOINT_2026-10-14.md` for what was verified there.
   - Never merge with `-X ours` or `-X theirs`; both discard half the work.
   Gate after the merge: `tools/modern.py build`, `test`, `pause-smoke`,
   `story-smoke`, `shell-smoke`. Only fast-forward `godot-rewrite` when all pass.
2. **Reference-only re-port (safest, slowest).** Keep A and B as archives and
   re-port the specific behaviours O lacks by hand, leaf first, the way the
   rest of the project works. Nothing regresses; the sibling lines stay unread.
3. **Do nothing.** Keep the branches as snapshots. O stays the single source of
   truth and the Oct work stays available for later reference.

Option 1 recovers the parallel line's work but costs a large manual resolution
and carries regression risk. Option 2 costs time and loses nothing. Option 3 is
what the repo does today.

## Current state

- `godot-rewrite` is the single Godot branch, pushed, gates green.
- 113 fully-merged branches and their redundant worktrees were deleted earlier
  this session; unmerged branches, including A, B and `wip/web-swing`, are kept.
- No merge from A or B has been attempted on `godot-rewrite`.
