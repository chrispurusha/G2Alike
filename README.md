# G2Alike

[![G2Alike: edit your G2, play its patches without one. For Mac, Windows and Linux](Docs/G2Alike-promo.png)](https://github.com/chrispurusha/G2Alike)

An editor for the Nord Modular G2 synthesizer, over USB, and a plug-in that plays the G2's patches on a sound engine of its own, inspired by the hardware.
The application is for Mac, Windows (experimental) and Linux (experimental). The plug-in is a VST3, and an Audio Unit on the Mac.

**The easiest way to install it is with [ChrisPurushaInstaller](https://github.com/chrispurusha/ChrisPurushaInstaller)**, which also keeps it up to date and can remove it.
Or download it from the [releases page](https://github.com/chrispurusha/G2Alike/releases) and follow the "Read Me First.txt" inside:

| | |
|---|---|
| Mac | `.dmg`: macOS 12 or later, Apple silicon or Intel. Application, VST3 and Audio Unit |
| Windows | `-windows.zip`: Windows 10 or 11. `x64` for an ordinary PC, `arm64` for Windows on ARM. Application and VST3 |
| Linux | `-linux.tar.gz`: glibc 2.31 or later (Ubuntu 20.04, Debian 11), X11 or XWayland. Intel and ARM. Application and VST3 |

On Windows and Linux a G2 needs [one step more](#connecting-a-g2), once.

It is free and open source. Donations are gratefully received: see [Support](#support).

## What it does

![G2Alike with its module bar open, the voice area above and the effects area below](Docs/g2alike-modules.png)

**The editor**

- Add, wire, move, colour and replace modules, in the voice and effects areas, with Undo and Redo. The **Module Bar** has every module, to drag on.
- Works live on a connected G2: patches, performances, all four slots, variations, morphs, knob and controller assignments, and the synth's own settings.
- Loads from and stores to the G2's banks, and opens and saves `.pch2` and `.prf2` files.
- **Backup** and **Restore** for one bank or everything.
- **Tools**: a Mutator, a Patch Adjuster, a virtual keyboard, and Building Blocks, a library of module groups to drop into any patch.
- A **Sampler** module the G2 does not have, for the sound engine only: it plays Nord `.nsmp` and `.nsmp4` samples and E-mu `.exb` banks.
- Works without a G2 too. Experimental > **Enable Sound Engine** plays the patch on your computer.

**Help > Keyboard and Mouse** lists what the modifier keys and the mouse do. It is a floating panel, so it can stay open beside the patch while you try them.

**The plug-in**

- The same editor, inside your DAW: the same canvas, tools and menus, but it plays the patch itself and does not talk to a G2.
- 166 of the G2's 170 modules are modelled, 163 of them checked against a real one. [The list](Docs/engine-module-status.md) says which and how.
- All four slots at once, with performance mode's keyboard ranges. Up to 32 copies in one host.
- **G2Alike Effect**, a second plug-in, puts a track's sound through a patch.
- Follows the host's tempo and transport, and saves its patches in the host's project.

## Using the plug-in

It starts empty. Its **Patch** and **Performance** menus open a file into it. If a patch that should sound is silent, check that your DAW is allowed to read the folder it came from.

- **Size**: drag the window. Wider makes everything larger, taller shows more of the patch.
- **Automation**: Morph 1-8, Output Level, Pitch Bend, Bank, Program, and Keep Wheel, which opens a project with the mod wheel where you left it.
- **Controllers**: pitch bend, mod wheel, aftertouch, sustain and pedal (CC 11) go where the G2 sends them. Every other controller reaches the patch, through a CtrlRcv module or the dial it is
  assigned to. Hosts do not pass on the MIDI channel, so set a CtrlRcv to 1, This or Keyb.
- **Clock**: Clk-synced modules and a Clock Generator set to Master run at the host's tempo and stop when it stops. Receiving MIDI clock, in Synth Settings, does nothing here.
- **Rest**: three seconds after the last sound it all but stops using the processor, and wakes with the next note. A patch that can sound by itself keeps running.
- **Not yet**: a NoteSend or CtrlSend aimed at MIDI out is dropped.

**G2Alike Effect**: the track arrives at **In 1/2**, and it opens on a patch that passes it straight through. Notes and controllers work where the host sends them to an effect. Many send none to an
Audio Unit effect, so use the VST3 for those.

### Program changes, with no G2

Patch > **Program Change Folder...** chooses a folder of patches and performances on the computer, in the application and
the plug-in alike. A MIDI program change then loads one: a patch into the selected slot, or in performance mode a whole
performance. Bank Select (controller 32, "Sub" in Ableton Live) picks the bank.

- A backup made with the Backup menu works as it is: its lists give every patch its bank and number.
- Any other folder is a bank, its files in name order. Folders inside the chosen one are banks 1, 2, 3...

The sound you leave rings out under the new one. Settings > **Patch Change Tails** turns that off. With a G2 connected,
the application leaves program changes to the G2. Without one, turn on Experimental > **Enable Sound Engine** to hear it.

## Connecting a G2

**Mac**: plug it in. There is no driver to install.

### Windows

**The G2 needs Windows' generic USB driver, WinUSB, once** - Clavia's driver will not work with this
editor. With the G2 connected (in Parallels: Devices > USB & Bluetooth > the G2): Device Manager > the G2,
usually under Other devices (Properties > Details > Hardware Ids reads `USB\VID_0FFC&PID_0002`) >
Update driver > Browse my computer > Let me pick from a list > Universal Serial Bus devices > **WinUsb
Device** / **WinUsb Device** > Next > Yes. [Zadig](https://zadig.akeo.ie) (Options > List All Devices,
the G2, WinUSB, Install Driver) does the same, but fails on some machines, Windows on ARM among them.
While the G2 has WinUSB, software using Clavia's driver cannot see it; Update driver back to Clavia's to undo.

### Linux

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

## Installing by hand

### Mac

There is no paid Apple Developer membership behind this project, so nothing here is notarized, and macOS may claim the application is damaged. It isn't: that is what macOS says about anything it
cannot check with Apple. ChrisPurushaInstaller takes care of this. By hand, drag `G2Alike.app` onto Applications, **then** clear the quarantine flag, after each update too:

```
xattr -dr com.apple.quarantine "/Applications/G2Alike.app"
```

Without Terminal: double-click it, dismiss the warning, then System Settings > Privacy & Security > **Open Anyway**.

The plug-ins are optional. In Finder, **Go > Go to Folder**, and copy `G2Alike.vst3` into `/Library/Audio/Plug-Ins/VST3` and `G2Alike.component` into `/Library/Audio/Plug-Ins/Components`. Then:

```
xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/G2Alike.vst3
xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/Components/G2Alike.component
```

Without that a host refuses them and does not say why. Rescan plug-ins in your host; both G2Alike and G2Alike Effect are in the one file.

### Windows and Linux

On Windows, `G2Alike.vst3` goes in `C:\Program Files\Common Files\VST3`; delete any `G2Alike.vst3` *folder* an older release put there. Windows SmartScreen warns on the first run of `G2Alike.exe`:
More info > Run anyway.

On Linux, copy the whole `G2Alike.vst3` folder into `~/.vst3/`.

## State of it

| | |
|---|---|
| The editor on a Mac | The most used and tested. The latest backup, restore and reconnect fixes were checked with a simulated G2, not yet a real one, so keep your existing backups |
| The plug-in | Plays most patches. G2Alike Effect, resting when silent, and the wider controller support are new in 1.5, and were checked in a test host, not yet in a DAW |
| Windows and Linux | Experimental, with very little testing |

A report helps, that something works as much as that it does not: please [open an issue](https://github.com/chrispurusha/G2Alike/issues/new) with your system, your DAW if you used the plug-in, and the patch if you can.

## Building

See [Docs/build.md](Docs/build.md). For the Mac it needs macOS 12 or later, Xcode, and [SynthLib](https://github.com/chrispurusha/SynthLib) and
[G2AlikeMaths](https://github.com/chrispurusha/G2AlikeMaths), the sound engine, checked out beside this folder; for the VST3, the VST3 SDK too.

    ./do-build                      the application, installed in /Applications
    ./do-plugin                     the plug-ins, installed; or ./do-plugin au for the Audio Unit alone
    ./do-uncrustify                 after any edit
    tools/do-windows                the application for Windows, x64 and arm64, built on a Mac
    tools/do-windows-plugin         the VST3 for Windows

For Linux both are built on the Mac by [SynthLib's](https://github.com/chrispurusha/SynthLib/blob/main/Docs/build.md) `do-linux-app` and `do-linux-plugin`.

## Alternatives

There are at least 2 other editors in development. The one linked below is a different approach by
someone I'm in touch with, who has contributed to this project and I have been having technical discussions
with. Different approaches is a good thing I'd say!

[Burpy's Editor](https://github.com/JanBurp/NordModularG2-Editor)

Usual Suspects have announced a full G2 host emulation, with editor. Good news indeed. I'm hoping that my system will still be useful though, since there are several advantages which US won't be able to address. My implementation is fully Mac native (with experimental Windows and Linux versions) and modifiable, so there's scope for improvements and extra features. My implementation also runs many instances, with 0 latency. The future is bright!

## Support

If this is useful to you, you can [buy me a coffee](https://www.buymeacoffee.com/chrispurusha).

## Licence

GPL v3 or later: [LICENSE](LICENSE). Others' work it uses: [THIRD_PARTY.md](THIRD_PARTY.md).

## Trademarks

Nord and Nord Modular are trademarks of Clavia DMI AB. This project is not affiliated with or endorsed by them.

## Working with LLMs

Development started as a solo project. As the project has evolved, I've recently incorporated LLM-assisted development into the workflow, using it as a tool for research, coding, debugging, and experimentation.
