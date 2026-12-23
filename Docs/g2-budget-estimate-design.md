# Will this patch fit on the G2? - design note

Living design note for estimating a patch's DSP budget on the instrument and WARNING when it is over -
never limiting the sound engine to match (todo.md, CT 2026-09-27). Step 0 built (2026-09-27); the offline estimate is not.

## What the instrument does (2026-09-27)

**Resources.** A patch has a resource record per area (Voice area, FX area, and
a third context) and shows each as a percentage of one DSP's capacity. The record holds, per module:

| resource | fields | capacity (one DSP) |
|---|---|---|
| Cycles | audio-rate cycles + 0.25 x control-rate cycles | 1 371 per 96 kHz sample (~131.6 MHz) |
| X memory | audio-rate words + control-rate words | 4 336 |
| Y memory | audio + control | 2 992 |
| P (program) memory | audio + control | 6 498 |
| Zero page | one count | 128 |
| RAM, Q, R | integer counts (delay memory etc.) | not yet known |

Control-rate stages run at 24 kHz, which is why their cycles weigh a quarter; up-rating a module moves its
control-rate figures into the audio-rate ones. Every cable adds 3 cycles to its area. The "critical
resource" is whichever percentage is highest. The dialog calls these "Resources Used (PVA/CVA in %)" -
per-voice and common Voice-area load.

**Per-part costs.** Each DSP stage has a size record: cycles, a flags word, X words, Y words, P words, and
two more. For example, ValSw's part is 9 cycles, X 2, Y 2, P 10, and Glide's main part 14 cycles,
X 2, Y 6, P 15.

**Voice placement.** The synth places voices across its DSPs with these records (a voice
placer that pre-allocates voices slot by slot and compares load sizes). This is what decides the voice
count the G2 reports, e.g. "15 (16)".

**The instrument reports its own load.** The protocol carries the DSP's current load (the editor
requests it and the synth streams it back) - the "reported" figure to set
beside an estimate.

## Open

1. ~~The per-module record~~ - ANSWERED 2026-12-23 for cycles and zero page: G2AlikeMaths `engine/voiceBudget.h` holds each
   module's, plain and up-rated, with what each cabled input adds (sound-engine-notes §238). X, Y and P are not in it.
2. **RAM / Q / R capacities** and the third context.
3. ~~The voice placer~~ - ANSWERED 2026-12-23, `budget_assigned_voices()`: as many whole voices on each DSP as its cycles and
   zero page hold, the FX area on one of them; eleven of eleven counts exact on a G2 with the expansion (8 DSPs; 4 without).
   One slot alone: how several slots share the DSPs is not worked out.
4. ~~The reported load message~~ - ALREADY RECEIVED: `parse_resources_used()` (usbComms.c) reads the
   G2's per-location record (red/blue cycles, zero page, X/Y/P for both rates, RAM, Q, R) into
   `gResourceAlloc`, with the same formula and capacities as above. With a G2 connected the warning
   needs no estimate at all.

## Plan

0. DONE 2026-09-27 - with a G2 connected, the top bar's four resource figures (the G2's own, already
   shown) turn red at 100%, as the voice count already does when fewer voices are assigned than asked.
1. Offline and in the plug-in, an estimate: settle (1) against the G2's reports - build patches over
   the backdoor, read `gResourceAlloc`, compare with the per-part sums.
2. Port the resource record and percentages as a pure function over the patch database, with a test
   over the stage patches.
3. The voice placer is in the engine (2026-12-23, used only for patches that sound at rest); next show assigned voices and the critical resource in the top bar, in
   warning colour when over 100% or when fewer voices fit than the patch asks for.
