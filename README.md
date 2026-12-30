# G2Alike

A MacOS GUI editor for the Nord G2 modular synthesiser, with an optional clean-room sound-engine reproduction inspired by the hardware.

**The easiest way to install it is with [ChrisPurushaInstaller](https://github.com/chrispurusha/ChrisPurushaInstaller)**, for macOS and Windows. That also keeps it up to date, and can remove it.
Every download, the Linux version included, is on the [releases page](https://github.com/chrispurusha/G2Alike/releases).

## Working with LLMs

Development started as a solo project. As the project has evolved, I've recently incorporated LLM-assisted development into the workflow, using it as a tool for research, coding, debugging, and experimentation.

## Installing a release

Download the `.dmg` from the [releases page](https://github.com/chrispurusha/G2Alike/releases). It
contains two things: the editor, and an optional VST3 plug-in. The same instructions travel inside
the `.dmg` as `Read Me First.txt`.

Requirements: macOS 12.0 (Monterey) or later, Apple Silicon or Intel.
### The editor

1. Drag `G2Alike.app` onto the Applications folder shown in the disk image window.
2. Clear the quarantine flag — **do this after step 1**, because the command refers to the app in
   Applications:

```
xattr -dr com.apple.quarantine "/Applications/G2Alike.app"
```

There is no paid Apple Developer membership behind this project, so the app is **not notarized**.
macOS blocks the first launch and may claim the app is damaged — it isn't; that is simply what macOS
says about any app it cannot check with Apple. The command above prints nothing if it worked, and is
needed once per install, including after each update.

If you would rather not use Terminal: double-click the app, dismiss the warning, then open System
Settings > Privacy & Security, scroll down and click **Open Anyway**.

### Windows (experimental)

There is no Windows installer: a release has one `.zip`, `G2Alike-<version>-windows.zip`, with a `Read Me First.txt`
and two folders - `x64` for an ordinary PC, `arm64` for Windows on ARM (Parallels on an Apple silicon Mac) - each
holding `G2Alike.exe` and the G2Alike plug-in. It is unsigned, so Windows SmartScreen warns on the first
run: More info > Run anyway. The plug-in (experimental, VST3 only) is the single file `G2Alike.vst3`:
copy it into `C:\Program Files\Common Files\VST3` (deleting any `G2Alike.vst3` *folder* an older release put
there) and rescan in the host. Take it from the folder that matches the
host - x64 for an ordinary PC, arm64 for a native Windows on ARM host. See
[Docs/build.md](./Docs/build.md) for how it is built.

**The G2 needs Windows' generic USB driver, WinUSB, once** - Clavia's driver will not work with this
editor. With the G2 connected (in Parallels: Devices > USB & Bluetooth > the G2): Device Manager > the G2,
usually under Other devices (Properties > Details > Hardware Ids reads `USB\VID_0FFC&PID_0002`) >
Update driver > Browse my computer > Let me pick from a list > Universal Serial Bus devices > **WinUsb
Device** / **WinUsb Device** > Next > Yes. [Zadig](https://zadig.akeo.ie) (Options > List All Devices,
the G2, WinUSB, Install Driver) does the same, but fails on some machines, Windows on ARM among them.
While the G2 has WinUSB, software using Clavia's driver cannot see it; Update driver back to Clavia's to undo.

### Linux (experimental)

From the next release there is a `.tar.gz`: the `G2Alike` program for `x86_64` and `aarch64`, `G2Alike.vst3` (copy the whole
folder into `~/.vst3/`), `70-g2alike.rules` and a `Read Me First.txt`. It needs X11 (or XWayland), OpenGL and ALSA, which a desktop Linux has.

**The G2 needs a USB permission rule, once** - without it Linux lets only root open the G2, and the editor stays
offline. In the folder holding `70-g2alike.rules` (in this repo, `platform/linux/`):

```
sudo install -m 644 70-g2alike.rules /etc/udev/rules.d/
sudo udevadm control --reload
sudo udevadm trigger --subsystem-match=usb
```

It applies at once, and to whoever is logged in at the computer. To undo it, delete
`/etc/udev/rules.d/70-g2alike.rules`. In Parallels, attach the G2 to the VM with Devices > USB & Bluetooth.
The plug-in and the sound engine need no rule.

### Keyboard and mouse

Once it is running, **Help > Keyboard and Mouse** lists everything the modifier keys do — Alt with
the wheel to adjust the parameter under the pointer, Shift and Cmd for selection, Ctrl to drag a
panel around, playing notes from the computer keyboard, and the rest. It is a floating panel, so it
can be left open beside the patch while you try them.

### The VST3 plug-in (optional)

`G2Alike.vst3` **plays** a patch rather than editing one, which is where the name comes from. It is
experimental and in-progress. Many patches load without complaint. The editor does not need it, and it does not need the editor — skip this if you only want
the editor.

Copy it into your own VST3 folder and clear its quarantine flag too:

```
cp -R "/Volumes/G2Alike <version>/G2Alike.vst3" /Library/Audio/Plug-Ins/VST3/
xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/"G2Alike.vst3"
```

In Finder instead: choose **Go > Go to Folder**, enter `/Library/Audio/Plug-Ins/VST3`, and drag the
plug-in in — then still run the `xattr` line, or the host will refuse to load it without saying why.

That is the system-wide folder, where installers put plug-ins and where hosts look first. An
administrator account writes to it without `sudo`; if it says "Permission denied", or the folder is
not there at all, prefix both lines with `sudo`. The per-user `~/Library/Audio/Plug-Ins/VST3` works
too — use one or the other, since a copy in both means your host may list the plug-in twice and load
whichever it reaches first.

Rescan plug-ins in your host (most do it at startup). It appears as **G2Alike** by Chris Purusha,
as an instrument. It needs a VST3 host; it does not run on its own.

## Building

See [Docs/build.md](./Docs/build.md): the editor and both plug-in formats on macOS, and the editor and
the VST3 for Windows - cross-built on the Mac or built on Windows itself. For Linux both are cross-built on the Mac by
[SynthLib's](https://github.com/chrispurusha/SynthLib/blob/main/Docs/build.md) `do-linux-app` and `do-linux-plugin`.

## Using the plug-in

### Which patch it plays

The plug-in has a **File** menu of its own, which opens a `.pch2` through the same code the
application uses. It starts **empty** in all four slots, and loads nothing by itself.

Watch for the sandbox trap: a host may deny the plug-in access to `~/Documents`, in which case a
perfectly correct path still produces silence — and silence looks the same whatever caused it.

### Program changes, with no G2

Patch > **Program Change Folder...** chooses a folder of patches and performances on the computer, in the application and
the plug-in alike. A MIDI program change then loads one: a patch into the selected slot, or in performance mode a whole
performance. Bank Select (controller 32, "Sub" in Ableton Live) picks the bank.

- A backup made with the Backup menu works as it is: its lists give every patch its bank and number.
- Any other folder is a bank, its files in name order. Folders inside the chosen one are banks 1, 2, 3...

The sound you leave rings out under the new one. Settings > **Patch Change Tails** turns that off. With a G2 connected,
the application leaves program changes to the G2. Without one, turn on Experimental > **Enable Sound Engine** to hear it.

### Controls

**The plug-in edits patches as the application does.** Its editor is the application's own canvas: it
draws the patch, you can add, wire and set modules, and it has the same File, Settings, Controls, Tools,
View and Help menus. It is the same window whichever format your host loaded - the two wrappers are thin
shells around one view. What it does not do is talk to a G2: the patch plays on G2Alike's own sound engine.

**The editor resizes freely**, in any host and either format: wider makes everything larger - menus, top
bar and modules - and taller shows more of the patch. The application's window does the same.

**It follows the host's tempo and transport.** Clk-synced modules and a Clock Generator set to Master run at
the host's tempo, stop when the host stops, and stay on its beat while it plays. A host sends a plug-in no
MIDI clock, so receiving MIDI clock in Synth Settings has no effect there.

The parameters a host shows are all automatable: **Morph 1-8**, the G2's own
performance controls, an **Output Level** trim, **Pitch Bend**, **Bank** and **Program**, and **Keep Wheel**, which opens a project with the mod wheel where you left it. Pitch bend, the mod wheel,
aftertouch, sustain and the control pedal (CC 11) all work, routed onto the morph groups the G2 itself wires
them to. Every other controller reaches the patch: a CtrlRcv module, or the dial it is assigned to. Hosts do not pass on the MIDI
channel, so a CtrlRcv set to a channel other than 1, This or Keyb hears nothing in the plug-in.

**A silent patch rests.** Three seconds after the last sound the plug-in all but stops using the processor, and wakes with the next note. A
patch that can sound by itself keeps running.

### G2Alike Effect

A second plug-in, installed with the first, for putting a track's sound through a patch. The track arrives at **In 1/2**; it opens on a patch that
passes it straight through. Notes and controllers work as in the instrument
where the host sends them to an effect: many send none to an Audio Unit effect, so use the VST3 for those.

### What to expect

The plug-in inherits exactly what the sound engine can do. [Docs/engine-module-status.md](./Docs/engine-module-status.md) lists the development status for each module. All four slots play at once - the active ones, as on the instrument - with performance-mode keyboard ranges; a NoteSend or CtrlSend aimed at MIDI out is still dropped.

See [THIRD_PARTY.md](./THIRD_PARTY.md) for open-source acknowledgments.

### Alternatives...

There are at least 2 other editors in development. The one linked below is a different approach by
someone I'm in touch with, who has contributed to this project and I have been having technical discussions
with. Different approaches is a good thing I'd say!

[Burpy's Editor](https://github.com/JanBurp/NordModularG2-Editor)

Usual Suspects have announced a full G2 host emulation, with editor. Good news indeed. I'm hoping that my system will still be useful though, since there are several advantages which US won't be able to address. My implementation is fully Mac native (Windows and Linux to follow) and modifiable, so there's scope for improvements and extra features. My implementation also runs many instances, with 0 latency. The future is bright!

## Support

If this is useful to you, you can [buy me a coffee](https://www.buymeacoffee.com/chrispurusha).
