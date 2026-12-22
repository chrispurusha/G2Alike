# cableChain.c notes

The longer comments from `cableChain.c`, moved here 2026-09-12 so the code reads cleanly. The code points at each as `// notes §k`. Verbatim and in file order; each is titled by what it documents.

## 1. in `cable_chain_disconnect()`

The neighbour that survives as the new parent, and the first child that has to be
reattached to it. With no parent the first child IS the replacement, so the reattach loop
starts one along — the case where an output is spliced out
and its inputs are left chained to each other with no source, hence white.

## 3. in `find_source_undirected()`, used by `cable_chain_find_root()`

An input-to-input link joins two inputs, and WHICH end the patch records as the from-end is just
which connector the drag started at - it carries no signal direction. The parent walk above only
ever steps `to` -> `from`, so a module whose input is joined to a fed input *as the from-end* looked
unconnected: 01 Mini Emulator wires Osc 3's pitch switch that way, and the oscillator sat at a fixed
pitch, audible only in variation 7 where it is the one turned up (CT, 2026-09-20). The same patch
also puts TWO cables on one input - an output's and an input-to-input link's - so even where the
parent walk did resolve, which source it found depended on the order the cables happened to sit in.

So when the parent walk ends on an input rather than an output, this searches the chain as an
UNDIRECTED graph from the original node and takes the first output it reaches. It cannot wander
downstream: it only ever leaves an input, and every cable on an input either comes from an output
or is a link to another input.

The parent walk is still run first and still decides the answer whenever it finds a source, so
nothing that resolved before resolves differently. Its terminal node is also what a genuinely
sourceless chain still returns, because Break sweeps the dead tree from there.

## 4. One look-up of the cable list
The scans take the slot's cable array once (`get_cable_slot(slot, location, 0)`) and walk it directly. Calling
`get_cable_slot()` for each of the 512 entries cost a call and a thread-local read of the current document every
time, and was a third of the sound engine's per-frame rebuild (2026-12-08).

## 5. The cable index while the engine builds
`sound_engine_update_from_patch()` builds each slot's graph three times a frame and resolves every input through
`cable_chain_find_root()`, which scanned all 512 cables at each step, and scanned them again in
`find_source_undirected()` for every unconnected input only to find nothing. Between `cable_chain_index_begin()`
and `_end()` the first look-up of a cable list builds, in one pass, the lowest active cable ending at each input
(the one the scan would have found first) and whether each input is either end of any active cable; an input
that is not cannot reach a source, so the undirected search is skipped. Answers are the scan's own, by
construction: an index whose cables do not fit its tables (module index 128 and up, 13 connectors and up) is
not used. It is thread-local and lives only for one update, so nothing has to invalidate it; the cables must
hold still in between, which a build already assumes. 412 real patches and the 32 test patches rendered
byte-identical before and after; the rebuild fell from 0.56-0.77 ms to 0.24 ms for one heavy patch and from
1.33 to 0.32 ms for four slots. The index also holds where the last active cable is, so the undirected
search, still needed for an input cabled only to other inputs, stops there instead of scanning all 512 each step.
