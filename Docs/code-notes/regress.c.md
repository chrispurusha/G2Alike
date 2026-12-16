# tools/regress.c — notes

Offline proof that a change to the sound engine leaves its output bit-identical. Written 2026-12-16 for the engine
optimisations of sound-engine-notes §231, which changed about a hundred functions and none of the sound. `regress`
renders one patch and prints a hash of every output sample; `do-regress-check` builds it twice, from a git ref of
G2AlikeMaths and from its working tree, renders a set of patches in several modes and reports any patch whose hash
moved.

    ./do-regress-check                                  # ../PatchTestFiles against G2AlikeMaths' HEAD
    ./do-regress-check --ref <commit> <folder> ...      # any folders of .pch2 files, any ref

A pass says the change is bit-identical over those patches and those modes, nothing more: the more patches, the more
it says. The factory banks are the widest set to hand.

## 1. What a render plays

Loaded into slot A, the engine offline (`sound_engine_set_offline()`) with a fixed start phase seed, so two renders
of one build agree. Then four silent blocks; a three-note chord at different velocities for half the length; the
first morph group to 0.6 and the bend to +0.3 for the other half; the chord released and a single note at velocity
127 for a quarter; and its release for a half. 128-frame blocks. The hash is FNV-1a over the float bits of both
channels, so any difference in any sample shows, a sign or a last bit included.

## 2. `--frames`

The engine is rebuilt from the patch on every drawn frame in the application and the plug-in
(`sound_engine_update_from_patch()`), and a change can matter only there - §231 stopped republishing an unchanged
snapshot. With `--frames` the rebuild runs every six blocks (16 ms at 48 kHz), and at the halfway point the first
Voice Area module's first dial moves by 37, so the rebuild has a real change to carry. That edit changes the output of
about two patches in three, which is the evidence the path is exercised.

## 3. `--list`

Renders every patch in a file in one process, printing the hash so far and the render time so far after each. Made
for profiling (`sample` on one long run) and for a serial timing: `do-regress-check` runs six patches at a time,
which is quick but makes its times wobble by a percent or two, so a gain worth claiming is timed with one `--list`
run of each build, best of three.

## 4. The worker threaded

`--split` picks the slot's worker: 0 serial, 1 inline (the split's lag, with no thread) and 2 threaded, as the
application runs. Threaded should equal inline exactly; where it does not, the two passes share something the split
does not order. That happened once: factory patch BraBrassNL1 rendered differently run to run until
sound-engine-notes §232 (2026-12-16). So `do-regress-check` compares its five main modes inline, and in its threaded
mode renders the reference again for any patch that differs: if those renders disagree with each other, or one
matches the new build, the patch is listed as UNREPEATABLE and does not fail the check - the reference was racing.
Run the patch under ThreadSanitizer (`-fsanitize=thread` in a copy of `do-regress`) to name the race.
