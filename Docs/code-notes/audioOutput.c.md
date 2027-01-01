# audioOutput.c notes

The longer comments from `audioOutput.c`, moved here 2026-09-12 so the code reads cleanly. The code points at each as `// notes §k`. Verbatim and in file order; each is titled by what it documents.

## 1. `OUTPUT_CHANNELS`

A HAL output AudioUnit rather than the default-output one. The difference is the whole point: the
default-output unit always follows the system's chosen device and cannot be pointed anywhere else,
while the HAL unit takes a device and a channel map — which is what allows the engine to be sent
to, say, outputs 29/30 of an interface while the system carries on using the built-in speakers.
See audioOutput.h.

## 2. `gLevelDb`

The engine's output attenuation, in dB and never positive. Kept here with the other output
settings rather than in the engine, because this is where the preferences plumbing already lives
and where the rest of the audio path's remembered state is read at startup. The engine holds the
working value; this owns the persistence.

## 3. in `audio_output_load_settings()`

Left and right used to be one "first channel of a pair" setting. Carry an old one over rather
than dropping someone back to outputs 1/2 without explanation.
Read the level before anything can make a noise, and push it into the engine — the engine has
no preference of its own, so without this a remembered attenuation would be forgotten.

## 4. in `audio_output_start()`

Route our stereo pair to the chosen output channels. The map has one entry per DEVICE channel
saying which of our two it takes, or -1 for silence — so sending to outputs 29 and 30 means a
map of -1s with 0 and 1 at positions 28 and 29. Without this the audio always lands on the
device's first pair, whatever the interface.

## 4. the sample-rate listener

THE DEVICE'S RATE CAN CHANGE UNDER A RUNNING UNIT - Audio MIDI Setup, or another application
opening the device first and setting it. The rate was read once from the unit's stream format at
`audio_output_start()` and handed to the engine there, and nothing watched it afterwards, so the
engine went on rendering at the old rate: everything plays at the wrong speed, the device asks for
frames at a rate the engine is not producing them for, and since notes §29a the rate also decides
the oversampling factor, so it is doing the wrong AMOUNT of work as well.

`kAudioDevicePropertyNominalSampleRate` is now listened for on the selected device. The listener
**only raises a flag and wakes the loop**. It runs on a HAL thread, and neither of the two obvious
things can be done there: re-opening the unit would tear down the callback that may be running, and
rebuilding the decimators would race the audio thread reading them. `audio_output_poll_rate_change()`
does the work from the render loop, and does it by re-opening the output rather than patching the
rate in behind it - the open is what re-reads the format, tells the engine and rebuilds what
depends on it.

One owning thread, others post - the same rule the USB thread's wake follows.

## 5. the overload counter

**`kAudioDeviceProcessorOverload` is CoreAudio's own verdict on whether we missed the deadline**,
and nothing in this project was listening for it. That left no way to tell the engine being late
apart from the device glitching for its own reasons - which matters, because every measurement of
the render time says it is NOT the engine: at 256 frames and 48 kHz the worst block is under a
third of the budget with the whole voice area sounding.

The idea is JUCE's - its CoreAudio device counts the same notification as `xruns` - and so is the
rest of the watched set. Read it for the mechanism; the code here is ours.

The listener watches four selectors on the device. One counts, three restart:

| selector | what it means |
|---|---|
| `kAudioDeviceProcessorOverload` | an IO cycle overran - counted, nothing else |
| `kAudioDevicePropertyNominalSampleRate` | §4 |
| `kAudioDevicePropertyBufferFrameSize` | the buffer changed under us, same problem as the rate |
| `kAudioDevicePropertyStreamFormat` | likewise - the format we opened with is not the one running |

The count is zeroed when the output opens, so it is always "overruns since this device was opened".
`SNDSTATUS` reports it with the rate and the buffer size, because the sound engine cannot: it is
deliberately platform-free and knows nothing about CoreAudio.


## 6. The render thread's policy (`sample_render_thread_policy()`)

macOS puts a thread with a time-constraint policy on a performance core and leaves an ordinary one to the scheduler, so a
callback using a third of its budget can still overrun if the thread is not real-time. Its QoS class and whether it has
that policy are read once, on the first callback (`thread_policy_get()` is a system call), and `SNDSTATUS` reports them:
"not sampled" before then.

## 7. Render ahead (`ahead_start()`, `ahead_read()`)

Optional, off by default: Settings > Audio > Render Ahead, 5, 10 or 20 ms (preference
`audioRenderAheadMs`). A real-time thread of ours renders the engine into a ring in 128-frame pieces and
keeps that many milliseconds rendered beyond what the callback has taken; the callback only copies out.
One slow block - a note-on, a patch change, the machine doing something else - is then absorbed by what is
already in the ring instead of breaking the output, where without it the same block misses the deadline.

It cannot help an engine slower than real time on average: the ring just drains. And it makes everything
later by the amount chosen, keys and knobs alike, so it is a setting for heavy patches on slower machines
(the Intel MacBooks), not a default. A shortfall is not waited for: the callback plays what there is,
silence for the rest, and counts it (`audio_output_render_ahead_underruns()`). The plug-in has none of
this - the host owns its buffer.

**Put right 2027-01-01, after it glitched on an Intel Mac.** The amount chosen was the whole of what the ring held, the callback's
own block included: with a 512-frame buffer, 5 and 10 ms were less than one block and every callback came up short, on any Mac.
It is now the device's block and the amount on top. The thread also rendered with denormals on, which the device's own thread does
not (sound-engine-notes §254), and told the system it needed a 64-frame piece's time when it fills a whole block at once.
The device waits for the ring to fill before it starts.

## 8. The levels tap (2026-12-12)

Every callback's buffer, after the engine (or the render-ahead ring) has filled it, goes into a SynthLib tap from the
two channels chosen as left and right, for the top bar's oscilloscope and meters (topbarRender notes §7). It costs a
copy of the block; the panel reads it without a lock.

## 9. Devices coming and going (2026-12-30)

The list of devices, the system's default output and the open device's own death all raise a flag that the render loop acts on (§4). It opens the device that should now be playing: the chosen
one if it is there, otherwise the system's. With nothing to play through, the engine stays on and is tried again when the list changes.
