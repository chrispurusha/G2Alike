# labelPlacement.c

## 1. One rule for every socket's label (2026-12-30, CT: "what we have is legacy left-over", then "Apply the rule")

Each socket's row in `connectorLocationList` used to say where its label went, set by hand per socket, so like faces differed
and a change to the sockets (the level rings) put labels under them. The rows no longer say; this file works it out from what is on
the face:

- **Over the socket, centred**, wherever that is clear.
- **Beside it** where labelled sockets are stacked closer than `STACK_PITCH`, or where over it something is in the way or the
  name is. On its left; on its right for a socket at the face's left edge; the other side if that one is clearer.
- **Under it** when neither fits: a row of sockets along the top of a face (4-Out, SeqNote's RecVal and RecEnable).
- **A row is treated alike.** Sockets within `ROW_REACH` of one another at about the same height take the place that covers least
  in total, over first. A zigzag of two half-rows (Sw8-1) is one row.

"Clear" is measured: every dial with its two lines of text, button, LED, meter, graph, heading, socket and ring, the name's band
(`module-layout-rules.md` rule 16), and the labels already placed. Text is taken as a tenth wider than at full size, because it
stops shrinking at a small zoom.

A face is worked out once, the first time its module is drawn. A label keeps its place whether a ring shows or not.

Checked on all 98 modules with a labelled socket: 355 labels, none covering anything. A new module needs nothing said; if a
label lands badly, the face is too tight there, so move the socket and not the label.
