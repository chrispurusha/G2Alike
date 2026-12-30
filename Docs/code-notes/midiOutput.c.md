# midiOutput.c notes

The longer comments for `midiOutput.c`. The code points at each as `// notes §k`.

## 1. The sender thread (2026-12-30)

What the patch's MIDI modules send when the application's own sound engine plays it (sound-engine-notes §251). The audio thread must not call a MIDI driver, so a thread of its own looks every millisecond and sends
what has gathered, a buffer late at most. It runs only while a destination is chosen. None is the default: a connected G2 sends the same messages from its own socket, and a destination that comes back in as a MIDI
input would loop. The choice is kept by name; one that is not plugged in is looked for once a second. Stopping, or choosing another, releases the notes still held.
