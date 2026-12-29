# programBanks.c notes

Program changes without a G2: a folder on this computer in place of the instrument's banks (2026-12-29, asked for in
discussion 6). `// notes §k` in the code refers here.

## 1. The folder

One folder, chosen from the Patch or Performance menu, remembered in the application's prefs file and shared with the plug-in as
the blocks folder is. It is read when it is chosen and at start-up. A program change loads a patch into the selected slot, or a
performance in performance mode; where the folder has only the other kind, that.

## 2. Which file is which program

- A bank list (`PatchBank1.pchList`, `PerfBank1.pchList`), as Backup writes and the factory banks come with, says bank and
  location for each file. It is looked for in the folder and in the folders in it, so a backup works as it is, empty locations
  included.
- A folder with no list is a bank: its files in name order, numbers counted as numbers (2 before 10), 128 at most. Folders in name
  order take the first banks still free, the chosen folder's own files first.

Only one level of folders is read.

## 3. The application's MIDI

A program change is noted on the MIDI thread and loaded on the user interface's, as File > Open is. Every message that comes
meanwhile is held and then played in order, so a note sent straight after the change plays the new sound. Controller 32 selects
the bank and still goes on to the patch. The file already loaded is not loaded again. With a G2 connected program changes are left
alone: it has banks of its own, and answers them itself.
