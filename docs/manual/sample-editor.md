---
title: Sample Editor
reviewed: 2026-12-04
sources:
  - src/ui/fk/ui/SampleEditor.*
  - src/ui/fk/ui/EditorRuler.*
  - src/ui/fk/ui/LowerZone.*
  - src/ui/fk/ui/ProjectComponent.*
  - src/ui/fk/ui/Commands.*
  - src/services/fk/services/ClipService.*
  - src/services/fk/services/AudioEditService.*
  - src/services/fk/services/WaveformService.*
  - tests/manual/SampleEditorScenes.cpp
images:
  - sample-editor/empty
  - sample-editor/overview
  - sample-editor/selection
  - sample-editor/processed
  - sample-editor/locked
  - sample-editor/warp
  - sample-editor/pitch
---

# Sample Editor

The Sample Editor shows one audio clip large, as a waveform, and changes its audio material: you can silence, amplify, normalize, fade, reverse or phase-invert the whole clip or a section of it that you select with the mouse. Two more views work on the clip in time and in pitch: **Warp** moves attacks with markers and quantizes audio, **Pitch** corrects the notes of a single voice.

**In this chapter**

1. [Opening the Sample Editor](#1-opening-the-sample-editor)
2. [The editor at a glance](#2-the-editor-at-a-glance)
3. [Zooming and scrolling](#3-zooming-and-scrolling)
4. [Selecting a section](#4-selecting-a-section)
5. [Processing functions](#5-processing-functions)
6. [What happens to the clip and its files](#6-what-happens-to-the-clip-and-its-files)
7. [When processing is not possible](#7-when-processing-is-not-possible)
8. [Warp: moving attacks in time](#8-warp-moving-attacks-in-time)
9. [Pitch: correcting notes](#9-pitch-correcting-notes)
10. [What the Sample Editor does not do](#10-what-the-sample-editor-does-not-do)
11. [Undo and error messages](#11-undo-and-error-messages)
12. [Quick reference](#12-quick-reference)

---

## 1. Opening the Sample Editor

The Sample Editor lives in the **lower zone** of the project window, the area below the arrangement (see [The project window §8](project-window.md#8-lower-zone)). Its tab is called **Sample Editor**.

**To edit an audio clip:**

1. In the arrangement, double-click the audio clip (this works with any tool).
2. The lower zone opens (if it was hidden) and switches to the **Sample Editor** tab with the clip loaded. The whole clip is visible, and no section is selected.

**To show the Sample Editor without loading a clip,** use any of these:

- Press **F7**.
- Choose **View › Sample Editor**.
- Click the **Sample Editor** tab in the lower zone.

These only switch to the tab; the editor keeps showing the clip it showed last. **F7** does not hide the lower zone again when the tab is already showing.

As long as no clip is loaded, the editor shows a hint instead of a waveform:

![Sample Editor without a clip](images/sample-editor/empty.png)

*Double-click an audio clip in the arrangement to edit it here.*

The editor always shows one clip. It follows changes to that clip in the arrangement (for example a new length after trimming). If you delete the clip, delete its track or open another project, the editor empties itself and shows the hint again.

> **Note:** The editor does not follow the clip selection in the arrangement. Only a double-click loads another clip.

---

## 2. The editor at a glance

![Sample Editor with a loaded clip and numbered elements](images/sample-editor/overview.png)

| # | Element | What it does | Details |
|---|---|---|---|
| 1 | **Silence** | Replaces the section with silence | [§5.1](#51-silence) |
| 2 | **Amplify** | Opens a menu with gain steps from +6 dB to −12 dB | [§5.2](#52-amplify) |
| 3 | **Normalize** | Raises or lowers the section so its peak is at 0 dBFS | [§5.3](#53-normalize) |
| 4 | **Fade in** | Linear fade-in over the section | [§5.4](#54-fade-in-and-fade-out) |
| 5 | **Fade out** | Linear fade-out over the section | [§5.4](#54-fade-in-and-fade-out) |
| 6 | **Reverse** | Turns the section backwards | [§5.5](#55-reverse) |
| 7 | **Invert phase** | Inverts the polarity of the section | [§5.6](#56-invert-phase) |
| 8 | **Zoom in** | Shows half as much time | [§3](#3-zooming-and-scrolling) |
| 9 | **Zoom out** | Shows twice as much time | [§3](#3-zooming-and-scrolling) |
| 10 | **Show the whole clip** | Zooms so the whole clip fits | [§3](#3-zooming-and-scrolling) |
| 11 | Waveform | The audio of the clip; drag here to select a section | [§4](#4-selecting-a-section) |
| 12 | Time marks | Seconds from the start of the clip | below |
| 13 | Info line | Clip name, file name, length, selection and hints | below |
| 14 | **Edit**, **Warp**, **Pitch** | Switch between the three views. **Edit** is the view this table describes | [§8](#8-warp-moving-attacks-in-time), [§9](#9-pitch-correcting-notes) |
| 15 | Ruler | Bars and project time above the waveform, with the play position | below |

The buttons show only symbols. Their tooltips:

<!-- FIX F-1106: tooltips may become consistent (section or whole clip) -->
| # | Tooltip |
|---|---|
| 1 | *Silence: mute a section (or the whole clip)* |
| 2 | *Amplify or attenuate (selection in dB)* |
| 3 | *Normalize: set the peak of the section to 0 dBFS* |
| 4 | *Fade in over the section* |
| 5 | *Fade out over the section* |
| 6 | *Reverse the section* |
| 7 | *Invert phase* |
| 8 | *Zoom in (Ctrl+wheel)* |
| 9 | *Zoom out (Ctrl+wheel)* |
| 10 | *Show the whole clip* |

All seven processing buttons (1–7) work on the selected section, or on the **whole clip** when nothing is selected.

**The views (14).** The three buttons at the left of the bar choose what the editor shows; the active one is lit. Their tooltips: *Edit the material: silence, gain, fades, reverse*, *Warp: move attacks in time with markers*, *Pitch: correct the notes of a single voice*. The processing buttons (1–7) are only shown in **Edit**; **Warp** and **Pitch** show a second row with their own controls instead. Zoom, scrolling, the time marks and the info line work the same in all views. The editor keeps the view when you load another clip.

**The waveform (11)**

<!-- FIX F-1107: clip gain, clip fades and reverse may become visible in the waveform -->
- The waveform shows the part of the audio file that the clip plays, from the clip start to the clip end. Material that is hidden because the clip was trimmed in the arrangement is not shown.
- Every channel of the file gets its own waveform, one above the other: a stereo file shows two.
- If the clip was stretched in the arrangement (see [Arranging §15](arranging.md#15-tempo-and-pitch-time-stretch)), the waveform is stretched with it, so it lines up with the clip's own time.
- The waveform shows the material **as it is in the file**. The clip gain, the clip's fade-in and fade-out from the arrangement and the **Reverse** switch of the arrangement are not shown.
- The waveform is calculated in the background. Directly after opening a long file it can take a moment until it appears.

**The ruler (15)** lies above the waveform in all three views. Its upper row shows the bars of the project with their numbers and a short line for every beat; its lower row shows the **project time** in minutes and seconds (the time marks at the bottom count from the start of the clip instead). A white line through the waveform and a marker in the ruler show the play position of the project, during playback and when stopped.

- **Click** in the ruler to put the play position there.
- **Drag** in the ruler to move the play position; the line follows.

The position is not snapped. Tooltip of the ruler: *Bars and project time. Click or drag to move the play position*.

**The time marks (12)** run along the bottom edge of the waveform. Each mark is a short line with the time in **seconds from the start of the clip** (not the project position, not the position in the file). The spacing adapts to the zoom: steps of 1, 2 or 5 times a power of ten, at least 60 pixels apart. With steps below one second, the labels have two decimals (for example **0.50**), otherwise none (for example **2**).

**The info line (13)** at the bottom shows, separated by **|**:

1. the clip name,
2. the name of the audio file the clip plays,
3. the clip length, for example **Length 4.000 s**,
4. either the selection, for example **Selection 1.000 s to 2.000 s**, or, without a selection, the hint **Drag to select a section; without a selection everything applies to the whole clip**,
5. only when processing is not possible: **Editing only works when the clip does not follow the tempo and plays forwards**, or **Remove the warp before editing the material** ([§7](#7-when-processing-is-not-possible)).

All times in the info line are in seconds with three decimals.

---

## 3. Zooming and scrolling

When a clip is loaded, the editor shows the whole clip. You can zoom in to see details:

| Action | Result |
|---|---|
| Click **Zoom in** (8) | Half as much time is visible; the middle of the view stays in place |
| Click **Zoom out** (9) | Twice as much time is visible; the middle of the view stays in place |
| Click **Show the whole clip** (10) | The whole clip fits the width again |
| **Ctrl**+mouse wheel over the waveform | Zooms in (wheel up) or out (wheel down) by a factor of 1.25 per step; the time under the mouse pointer stays in place |
| Mouse wheel (without **Ctrl**) | Scrolls left (wheel up) or right (wheel down); the step grows with the visible time, so it feels the same at every zoom |
| Horizontal wheel or trackpad swipe | Scrolls left or right |

- You can zoom in until 5 milliseconds fill the width, and zoom out until the whole clip is visible; you cannot zoom out further than the clip.
- Scrolling stops at the start and at the end of the clip.
- There is no scrollbar and no overview strip; scroll with the wheel.
- Zooming and scrolling do not change the project and are not undo steps. The selection stays when you zoom or scroll.

<!-- FIX F-1104: the view may adapt itself when the clip length changes -->
> **Tip:** The view keeps its zoom when the clip changes its length in the arrangement. After trimming the clip, click **Show the whole clip** (10) so that the view matches the new length again.

---

## 4. Selecting a section

![A selected section from 1 to 2 seconds](images/sample-editor/selection.png)

A section limits the processing functions to part of the clip.

**To select a section:**

1. Point into the waveform at one end of the section.
2. Hold the left mouse button and drag to the other end (left or right). From the first 3 pixels of movement on, the section (1) is shown as a light coloured area behind the waveform.
3. Release the mouse button. The info line (2) shows the section, for example **Selection 1.000 s to 2.000 s**.

- The section always lies within the clip: dragging beyond the start or end of the clip stops at the clip edge.
- The section does not snap to a grid or to zero crossings; it follows the mouse exactly.
- The view does not scroll while you drag. To select more than is visible, zoom out first.
- A section shorter than 1 millisecond is discarded.

**To remove the selection,** click once into the waveform without dragging. The info line shows the hint again, and the next processing function works on the whole clip.

> **Note:** Every click into the waveform removes the selection. If you click into the waveform and then click a processing button, the **whole clip** is processed.

The selection stays after processing, so you can apply several functions to the same section one after the other. It is removed when you load another clip by double-clicking.

---

## 5. Processing functions

**To process audio:**

1. Select a section ([§4](#4-selecting-a-section)), or remove the selection to process the whole clip.
2. Click the button of the function. **Amplify** first shows a menu ([§5.2](#52-amplify)).
3. The change is applied at once and the waveform shows the result.

![After Silence on the section from 1 to 2 seconds](images/sample-editor/processed.png)

Every function writes a **new audio file** and lets the clip play it; the old file is kept, and **Undo** returns to it. See [§6](#6-what-happens-to-the-clip-and-its-files).

The functions work on all channels of the clip at once.

| Function | What it does to the section | Undo step |
|---|---|---|
| **Silence** | Sets every sample to zero | *Silence* |
| **Amplify** | Multiplies by the chosen gain | *Amplify* |
| **Normalize** | Scales so the loudest sample reaches 0 dBFS | *Normalize section* |
| **Fade in** | Linear ramp from silence to full level | *Fade-in* |
| **Fade out** | Linear ramp from full level to silence | *Fade-out* |
| **Reverse** | Plays the section backwards | *Reverse section* |
| **Invert phase** | Inverts the polarity (multiplies by −1) | *Invert phase* |

The material outside the section is not changed.

### 5.1 Silence

**Silence** (1) replaces the section with digital silence. The clip keeps its length; the silent part simply plays nothing.

Example: to remove a cough between two phrases, select the cough and click **Silence**.

### 5.2 Amplify

**Amplify** (2) raises or lowers the level of the section by a fixed amount.

1. Click **Amplify**. A menu opens at the button. Its heading reads **Amplify section** when a section is selected, or **Amplify whole clip** without a selection.
2. Choose one of **+6 dB**, **+3 dB**, **+1 dB**, **-1 dB**, **-3 dB**, **-6 dB** or **-12 dB**.

- Click outside the menu to close it without a change.
- There is no free value. For other amounts, apply several steps one after the other (for example +3 dB and +1 dB for +4 dB); each step is its own undo step.
- Amplifying does not protect against overload: the new file stores floating-point values, so the level is not clipped in the file, but a level above 0 dBFS can still overload later in the mix.

> **Tip:** To change the volume of the whole clip without writing a new file, use the clip gain in the arrangement instead ([Arranging §13](arranging.md#13-clip-gain-and-normalizing)).

### 5.3 Normalize

**Normalize** (3) scales the section so that its loudest sample is exactly at **0 dBFS**. A section that is louder than that is turned down, a quieter one turned up.

<!-- FIX F-1101: the two Normalize functions may get distinct names or work together with the clip gain -->
> **Note:** This is not the same as **Normalize (peak 0 dBFS)** in the arrangement ([Arranging §13](arranging.md#13-clip-gain-and-normalizing)). That one sets the clip gain and leaves the file unchanged. The Sample Editor's **Normalize** changes the file and does **not** take the clip gain into account: if the clip gain is, for example, +6 dB, the normalized clip plays 6 dB above 0 dBFS.

- Normalizing only a section changes the level of that section relative to the rest of the clip.
- A completely silent section stays silent; nothing is changed, but a new file and an undo step are still created.

### 5.4 Fade in and fade out

**Fade in** (4) lets the section rise linearly from silence to its full level. **Fade out** (5) lets it fall linearly from full level to silence.

1. Select the section the fade should cover: for a fade-in from the clip start, drag from the very start of the clip; for a fade-out, drag to the very end.
2. Click **Fade in** or **Fade out**.

- Without a selection, the fade covers the whole clip.
- The fade shape is always linear; there are no other curves.
- A fade on a section in the middle of the clip is possible: the level then jumps back to full level (after a fade-out) or starts from silence (before a fade-in) at the section edges.

> **Note:** These fades are written into the audio file. They are independent of the fade handles of the clip in the arrangement ([Arranging §12.1](arranging.md#121-fade-in-and-fade-out)), which change nothing in the file and can be adjusted at any time. Both act together: a clip with a written fade-in and a fade-in from the handle fades in twice. The Sample Editor does not show the handle fades.

### 5.5 Reverse

**Reverse** (6) turns the section around in the file: the end of the section plays first.

> **Note:** This is different from **Reverse** in the arrangement ([Arranging §14](arranging.md#14-reverse-and-invert-phase)). There, the whole clip plays backwards as a switch, and the file stays unchanged. A clip that is reversed in the arrangement cannot be processed in the Sample Editor at all ([§7](#7-when-processing-is-not-possible)).

### 5.6 Invert phase

**Invert phase** (7) inverts the polarity of the section: positive samples become negative and vice versa. You hear no difference on its own; it matters when the clip is played together with another recording of the same source (for example two microphones on one instrument).

**Edit › Audio › Invert phase** and the clip context menu in the arrangement do the same for the whole of each selected clip ([Arranging §14](arranging.md#14-reverse-and-invert-phase)). Only the Sample Editor can invert a section.

---

## 6. What happens to the clip and its files

Processing in the Sample Editor is **destructive** for the clip, but not for your recordings:

1. The audio the clip plays is read from its file, from the clip start to the clip end.
2. The function is applied to the section (or to all of it).
3. The result is written as a **new WAV file** (32-bit floating point, same sample rate and number of channels as the original) into the **Audio/** folder of the project.
4. The clip now plays the new file. Its position in the arrangement, its length, clip gain, fades, tempo and pitch settings stay as they were.

The old file stays untouched in the project folder. **Undo** lets the clip play the old file again ([§11](#11-undo-and-error-messages)).

**File names.** The new file is called after the clip name plus a word for the function. If such a file already exists, a number is added (for example *Guitar Stille2.wav*):

<!-- FIX F-306: these file names may be English -->
| Function | File name |
|---|---|
| **Silence** | *clip name* Stille.wav |
| **Amplify** | *clip name* Gain.wav |
| **Normalize** | *clip name* Normalisiert.wav |
| **Fade in** | *clip name* FadeIn.wav |
| **Fade out** | *clip name* FadeOut.wav |
| **Reverse** | *clip name* Rueckwaerts.wav |
| **Invert phase** | *clip name* Phase.wav |

The info line ([§2](#2-the-editor-at-a-glance)) shows the name of the file the clip currently plays. The clip name itself does not change, so after several steps you see files like *Guitar Stille.wav*, *Guitar FadeOut.wav* and so on in **Audio/**.

> **Note:** Every processing step adds a file, and files are never removed automatically, not even by **Undo**. Long editing sessions can fill the **Audio/** folder.

> **Note:** The new file contains only the part that the clip played. Material that was hidden by trimming the clip in the arrangement is not in the new file: after processing, you can no longer drag the clip edges outwards to reveal it. **Undo** brings the old file, and with it the hidden material, back. The same applies to **Invert phase** in the arrangement ([Arranging §14](arranging.md#14-reverse-and-invert-phase)).

> **Note:** If the clip has pitch edits ([§9](#9-pitch-correcting-notes)), processing makes them permanent: the new file contains the corrected pitch, and the **Pitch** view then starts again from this file with all notes unedited. **Undo** brings the editable pitch back.

<!-- FIX F-1105: processing a clip with takes may keep the take list consistent -->
> **Note:** On a clip with takes (see [Recording §11](recording.md#11-loop-recording-and-takes)), processing changes only what the clip plays now; the new file does not become a take. If you then choose a take, the clip plays that take's original recording, without the processing.

---

## 7. When processing is not possible

![A clip that plays backwards: the processing buttons are greyed out](images/sample-editor/locked.png)

The seven processing buttons are greyed out when

- no clip is loaded,
- the clip **follows the project tempo** (**Tempo and Pitch...** window, see [Arranging §15.2](arranging.md#152-the-tempo-and-pitch-window)), or
- the clip is **reversed** in the arrangement (see [Arranging §14](arranging.md#14-reverse-and-invert-phase)), or
- the clip is **warped** ([§8](#8-warp-moving-attacks-in-time)).

For a clip that follows the tempo or is reversed, the info line adds **Editing only works when the clip does not follow the tempo and plays forwards**. Turn off **Follow tempo** or **Reverse** in the arrangement; the buttons become available at once. For a warped clip the info line adds **Remove the warp before editing the material**: click **Remove warp** in the **Warp** view, or process first and warp afterwards.

**Warp** and **Pitch** are not available for reversed clips; their controls are greyed out.

The zoom buttons always stay available.

**Baked tracks.** On a baked track (see [Arranging §21](arranging.md#21-baked-tracks)) the buttons look available, but clicking one shows an error window instead of processing:

- *"name" is baked. To edit it, unbake it first (track header or inspector).*
- *"name" is baked into the group "group". To edit it, unbake it there.*

---

## 8. Warp: moving attacks in time

![The Warp view with found attacks and one marker](images/sample-editor/warp.png)

In the **Warp** view you pin places of the recording to new times. Between two pins the audio is stretched or squeezed evenly, like a rubber band between needles; the pitch stays. The beginning and the end of the recording are always pinned. Use it to pull a late snare hit onto the beat, or to quantize a whole take.

Click **Warp** (left in the bar) to show the view.

| # | Element | What it does |
|---|---|---|
| 1 | **Find attacks** | Finds the attacks (onsets) of the recording and shows them as thin lines. Tooltip: *Show the attacks of the recording as thin lines* |
| 2 | **Sensitivity** | How quiet an attack may be to still be found, 0 to 100 %, default **50 %**. Used by **Find attacks** and **Quantize audio** |
| 3 | **Grid** | Grid for quantizing at the project tempo: **1/4**, **1/8**, **1/16** (default), **1/32**, **1/8 T**, **1/16 T** (triplets) |
| 4 | **Strength** | How far attacks are pulled to the grid, 0 to 100 %, default **100 %** |
| 5 | **Quantize audio** | Puts a marker on every attack and pulls it to the grid |
| 6 | **Remove warp** | Removes all markers; the clip plays as recorded |
| 7 | Marker | A pinned place: orange line with a handle at the top |

### 8.1 Markers

- **To set a marker,** double-click in the waveform. The marker pins the place where it is now; nothing changes yet. If you used **Find attacks** before and double-click within 6 pixels of an attack line, the marker snaps exactly onto the attack.
- **To move a place in time,** drag its marker left or right. The audio before the marker is stretched, the audio after it squeezed (or the other way round) up to the next marker or to the start or end of the recording. The waveform follows while you drag.
- **To remove a marker,** double-click it or right-click it. When you remove the last marker, the clip plays unwarped again.

Set markers on both sides of the place you want to move: only the audio between the neighbouring markers changes.

Above each stretch of audio the view shows how much it is stretched: **100 %** is as recorded, **200 %** twice as long (half speed), **50 %** half as long. Changed stretches are shown in orange.

**Limits.** A marker cannot pass its neighbours, and no stretch of audio can be stretched to more than four times or squeezed to less than a quarter of its length. While dragging, the marker stops at this limit.

> **Note:** The clip keeps its position and length in the arrangement. Warping moves audio inside the clip.

### 8.2 Quantizing audio

1. Choose the **Grid** and, if you want to keep some of the feel, lower **Strength**.
2. Click **Quantize audio**.

FK Audio Suite finds the attacks, puts a marker on each and pulls each to the nearest grid line of the project. With **Strength** at **100 %** every attack lands exactly on the grid, at **50 %** half-way. Attacks that are further than a quarter of a second from their grid line stay where they are. Markers you set before are replaced.

The grid uses the project tempo at the time you click; it is the grid of the arrangement, so the clip position counts. If too few or too many attacks are found, change **Sensitivity** and click **Find attacks** to check, then quantize again.

> **Note:** Quantizing assumes one tempo over the length of the clip. With tempo changes inside the clip, set markers by hand.

### 8.3 Warp and the other functions

- Warped clips cannot be processed in the **Edit** view ([§7](#7-when-processing-is-not-possible)).
- Warp and pitch editing ([§9](#9-pitch-correcting-notes)) work together on the same clip.
- Every change (setting, moving or removing a marker, quantizing, **Remove warp**) is one undo step, called *Warp audio* or *Remove warp*.

---

## 9. Pitch: correcting notes

![The Pitch view: notes over a keyboard, one selected](images/sample-editor/pitch.png)

The **Pitch** view splits a recording of **one voice** (singing, or an instrument that plays one note at a time) into notes and lets you correct each note: move it, pull it to the semitone, flatten its curve, shape its start and end. Length and timing stay; the colour of the voice stays unless you change the formants.

Click **Pitch** (left in the bar) to show the view. The first time for a recording, FK Audio Suite analyses its pitch; this takes a few seconds per minute of audio, and the program does not react during that time.

| # | Element | What it does |
|---|---|---|
| 1 | **Quantize pitch** | Pulls the note to the nearest semitone, 0 to 100 % |
| 2 | **Straighten** | Flattens the curve: 100 % removes vibrato and drift |
| 3 | **Keep start** | Part of the note at its start that is not straightened, 0 to 50 % |
| 4 | **Keep end** | Part of the note at its end that is not straightened, 0 to 50 % |
| 5 | **Tilt start** | Raises or lowers the start of the curve, −100 to +100 cents |
| 6 | **Tilt end** | Raises or lowers the end of the curve, −100 to +100 cents |
| 7 | **Smooth curve** | Smooths fast wobble over 0 to 200 ms; slow movement stays |
| 8 | **Formants** | Shifts the formants by −12 to +12 semitones: changes the colour of the voice, not the pitch |
| 9 | **Note volume** | Volume of the note, −24 to +12 dB |
| 10 | **Reset notes** | Puts the selected notes back as sung (without a selection: all notes) |
| 11 | Keyboard | Shows the pitch of each row; **C** keys are labelled (C4 is middle C) |
| 12 | Notes | One bar per note, with the pitch curve drawn through it |

**What you see.** Each note is a bar at its pitch; the middle of a row is exactly in tune. The bright line is the pitch curve as it will sound, the pale line the curve as it was sung (visible where they differ). The waveform lies pale in the background. **Shift**+wheel scrolls the keyboard up and down; zoom and horizontal scrolling work as in the other views ([§3](#3-zooming-and-scrolling)).

### 9.1 Selecting notes

- Click a note to select it. **Shift**+click adds a note to the selection or takes it out.
- Drag over empty space to select all notes in that time range.
- Click empty space to clear the selection.

The controls show the values of the first selected note and change **all selected notes**. Without a selection they change **all notes** of the clip. The info line shows the number of notes and how many are selected.

### 9.2 Moving a note

Drag a note up or down. It moves in whole semitones; hold **Shift** to move it freely. All selected notes move together. The clip is recalculated when you release the mouse.

**Audition.** With the speaker button in the bar switched on (it is on by default; tooltip *Audition: a note sounds when you click it and after every change*), a note sounds when you click it, and again after every change, so you hear at once what the correction did. You hear the note alone, without the other tracks and without the effects of its track. Click the button to switch auditioning off.

**Double-click** a note to pull it (and the other selected notes) exactly onto the semitone; this sets **Quantize pitch** to 100 %. Double-click again to take it back.

### 9.3 Shaping the curve

- **Quantize pitch** corrects the note as a whole: its average pitch moves towards the nearest semitone. Vibrato and the shape of the note stay.
- **Straighten** reduces the movement inside the note. At 100 % the note is a flat line, which sounds artificial on a voice; values around 30 to 60 % calm a note without flattening it.
- **Keep start** and **Keep end** protect the way into and out of the note from **Straighten**. A singer usually slides into a note; with **Keep start** at 20 %, the first fifth of the note keeps its natural shape and the straightening fades in after it.
- **Tilt start** and **Tilt end** raise or lower one end of the curve; the other end stays. Use them when a note starts flat and settles, or sags at its end.
- **Smooth curve** averages fast wobble; a wide, slow vibrato survives.

Between two notes that follow each other without a gap, the correction glides instead of jumping, so the transition stays natural.

Dragging a control shows the new curve at once; the clip is recalculated when you release the mouse. Double-click a control to set it back to 0.

### 9.4 What happens to the clip and its files

Pitch editing always starts from the **original recording**. The result is written as a new WAV file into **Audio/** (the name of the original plus *Tonhoehe*), and the clip plays it. The original stays, and FK Audio Suite remembers the settings of every note in the project, so you can change any note again later without stacking one correction on another. When all notes are back as sung (**Reset notes** without a selection), the clip plays the original file again.

Each change is one undo step called *Edit pitch* (or *Remove pitch editing*).

### 9.5 Limits

- **One voice only.** Chords and several instruments at once cannot be split into notes. The view then shows *No notes found. Pitch editing needs a single voice or instrument, not chords.*
- **At most 20 minutes** per recording: *The recording is longer than 20 minutes. Split the clip first.*
- Noise, breath and consonants have no pitch and get no note; they pass unchanged.
- Large shifts (more than about five semitones) and strong formant shifts sound less natural.
- Not available for reversed clips.

---

## 10. What the Sample Editor does not do

So that you do not search for them, these functions are **not** part of the Sample Editor:

<!-- FIX F-1103: playback of the selection and snapping may be added -->
- **A play button.** The editor has no transport of its own. Play the project with the transport (see [Transport](transport.md)); the ruler shows where the play position is and lets you move it ([§2](#2-the-editor-at-a-glance)). Single notes can be auditioned in the **Pitch** view ([§9.2](#92-moving-a-note)).
- **Snapping.** Selections, markers and the play position do not snap to bars and beats.
- **Slicing and tempo detection.** There are none in the Sample Editor (attacks are found in the **Warp** view, [§8](#8-warp-moving-attacks-in-time), but the clip is not cut at them). The tempo of an audio clip is detected in the **Tempo and Pitch...** window of the arrangement ([Arranging §15.2](arranging.md#152-the-tempo-and-pitch-window)).
- **Cutting, copying, pasting or deleting audio.** The clip length cannot be changed here. Trim, split and glue clips in the arrangement ([Arranging](arranging.md)). To make a section quiet, use **Silence**.
- **Drawing samples, free gain values and fade curves** for a section. Time and pitch are edited in the **Warp** and **Pitch** views ([§8](#8-warp-moving-attacks-in-time), [§9](#9-pitch-correcting-notes)), pitch only for single voices.
- **Takes.** The editor shows only the take the clip plays now; choose takes in the arrangement ([Recording §11.2](recording.md#112-choosing-a-take)).

<!-- FIX F-1102: keys may act on the Sample Editor (for example Del silences or deletes the section) -->
**Keyboard.** The Sample Editor has no keyboard commands of its own. Keys you press while working in it go to the project window and act **on the arrangement**, as described in [The project window §11](project-window.md#11-keyboard-shortcuts-in-the-project-window). For example:

- **Del** or **Backspace** deletes the selected **clips** in the arrangement (or the range, if a range is drawn). With the Select tool, double-clicking a clip also selects it, so **Del** then deletes the clip you are looking at in the Sample Editor. **Undo** brings it back.
- **Ctrl+A** selects all clips in the arrangement, not the whole audio in the editor.
- **Space** starts and stops playback of the project.
- **Ctrl+Z** / **Ctrl+Y** undo and redo ([§11](#11-undo-and-error-messages)).

---

## 11. Undo and error messages

Every processing step is one undo step, named after the function: *Silence*, *Amplify*, *Normalize section*, *Fade-in*, *Fade-out*, *Reverse section*, *Invert phase*. The names are the same whether you processed a section or the whole clip. Warp and pitch changes are undo steps too: *Warp audio*, *Remove warp*, *Edit pitch*, *Remove pitch editing*.

- Undo with **Edit › Undo** (**Ctrl+Z**), redo with **Edit › Redo** (**Ctrl+Y** or **Ctrl+Shift+Z**). **Edit › History...** lists the steps by name.
- Undo lets the clip play the file it played before; the waveform and the file name in the info line change back. The selection in the editor stays.
- Selecting, zooming and scrolling are not undo steps.

**Error messages.** When processing is refused, a window titled **Error** explains why:

| Message | When |
|---|---|
| *"name" is baked. To edit it, unbake it first (track header or inspector).* | The clip lies on a baked track |
| *"name" is baked into the group "group". To edit it, unbake it there.* | The clip's track feeds a baked group |
| *The audio file is not readable: …* | The clip's audio file is missing or damaged |
| *Could not read the audio file.* | Reading the file failed part-way |
| *The section is empty.* | The section lies outside the audio material (for example beyond the end of a file that is shorter than the clip) |
| *Could not write the file: …* | The new file could not be written into **Audio/** (disk full, no write permission) |
| *The Audio/ folder is missing.* | The **Audio/** folder of the project could not be created |
| *Not possible on reversed clips. Turn off "Reverse" first.* | The clip is reversed (normally the buttons are greyed out before this can happen) |
| *Not possible while the clip follows the project tempo. Turn off "Follow tempo" first.* | The clip follows the project tempo (normally the buttons are greyed out before this can happen) |
| *Not possible while the clip is warped. Remove the warp first.* | The clip is warped (normally the buttons are greyed out before this can happen) |
| *These warp markers are not possible: they overtake each other or stretch a section more than four times.* | **Warp**: a new marker does not fit between its neighbours |
| *No attacks found to quantize.* | **Quantize audio** found no attacks; raise **Sensitivity** |
| *No notes found. Pitch editing needs a single voice or instrument, not chords.* | **Pitch**: the recording has no single pitch |
| *The recording is longer than 20 minutes. Split the clip first.* | **Warp** or **Pitch** on a very long file |

---

## 12. Quick reference

| What | How |
|---|---|
| Open a clip | Double-click an audio clip in the arrangement |
| Show the tab | **F7**, **View › Sample Editor**, or the **Sample Editor** tab |
| Select a section | Drag in the waveform |
| Remove the selection | Click into the waveform without dragging |
| Process the whole clip | Remove the selection, then click a function |
| Silence / amplify / normalize | Buttons 1 / 2 (menu: +6 to −12 dB) / 3 |
| Fade in / fade out (linear) | Buttons 4 / 5 |
| Reverse / invert phase | Buttons 6 / 7 |
| Zoom | **Ctrl**+wheel; **Zoom in** / **Zoom out** buttons (factor 2) |
| Whole clip | **Show the whole clip** button |
| Scroll | Mouse wheel |
| Undo / redo | **Ctrl+Z** / **Ctrl+Y** |
| Processed files | New WAV files in **Audio/**; the old file stays |
| Not possible when | The clip follows the tempo, plays backwards, is warped, or lies on a baked track |
| Switch the view | **Edit**, **Warp**, **Pitch** buttons at the left of the bar |
| Warp: set / remove a marker | Double-click in the waveform / double-click or right-click the marker |
| Warp: move a place in time | Drag its marker |
| Warp: quantize | Choose **Grid** and **Strength**, click **Quantize audio** |
| Warp: back to the recording | **Remove warp** |
| Pitch: select notes | Click, **Shift**+click, or drag over empty space |
| Pitch: move a note | Drag up or down (semitones; **Shift**: free) |
| Pitch: onto the semitone | Double-click the note, or **Quantize pitch** |
| Pitch: calm a note | **Straighten**, with **Keep start** / **Keep end** for natural ends |
| Pitch: scroll the keyboard | **Shift**+wheel |
| Pitch: hear a note | Click it with the speaker button on |
| Move the play position | Click or drag in the ruler |
| Pitch: back to the recording | **Reset notes** without a selection |
