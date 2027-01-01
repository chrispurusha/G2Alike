# persistence.c notes

The longer comments from `persistence.c`, moved here 2026-09-12 so the code reads cleanly. The code points at each as `// notes §k`. Verbatim and in file order; each is titled by what it documents.

## 1. file scope

── RECENT FILES ──────────────────────────────────────────────────────────────────────────────

The File > Open Recent list. Most-recent first, capped at RECENT_FILES_MAX, persisted one prefs
key per slot so the list survives a restart the way every other editor's does.

PATHS, NOT NAMES. The menu shows each file's basename because that is what a menu of files should
read like, but what is stored and what is opened is the full path — two patches called "Lead" in
different folders are different files, and a list keyed on the name would conflate them.

## 2. `save_look()` / `load_knob_style()`
Controls > Shaded Look / Shaded Look + Skirts: the dials without a ribbed skirt (the default since 2027-01-01) or with one. Kept
as `knobStyle` ("1" or "2", a `tDialLook`; an old "0", the flat Classic look removed that day, opens as Shaded) in the
APPLICATION's settings file, like the wheel speeds, so the application and the plug-in draw the same way; read by
`load_saved_settings()`.

## 3. `save_tooltips()` / `load_tooltips()`
Controls > Tooltips and the ? key (tips.c notes §5). `tooltips`, "1" or "0", beside `knobStyle`; missing means on.

## 3a. `save_voice_limit()` / `load_voice_limit()` (2027-01-01)

`maxVoices`, the most voices a patch plays on this computer, 0 for no limit (sound-engine-notes §256). Shared by the application and the plug-in, as the knob style is, and never part of a patch, a project or the G2's settings.
