---
title: Instruments and effects
reviewed: 2026-12-04
sources:
  - src/ui/fk/ui/PluginManagerWindow.*
  - src/ui/fk/ui/PluginLibraryPanel.*
  - src/ui/fk/ui/InstrumentBrowser.*
  - src/ui/fk/ui/PluginMenu.*
  - src/ui/fk/ui/PluginWindow.*
  - src/ui/fk/ui/InsertSlot.*
  - src/ui/fk/ui/LowerZone.*
  - src/services/fk/services/PluginService.*
  - src/services/fk/services/LibraryService.*
  - src/services/fk/services/RackService.*
  - src/services/fk/services/MidiLearnService.*
  - src/services/fk/services/InstrumentOutputs.h
  - src/services/fk/services/BundledPlugins.*
  - src/engine/fk/engine/EngineContext.*
  - src/engine/fk/engine/FkEngineBehaviour.*
  - src/plugins/fk/plugins/*Processor*
  - src/plugins/fk/plugins/InternalPlugin.*
  - src/plugins/fk/plugins/PluginCatalog.*
  - src/plugins/fk/plugins/EqView.*
  - src/plugins/fk/plugins/midi/MidiEffects.*
  - src/plugins/fk/plugins/ui/*
  - tests/manual/InstrumentsAndEffectsScenes.cpp
images:
  - instruments-and-effects/plugin-manager-my-plugins
  - instruments-and-effects/plugin-manager-search-scan
  - instruments-and-effects/instrument-browser
  - instruments-and-effects/fk-synth
  - instruments-and-effects/fk-sampler
  - instruments-and-effects/fk-eq
  - instruments-and-effects/fk-compressor
  - instruments-and-effects/fk-limiter
  - instruments-and-effects/fk-gate
  - instruments-and-effects/fk-distortion
  - instruments-and-effects/fk-delay
  - instruments-and-effects/fk-reverb
  - instruments-and-effects/fk-gain
  - instruments-and-effects/fk-transpose
  - instruments-and-effects/fk-chord
  - instruments-and-effects/fk-arpeggiator
  - instruments-and-effects/fk-graphic-eq-10
  - instruments-and-effects/fk-graphic-eq-30
  - instruments-and-effects/fk-dynamic-eq
  - instruments-and-effects/fk-tube-compressor
  - instruments-and-effects/fk-multiband-compressor
  - instruments-and-effects/fk-expander
  - instruments-and-effects/fk-de-esser
  - instruments-and-effects/fk-transient-shaper
  - instruments-and-effects/fk-clipper
  - instruments-and-effects/fk-mass
  - instruments-and-effects/fk-channel-strip
  - instruments-and-effects/fk-tape
  - instruments-and-effects/fk-bitcrusher
  - instruments-and-effects/fk-tube-delay
  - instruments-and-effects/fk-convolution-reverb
  - instruments-and-effects/fk-chorus
  - instruments-and-effects/fk-flanger
  - instruments-and-effects/fk-phaser
  - instruments-and-effects/fk-tremolo
  - instruments-and-effects/fk-rotary
  - instruments-and-effects/fk-pitch-shifter
  - instruments-and-effects/fk-auto-filter
  - instruments-and-effects/fk-stereo-enhancer
  - instruments-and-effects/fk-tuner
  - instruments-and-effects/fk-meter
  - instruments-and-effects/fk-test-generator
---

# Instruments and effects

Instruments turn MIDI notes into sound; effects change the sound (or, for MIDI effects, the notes) of a track. FK Audio Suite comes with its own instruments and effects and can use VST3 and LV2 plugins installed on your computer. This chapter explains how FK Audio Suite finds plugins, how you organise them in the Plugin Manager, how to pick instruments in the instrument browser, how presets work, and every control of the built-in instruments and effects.

How effects are placed in insert slots, bypassed, removed and fed with a sidechain is described in the [MixConsole](mixconsole.md) chapter; this chapter links there instead of repeating it.

**In this chapter**

1. [Plugin formats and plugin folders](#1-plugin-formats-and-plugin-folders)
2. [Opening the Plugin Manager](#2-opening-the-plugin-manager)
3. [My Plugins](#3-my-plugins)
4. [Search and Scan](#4-search-and-scan)
5. [Plugin menus](#5-plugin-menus)
6. [The instrument browser](#6-the-instrument-browser)
7. [Choosing and replacing an instrument](#7-choosing-and-replacing-an-instrument)
8. [Instruments with several outputs](#8-instruments-with-several-outputs)
9. [Adding effects and MIDI effects](#9-adding-effects-and-midi-effects)
10. [Plugin windows and controls](#10-plugin-windows-and-controls)
11. [Presets](#11-presets)
12. [MIDI Learn for plugin parameters](#12-midi-learn-for-plugin-parameters)
13. [Latency, crashes and missing plugins](#13-latency-crashes-and-missing-plugins)
14. [Built-in instruments and effects](#14-built-in-instruments-and-effects)
15. [Undo and messages](#15-undo-and-messages)
16. [Quick reference](#16-quick-reference)

---

## 1. Plugin formats and plugin folders

FK Audio Suite uses three kinds of plugins. In menus and lists, the kind is called the **format**:

| Format | What it is | How FK Audio Suite finds it |
|---|---|---|
| **FK** | The instruments and effects built into FK Audio Suite ([§14](#14-built-in-instruments-and-effects)). Their vendor is **FK Audio Suite**. | Always there, no scan needed. |
| **VST3** | VST3 plugins (`.vst3`) | Scan in the Plugin Manager ([§4](#4-search-and-scan)) |
| **LV2** | LV2 plugins (`.lv2` bundles) | Scan in the Plugin Manager ([§4](#4-search-and-scan)) |

Other formats (VST 2, LADSPA, CLAP) are not supported.

**Default folders.** A scan offers these folders to start with:

| Format | Linux | Windows |
|---|---|---|
| VST3 | `~/.vst3/`, `/usr/local/lib/vst3/`, `/usr/lib/vst3/` (on 64-bit systems that have `lib64` folders: `~/.vst3/`, `/usr/local/lib64/vst3/`, `/usr/lib64/vst3/`) | `%LOCALAPPDATA%\Programs\Common\VST3`, `C:\Program Files\Common Files\VST3` |
| LV2 | `~/.lv2`, `/usr/local/lib/lv2`, `/usr/lib/lv2` (with `lib64` folders: `~/.lv2`, `/usr/local/lib64/lv2`, `/usr/lib64/lv2`) | `%APPDATA%\LV2`, `%COMMONPROGRAMFILES%\LV2` |

If the environment variable `VST3_PATH` or `LV2_PATH` is set, its folders come first in the list of that format. You can add more folders before each scan ([§4.2](#42-scanning-for-new-plugins)).

**Included plugin.** The FK Audio Suite package includes **FK Rig** (a guitar amp plugin in its Lite edition) as a VST3 plugin. At the first start of a new version, FK Audio Suite copies it to its VST3 folder and adds it to the plugin list without a scan ([Getting started §7](getting-started.md#7-where-fk-audio-suite-keeps-its-files) names the folder). FK Rig has its own documentation; for FK Audio Suite it is a VST3 plugin like any other.

<!-- FIX F-101: all settings may move into one folder -->
**Where the list is kept.** The list of known plugins, your favourites, hidden plugins and categories are saved in `Settings.xml` in the folder **FK Audio Suite** of your user profile ([Getting started §7](getting-started.md#7-where-fk-audio-suite-keeps-its-files)). They apply to all projects.

> **Tip:** Starting the program with the option `--scan-plugins` scans all default folders without opening a window, prints the result to the console and quits. This is meant for scripts and troubleshooting.

---

## 2. Opening the Plugin Manager

The Plugin Manager is a window of its own with two tabs: **My Plugins** organises the plugins you have, **Search and Scan** finds new ones.

**To open the Plugin Manager,** use either of these:

- Choose **Studio › Plugin manager...**.
- Click the plugin manager button in the toolbar (tooltip *Plugin manager: scan and manage plugins*).

There is no default shortcut.

- The window is titled **Plugin Manager**, opens in the middle of the screen at 820 × 520 pixels and can be resized.
- It does not block the rest of the program: you can keep it open while you work.
- There is only one Plugin Manager. Opening it again brings the open window to the front.
- Close it with the close button in its title bar.

---

## 3. My Plugins

**My Plugins** lists every plugin FK Audio Suite knows, including hidden ones. Here you mark favourites, hide plugins you never use and choose the category under which a plugin appears in the menus.

![The My Plugins tab of the Plugin Manager](images/instruments-and-effects/plugin-manager-my-plugins.png)

| # | Element | What it does | Details |
|---|---|---|---|
| 1 | Tabs | **My Plugins** and **Search and Scan** | Switching back to **My Plugins** re-reads the list, so plugins found by a scan appear at once. |
| 2 | Search field | Shows only matching plugins | Placeholder *Search plugin, vendor or category*. Matches anywhere in the name, vendor, category or format, regardless of upper and lower case. Empty = all plugins. |
| 3 | Plugin table | One row per plugin | Tooltip *Click ★: favorite (at the top of the plugin menu). Click Hidden: missing from the menus, but stays in projects that use it.* Columns below. |
| 4 | Category | Category of this plugin in the plugin menus | One list per row. Tooltip *Category in the plugin menu. "automatic" uses the vendor's own information.* |
| 5 | Hint | *Favorites are at the very top of the plugin menu, below them the categories and all plugins by vendor. New plugins are found by the "Search and Scan" tab.* | If a change fails, the error message replaces this text. |

**Columns of the table:**

| Column | Content | Click |
|---|---|---|
| **★** | A filled yellow star for favourites, an empty grey star for the others | Makes the plugin a favourite, or no longer a favourite |
| **Name** | Plugin name | – |
| **Vendor** | Manufacturer | – |
| **Format** | **FK**, **VST3** or **LV2** | – |
| **Category** | The category list (element 4) | Opens the list |
| **Hidden** | **visible** or **hidden**. Hidden plugins are shown in grey text in the whole row. | Hides the plugin, or shows it again |

The rows are sorted with the FK plugins first, then by vendor and name. The order cannot be changed.

### 3.1 Favourites

Favourites appear at the top of every plugin menu, in a section **Favorites** ([§5](#5-plugin-menus)). A favourite instrument is also a favourite in the instrument browser and vice versa: both use the same mark ([§6](#6-the-instrument-browser)).

**To mark a favourite:** click the star in its row. Click again to remove the mark.

### 3.2 Hiding plugins

A hidden plugin is left out of all plugin menus and out of the instrument browser. Projects that already use it are not affected: the plugin keeps working there and its window still opens.

**To hide a plugin:** click **visible** in its row; it changes to **hidden**. Click **hidden** to show the plugin again.

> **Tip:** Hide the plugins of a bundle you never use (for example many variants of the same effect) to keep the menus short.

### 3.3 Categories

Every plugin belongs to exactly one category. The plugin menus show one submenu per category, in this order:

**MIDI effects**, **Dynamics**, **EQ**, **Filter**, **Reverb and delay**, **Modulation**, **Distortion**, **Tools**, **Other**, **Instrument**

**Automatic category.** As long as you do not choose one, FK Audio Suite derives the category from the plugin's own information (its category and its name):

| Rule (checked in this order) | Category |
|---|---|
| The plugin is an instrument | **Instrument** |
| Its category contains "MIDI" | **MIDI effects** |
| A word in its category or name is *dynamics*, *compressor*, *limiter*, *gate*, *expander*, *deesser* (also the German words *dynamik*, *kompressor*) | **Dynamics** |
| … *eq*, *equalizer*, *equaliser* | **EQ** |
| … *reverb*, *hall*, *delay*, *echo* | **Reverb and delay** |
| … *distortion*, *saturation*, *saturator*, *overdrive*, *amp*, *fuzz*, *rig* (also *verzerrung*) | **Distortion** |
| … *modulation*, *chorus*, *flanger*, *phaser*, *tremolo*, *vibrato* | **Modulation** |
| … *filter* | **Filter** |
| … *analyzer*, *analyser*, *tools*, *utility*, *meter*, *spatial*, *pitch*, *trim* | **Tools** |
| none of these | **Other** |

Words longer than four letters also match as the start of a longer word (for example *compressors*).

**To choose a category yourself:**

1. Click the **Category** list in the plugin's row.
2. Choose a category.

To return to the automatic category, choose **automatic**.

<!-- FIX F-1504: the list may show "automatic" while the automatic category applies -->
> **Note:** The list always shows the category that currently applies. Whether it was chosen automatically or by you cannot be seen; choosing **automatic** is the way to be sure.

<!-- FIX F-1502: the search may match the category names as shown -->
> **Note:** The search (element 2) compares with the internal, German names of the categories (*Dynamik*, *Hall und Delay*, *Verzerrung*, *Werkzeuge*, *Sonstige*, *MIDI-Effekte*). In the English interface, typing *Dynamics* therefore does not find FK Compressor; *Dynamik* does. Searching for names, vendors and formats works as expected.

Favourites, hidden plugins and categories are saved immediately and cannot be undone with **Ctrl+Z**. Possible messages: *Plugin not found.*, *Unknown category:* *name*.

---

## 4. Search and Scan

**Search and Scan** shows the list of known plugins as the scanner sees it, and starts scans for new plugins.

<!-- FIX F-1501: the FK plugins may be missing from this list or protected against removal -->
<!-- FIX F-1502: the Category column may show the category names of the menus -->
![The Search and Scan tab of the Plugin Manager](images/instruments-and-effects/plugin-manager-search-scan.png)

| # | Element | What it does |
|---|---|---|
| 1 | Tabs | **My Plugins** and **Search and Scan** |
| 2 | Plugin list | All known plugins with the columns **Name**, **Format**, **Category**, **Manufacturer** and **Description**. Plugins on the red list are shown in red at the end (here: *Broken Example.vst3*, [§4.3](#43-crashing-plugins-during-a-scan)). |
| 3 | **Options...** | Menu with the scan and clean-up commands ([§4.2](#42-scanning-for-new-plugins), [§4.4](#44-removing-plugins-from-the-list)) |

### 4.1 The list

- **Sorting:** click a column header to sort by it; click again to reverse the order. **Description** cannot be sorted. The order here does not change the order in **My Plugins** or in the menus.
- **Selecting:** click a row; **Ctrl**+click and **Shift**+click select several.
- **Right-click** a row for **Remove plug-in from list** and **Show folder containing plug-in** (opens the plugin's folder in your file manager; greyed out if the file does not exist).
- **Del** removes the selected rows from the list.
- The **Category** column shows the plugin's own category information, not the menu category of [§3.3](#33-categories); a missing category is shown as **-**.

<!-- FIX F-1502: internal names and FK Trim may disappear from this list -->
> **Note:** The FK plugins are in this list too, with internal category names such as *Dynamik*, *Raum*, *Utility* or *MIDI-Effekt*. The list also shows **FK Trim**, the plugin behind the trim knob and phase button of every channel ([MixConsole §7](mixconsole.md#7-trim-and-phase)); it never appears in menus.

### 4.2 Scanning for new plugins

1. Click **Options...**.
2. Choose **Scan for new or updated VST3 plug-ins** or **Scan for new or updated LV2 plug-ins**.
3. The window **Select folders to scan...** lists the folders that will be searched ([§1](#1-plugin-formats-and-plugin-folders)). Adjust the list if needed:
   - **+** adds a folder (a folder dialog opens).
   - **-** removes the selected folder.
   - **change...** replaces the selected folder with another one.
   - The arrow buttons move the selected folder up or down.
4. Click **Scan** (or press **Return**). **Cancel** (or **Esc**) closes the window without scanning.
5. If a folder looks unsuitable (for example a system folder), a window **Plugin Scanning** warns that scanning folders with other files can take long and cause crashes, and asks *Are you sure you want to scan the folder "*folder*"?*. Click **Scan** to go on or **Cancel** to stop.
6. The window **Scanning for plug-ins...** shows a progress bar and the plugin being tested (*Testing:* name). **Cancel** stops the scan; the plugins found so far stay in the list.

When the scan is done, new plugins appear in the list, in **My Plugins** and in all plugin menus. Only new files and files that changed since the last scan are tested; known plugins are skipped.

<!-- FIX F-1503: folders added here may be remembered for the next scan -->
> **Note:** Folders you add in step 3 are used for this scan only. The next scan starts again with the default folders, so add your own folders again each time. Plugins found in them stay known.

**If plugins fail.** If plugins could not be loaded, a window **Scan complete** lists them under *The following files encountered fatal errors during validation* and/or *The following files appeared to be plugin files, but failed to load correctly*. Without problems, no window appears.

**Other ways to add plugins:** drag plugin files from your file manager onto the list; they are tested and added at once.

### 4.3 Crashing plugins during a scan

Each plugin is tested in a separate helper process, one at a time. If a plugin crashes while it is tested, only the helper process ends; FK Audio Suite stays open and the scan continues with a fresh helper (a crashing plugin gets a second chance). Plugins that still cannot be loaded are named in the window **Scan complete** and are tested again at the next scan.

FK Audio Suite also notes which plugin is being tested. Should the whole program end during a scan, that plugin is put on the red list the next time you open the Plugin Manager. Red entries carry the description *Deactivated after failing to initialise correctly* and are skipped by all later scans.

**To give a red plugin another chance** (for example after updating it): right-click its row, choose **Remove plug-in from list**, then scan again.

If the helper process cannot be started at all, a message says *There are some problems in launching a child-process to scan for plugins.* and suggests temporarily disabling a virus checker or firewall.

### 4.4 Removing plugins from the list

**Options...** offers:

| Entry | What it does |
|---|---|
| **Clear list** | Removes all plugins from the list |
| **Remove all VST3 plug-ins**, **Remove all LV2 plug-ins** | Removes all plugins of one format (greyed out if there are none) |
| **Remove selected plug-in from list** | Removes the selected rows (greyed out without selection) |
| **Remove any plug-ins whose files no longer exist** | Removes plugins whose files were deleted or moved |
| **Show folder containing selected plug-in** | Opens the folder of the selected plugin |

A removed plugin disappears from the menus. Projects that already use it keep it. A scan finds it again as long as its file exists.

<!-- FIX F-1501: these commands may leave the FK plugins alone -->
> **Caution:** **Clear list** and **Remove any plug-ins whose files no longer exist** also remove all **FK** plugins, and you can remove single FK plugins with **Remove plug-in from list**. A scan does not bring them back. They are missing from all menus and the instrument browser until you restart FK Audio Suite; meanwhile sampler tracks cannot be created (*FK Sampler is not registered.*) and trim and phase may fail (*FK Trim is not registered.*). Use **Remove all VST3 plug-ins** or **Remove all LV2 plug-ins** instead of **Clear list**.

Changes in this tab cannot be undone with **Ctrl+Z**.

---

## 5. Plugin menus

Wherever you choose a plugin, FK Audio Suite shows the same kind of menu:

| Part of the menu | Content |
|---|---|
| **Favorites** | Your favourites ([§3.1](#31-favourites)); the section only appears if there are any |
| Category submenus | One submenu per category in the order of [§3.3](#33-categories); empty categories are left out |
| **By vendor** | All plugins of the menu again, one submenu per manufacturer, sorted alphabetically; plugins without a manufacturer under **No vendor** |

- Within a submenu, FK plugins come first, then the others by vendor and name.
- FK plugins appear with their name only (**FK Synth**). Other plugins show their format after two spaces, for example *Name  (VST3)*.
- Hidden plugins are not listed ([§3.2](#32-hiding-plugins)).
- If the menu has nothing to offer, it only shows the greyed-out entry **No plugins found (Plugin Manager: Search and Scan)**.

There are two menus: one with instruments only, one with effects only (audio and MIDI effects).

| Where | Menu |
|---|---|
| **Instrument** button in the toolbar (tooltip *Add instrument track*) | Instruments: new instrument track ([Tracks §3.2](tracks.md#32-instrument-tracks)) |
| **Track › Instrument track** | Instruments: new instrument track |
| **Track › Rack instrument (multi-out, several MIDI tracks)** | Instruments: new rack instrument ([§8](#8-instruments-with-several-outputs)) |
| Inspector, **Replace instrument** button | Instruments: replace the instrument of the track ([§7](#7-choosing-and-replacing-an-instrument)) |
| Empty insert slot (**+**) in the MixConsole or the Inspector | Effects: add an effect ([§9](#9-adding-effects-and-midi-effects)) |

<!-- FIX F-1511: menus with many instruments may create the chosen instrument -->
> **Note:** In the **Track** menu, only the first 500 instruments can be chosen correctly. With more than 500 instrument plugins, choosing one further down in **Track › Instrument track** creates a rack instrument with a different instrument instead, and one further down in **Track › Rack instrument** may open a recently used project. The **Instrument** button in the toolbar is not affected.

---

## 6. The instrument browser

The instrument browser is a searchable list of everything that can play on an instrument track: instrument plugins, instruments from downloaded libraries and from folders with your own SFZ libraries, and your own instrument presets. A double-click creates a new track with the entry.

**To show the instrument browser,** use any of these:

- Press **F10**.
- Choose **View › Instrument browser**.
- Click the **Instruments** tab of the lower zone ([The project window §8](project-window.md#8-lower-zone)).

**F10** and the menu entry also open the lower zone if it is hidden. The list is read again each time the tab is shown.

![The instrument browser with numbered elements](images/instruments-and-effects/instrument-browser.png)

| # | Element | What it does | Details |
|---|---|---|---|
| 1 | Search field | Filters the list as you type | Placeholder *Search: name, vendor, tag (e.g. piano, strings, favorite)*. See [§6.2](#62-searching-and-filtering). |
| 2 | Tag filter | Shows only entries with this tag | Tooltip *Filter by tag*. **All tags** (default), then every tag that occurs, alphabetically. |
| 3 | Favourites only | Shows only favourites while switched on | Tooltip *Show favorites only*. A toggle: click again to show all. |
| 4 | **New Track** | Creates a track with the selected entry | Tooltip *New track with the selected entry (or double-click)* |
| 5 | **Libraries** | Opens the Content Manager | Tooltip *Content Manager: download free libraries*. Libraries you install there and folders with your own libraries you add there appear in the list right away (chapter [Media browser and content](media-browser.md)). |
| 6 | List | One row per entry | Tooltip *Double-click: new track. Star: favorite. Right-click: tags.* |

### 6.1 The list

Each row shows, from left to right:

- a **star**: filled and yellow for favourites, empty and grey for the others;
- the **name** in bold;
- the **kind** and the **source**, for example *Instrument · FK Audio Suite*;
- the **tags**, separated by commas.

| Kind | Entries | Source | Automatic tags |
|---|---|---|---|
| **Instrument** | Every instrument plugin that is not hidden ([§3.2](#32-hiding-plugins)) | Vendor | **Plugin**, the format (**FK**, **VST3**, **LV2**), the vendor |
| **Library** | Every instrument of the libraries installed with the Content Manager and of the folders with your own libraries added there | Library | **Library**, the library name, the names of the sub-folders the instrument sits in (for example *Strings*) |
| **Preset** | Your own presets of instrument plugins ([§11](#11-presets)) | Plugin | **Preset**, the plugin name |

Favourites come first, then all entries by name.

<!-- FIX F-1505: the hint may name a way to save instrument presets -->
If nothing matches, the list shows *Nothing found. The Content Manager downloads libraries, your own presets are made by right-clicking an insert > Presets.*

### 6.2 Searching and filtering

- Type one or more words into the search field. An entry is shown if **every** word occurs somewhere in its name, source or tags, regardless of upper and lower case. Example: *fk synth* finds **FK Synth**, *strings* finds all entries with the tag *Strings*.
- Put words in double quotes to search for them as one phrase: *"grand piano"*.
- The tag filter, the favourites button and the search work together.

<!-- FIX F-1508: the placeholder may no longer suggest "favorite" as a search word -->
> **Note:** The search does not know whether an entry is a favourite: typing *favorite* finds only entries with that word in their name or tags. Use the favourites button (3) instead.

### 6.3 Creating a track

**To create a track with an entry,** do one of these:

- Double-click the entry.
- Select it and click **New Track**.
- Right-click it and choose **New track with this**.

Without a selection, **New Track** shows *Select an entry in the list first.*

| Kind | Result |
|---|---|
| **Instrument** | An instrument track with this plugin, named like the plugin (for example **FK Synth**) |
| **Library** | An FK Sampler track that plays the library instrument, named after the instrument; the same as **Track › Instrument from library** ([Tracks §3.2](tracks.md#32-instrument-tracks)) |
| **Preset** | An instrument track with the preset's plugin, named after the preset; then the preset is loaded |

<!-- FIX F-1506: tracks from the browser may get a number like tracks from the menu -->
> **Note:** Tracks created from the browser get no number. **Track › Instrument track** would name the same track **FK Synth 5**.

The new track is added like any instrument track ([Tracks §3](tracks.md#3-adding-tracks)). If it cannot be created, a window **Error** explains why, for example *Instrument not found.*

<!-- FIX F-506: creating a track may become a single editing step -->
Creating a track is undone with **Ctrl+Z**; a track with a preset needs one more **Ctrl+Z** (the preset is loaded as a separate step *Load preset*).

### 6.4 Favourites and tags

**To mark a favourite,** click the star at the left of the row, or right-click the row and choose **Mark as favorite**. To remove the mark, click the star again or choose **Remove favorite**.

For instrument plugins, this is the same favourite as in the Plugin Manager ([§3.1](#31-favourites)): the plugin also moves to the top of the instrument menus.

**To add your own tag:**

1. Right-click the entry and choose **Add tag...**.
2. In the window **Tag** (*New tag for this entry:*), type the tag.
3. Click **OK** (or press **Return**). **Cancel** (or **Esc**) adds nothing.

The tag appears in the row and in the tag filter. Spaces at the start and end are removed; an empty tag is refused (*Empty tag.*). An entry never shows the same tag twice.

**To remove one of your tags:** right-click the entry and choose **Remove own tag** › the tag.

<!-- FIX F-1507: the submenu may list only your own tags -->
> **Note:** **Remove own tag** lists all tags of the entry, including the automatic ones. Choosing an automatic tag shows *Only your own tags can be removed.*

<!-- FIX F-102: folder and file names may become English -->
Tags and the favourites of library and preset entries are stored in the file `Bibliothek.json` in the folder **FKAudioSuite** of your user profile ([Getting started §7](getting-started.md#7-where-fk-audio-suite-keeps-its-files)); favourites of instrument plugins are stored with the plugin list ([§1](#1-plugin-formats-and-plugin-folders)). They apply to all projects and cannot be undone with **Ctrl+Z**.

---

## 7. Choosing and replacing an instrument

Every instrument track has exactly one instrument. You choose it when you create the track ([Tracks §3.2](tracks.md#32-instrument-tracks), [§6](#6-the-instrument-browser)).

**To open the instrument's window:** click the open button of the instrument in the Inspector or in the track header, or double-click the instrument name in the Inspector ([Tracks §5.1](tracks.md#51-instrument-tracks)).

**To replace the instrument:**

1. Select the track.
2. In the Inspector, click the replace button next to the instrument name (tooltip *Replace instrument: another instrument on this track*).
3. Choose the new instrument in the instrument menu ([§5](#5-plugin-menus)).

- The new instrument takes the old one's place, in front of the inserts. Inserts, input, output, sends and clips stay as they are.
- The new instrument starts with its default settings; the settings of the old one are gone (save a preset first if you want to keep them, [§11](#11-presets)).
- Replacing is an editing step (*Replace instrument*); **Ctrl+Z** brings back the old instrument.

The replace button is greyed out while the track is baked. Rack instruments cannot be replaced ([§8](#8-instruments-with-several-outputs)). Messages:

| Message | Cause |
|---|---|
| *Instrument not found:* *id* | The chosen instrument is no longer known |
| *Could not load the instrument:* *name* | The plugin failed to load |
| *The track plays a rack instrument; the instrument belongs to the rack, not the track.* | The track belongs to a rack instrument |
| *"*Track*" is baked. To edit it, unbake it first (track header or inspector).* | The track is baked |

---

## 8. Instruments with several outputs

Some instruments have more than one stereo output (multi-out), for example to send each drum of a kit to its own mixer channel. **FK Sampler** has eight stereo outputs ([§14.2](#142-fk-sampler)); **FK Synth** has one.

- **On an instrument track**, only the first output (1+2) plays. FK Audio Suite switches the other outputs off when it creates the track or replaces its instrument, and the setting is saved with the project. What a plugin sends to the other outputs is not heard (FK Sampler plays it on output 1+2 instead).
- **As a rack instrument**, each output can get its own channel in the mixer. Create it with **Track › Rack instrument (multi-out, several MIDI tracks)** and switch outputs on with the **Outputs** button in the Inspector. Details: [Tracks §3.3](tracks.md#33-rack-instruments-several-midi-tracks-one-instrument) and [Tracks §5.2](tracks.md#52-rack-instruments).

The instrument of a rack opens with the open button in the Inspector of any of its tracks. It cannot be replaced; create a new rack instrument instead.

---

## 9. Adding effects and MIDI effects

Effects go into the insert slots of a track: click an empty slot (**+**) in the MixConsole or in the Inspector and choose an effect ([MixConsole §4.1](mixconsole.md#41-adding-an-effect)).

- Audio effects always go behind the last insert of the track.
- **MIDI effects** (category **MIDI effects**: **FK Transpose**, **FK Chord**, **FK Arpeggiator** and plugins whose own category contains "MIDI") go in front of the instrument, behind any MIDI effects already there. They change the notes before the instrument plays them, so they only make sense on instrument tracks and on the MIDI tracks of a rack instrument. Audio passes through them unchanged.

<!-- FIX F-1409: inserts may be reordered by dragging and replaced via the context menu -->
Inserts cannot be reordered or replaced; see [MixConsole §4.3](mixconsole.md#43-changing-the-order-or-replacing-an-effect). Bypass, remove and sidechain: [MixConsole §4.2](mixconsole.md#42-the-context-menu-of-an-insert) and [§13](mixconsole.md#13-sidechain).

---

## 10. Plugin windows and controls

Clicking a used insert slot opens the plugin's window; how these windows behave (one per insert, closing by themselves, error messages) is described in [MixConsole §5](mixconsole.md#5-plugin-windows). Instrument windows open from the Inspector or the track header ([§7](#7-choosing-and-replacing-an-instrument)).

**Windows of the FK plugins** all look alike: a header with the plugin name, below it the controls in framed sections with a title. The window has a fixed size. The controls work like this:

| Control | Looks like | How to use it | Tooltip |
|---|---|---|---|
| Knob | Round knob, name above, value with unit below | Drag up/right to increase, down/left to decrease. **Double-click** sets the default value. **Ctrl**+drag for fine adjustment. Click the value below the knob to type a new value. | *name (double-click: default value, Ctrl+drag: fine)*, or *name*: *explanation* on knobs with an explanation |
| Switch | Toggle button with the name | Click to switch on or off | *name on/off*, or *name*: *explanation* |
| List | Drop-down field | Click and choose a value | The parameter name, or *name*: *explanation* |
| **GR** meter | Vertical bar filling from the top | Shows the current gain reduction (scale 0–24 dB) | **GR** |
| Status line | Dark display field | Shows information, cannot be changed | – |
| Button | Button with a label (**Load...**) | Click | – |

All knobs, switches and lists are plugin parameters: they can be automated ([Automation](automation.md)) and linked to a MIDI controller ([§12](#12-midi-learn-for-plugin-parameters)).

**Plugins without their own window** get a plain window with one control per parameter.

The built-in plugins have no Lite or Pro edition: all their functions are always available.

---

## 11. Presets

A preset stores all settings of a plugin under a name, so you can use them again on any track and in any project.

**Where you save and load presets:** right-click a used insert slot (MixConsole or Inspector) and open **Presets**. The submenu offers **Save current settings as preset...**, your presets under **Own presets**, **Delete preset** › *name* and, for plugins that bring their own programs, **Factory presets of the plugin** › … . The entries are explained in [MixConsole §4.2](mixconsole.md#42-the-context-menu-of-an-insert).

**How presets behave:**

- Presets belong to the **plugin**, not to the track or the project: every instance of the same plugin, in every project, offers them.
- A preset can only be loaded into the plugin it was saved from. Another plugin, even one with a similar name, refuses it (*The preset belongs to a different plugin.*).
- Characters that are not allowed in file names are removed from the name. Saving under an existing name replaces that preset without asking. An empty name is refused (*The preset needs a name.*).
- Presets are listed in natural order (*Preset 2* before *Preset 10*).
- Loading a preset (*Load preset*) or a factory program (*Load program*) is an editing step. Saving and deleting change files only and cannot be undone; deleting does not ask.
- The FK plugins have no factory programs; their **Presets** submenu has no **Factory presets of the plugin** entry.

<!-- FIX F-101: all settings may move into one folder -->
**Where presets are stored.** Each preset is a file *name*`.fkpreset` in a folder per plugin, named *vendor* `-` *plugin*:

| System | Folder |
|---|---|
| Linux | `~/.config/FK Audio Suite/Presets/`*vendor* `-` *plugin*`/` |
| Windows | `%APPDATA%\FK Audio Suite\Presets\`*vendor* `-` *plugin*`\` |

Example: `~/.config/FK Audio Suite/Presets/FK Audio Suite - FK Compressor/Vocal.fkpreset`. To use your presets on another computer, copy these folders.

<!-- FIX F-1505: instruments may get a preset menu -->
**Instrument presets.** The instrument of a track does not sit in an insert slot, so there is currently no menu to save, load or delete presets of an instrument, and its factory programs can only be chosen in the plugin's own window (if it offers them). Instrument presets that already exist in the preset folder appear in the instrument browser as **Preset** entries; double-clicking one creates a track with the instrument and loads the preset ([§6.3](#63-creating-a-track)).

---

## 12. MIDI Learn for plugin parameters

Every knob, switch and list of a plugin can be controlled by a knob, fader or pad of a MIDI controller.

1. Choose **Studio › MIDI Learn**, or click the MIDI Learn button in the toolbar (tooltip *MIDI Learn: switch on, then touch a control in the DAW and move the hardware control*). The toolbar shows *Touch a control in the DAW (plugin or mixer)*.
2. In the plugin window, move the control you want to link. The hint changes to *Now move the hardware knob or pad*.
3. Move the hardware control.

The link is saved with the project. **Studio › MIDI mappings...** lists and removes links. More: [Automation §10](automation.md#10-midi-learn-and-automation) and the chapter [Studio connections and settings](studio-and-settings.md).

---

## 13. Latency, crashes and missing plugins

**Latency.** Some plugins delay the signal while they work. **FK Limiter** looks 5 ms ahead and **FK Distortion** works at double sample rate; both report their delay to FK Audio Suite like other plugins do, and FK Audio Suite plays all tracks in time. There is no display of plugin latency.

**Crashes while you work.** Only the scan runs in a separate process ([§4.3](#43-crashing-plugins-during-a-scan)). During normal work, plugins run inside FK Audio Suite: a plugin that crashes takes the program with it. A crash report is written ([Getting started §8](getting-started.md#8-when-something-goes-wrong)); unsaved changes may be recovered from the automatic backup (chapter [Projects](projects.md)).

<!-- FIX F-307: opening a project may list missing files and plugins -->
**Missing plugins.** If a project uses a plugin that is not installed on this computer, the project still opens, without a message. The insert keeps its place and its settings in the project, but stays silent; clicking it shows *Plugin is not loaded:* *name*. Install the plugin, scan ([§4](#4-search-and-scan)) and open the project again.

---

## 14. Built-in instruments and effects

FK Audio Suite includes these plugins. They are always available (format **FK**, vendor **FK Audio Suite**):

| Plugin | Kind | Menu category | Section |
|---|---|---|---|
| **FK Synth** | Instrument | Instrument | [§14.1](#141-fk-synth) |
| **FK Sampler** | Instrument | Instrument | [§14.2](#142-fk-sampler) |
| **FK EQ** | Effect | EQ | [§14.3](#143-fk-eq) |
| **FK Compressor** | Effect, sidechain input | Dynamics | [§14.4](#144-fk-compressor) |
| **FK Limiter** | Effect | Dynamics | [§14.5](#145-fk-limiter) |
| **FK Gate** | Effect, sidechain input | Dynamics | [§14.6](#146-fk-gate) |
| **FK Distortion** | Effect | Distortion | [§14.7](#147-fk-distortion) |
| **FK Delay** | Effect | Reverb and delay | [§14.8](#148-fk-delay) |
| **FK Reverb** | Effect | Reverb and delay | [§14.9](#149-fk-reverb) |
| **FK Gain** | Effect | Tools | [§14.10](#1410-fk-gain) |
| **FK Transpose** | MIDI effect | MIDI effects | [§14.11](#1411-fk-transpose) |
| **FK Chord** | MIDI effect | MIDI effects | [§14.12](#1412-fk-chord) |
| **FK Arpeggiator** | MIDI effect | MIDI effects | [§14.13](#1413-fk-arpeggiator) |
| **FK Graphic EQ 10** | Effect | EQ | [§14.14](#1414-fk-graphic-eq-10) |
| **FK Graphic EQ 30** | Effect | EQ | [§14.15](#1415-fk-graphic-eq-30) |
| **FK Dynamic EQ** | Effect | EQ | [§14.16](#1416-fk-dynamic-eq) |
| **FK Tube Compressor** | Effect, sidechain input | Dynamics | [§14.17](#1417-fk-tube-compressor) |
| **FK Multiband Compressor** | Effect, sidechain input | Dynamics | [§14.18](#1418-fk-multiband-compressor) |
| **FK Expander** | Effect, sidechain input | Dynamics | [§14.19](#1419-fk-expander) |
| **FK De-Esser** | Effect | Dynamics | [§14.20](#1420-fk-de-esser) |
| **FK Transient Shaper** | Effect | Dynamics | [§14.21](#1421-fk-transient-shaper) |
| **FK Clipper** | Effect | Dynamics | [§14.22](#1422-fk-clipper) |
| **FK Mass** | Effect | Dynamics | [§14.23](#1423-fk-mass) |
| **FK Channel Strip** | Effect | Dynamics | [§14.24](#1424-fk-channel-strip) |
| **FK Tape** | Effect | Distortion | [§14.25](#1425-fk-tape) |
| **FK Bitcrusher** | Effect | Distortion | [§14.26](#1426-fk-bitcrusher) |
| **FK Tube Delay** | Effect | Reverb and delay | [§14.27](#1427-fk-tube-delay) |
| **FK Convolution Reverb** | Effect | Reverb and delay | [§14.28](#1428-fk-convolution-reverb) |
| **FK Chorus** | Effect | Modulation | [§14.29](#1429-fk-chorus) |
| **FK Flanger** | Effect | Modulation | [§14.30](#1430-fk-flanger) |
| **FK Phaser** | Effect | Modulation | [§14.31](#1431-fk-phaser) |
| **FK Tremolo** | Effect | Modulation | [§14.32](#1432-fk-tremolo) |
| **FK Rotary** | Effect | Modulation | [§14.33](#1433-fk-rotary) |
| **FK Pitch Shifter** | Effect | Modulation | [§14.34](#1434-fk-pitch-shifter) |
| **FK Auto Filter** | Effect | Filter | [§14.35](#1435-fk-auto-filter) |
| **FK Stereo Enhancer** | Effect | Tools | [§14.36](#1436-fk-stereo-enhancer) |
| **FK Tuner** | Effect | Tools | [§14.37](#1437-fk-tuner) |
| **FK Meter** | Effect | Tools | [§14.38](#1438-fk-meter) |
| **FK Test Generator** | Effect | Tools | [§14.39](#1439-fk-test-generator) |

**Presets.** Every plugin window has a **Presets** list at the top right with the factory presets of the plugin (tooltip *Factory presets: sets all controls of the plugin*). Choosing one sets all controls; **Default** puts everything back to the normal state. A preset does not touch the **Ext. Sidechain** switch. The same presets are in the insert slot's menu under **Factory presets of the plugin** ([§11](#11-presets)); there, loading one is an undo step. FK Meter and FK Sampler have none.

**Display.** Most plugins show at the top what they are doing: level and gain reduction, echoes, the decay of the reverb, the movement of a modulation, a spectrum with a curve. You can work directly in these displays: drag sideways or up and down (a small line at the bottom right says what dragging changes), hold **Shift** for fine steps, and double-click to set the dragged controls back.

All of them work in stereo. The numbers in the pictures mark the sections of each window; the tables list every control of a section with its range and default value. The tooltip explanations of the controls are quoted where a control has one.

### 14.1 FK Synth

A classic subtractive synthesizer: two oscillators, a resonant low-pass filter and one envelope each for the filter and the volume. It plays up to 16 notes at the same time.

![FK Synth](images/instruments-and-effects/fk-synth.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Oscillators** | **Osc 1 Wave** | **Sine**, **Saw**, **Square**, **Triangle** | **Saw** | Waveform of oscillator 1 |
| | | **Osc 2 Wave** | as Osc 1 | **Saw** | Waveform of oscillator 2 |
| | | **Osc 2 Detune** | −100 to +100 ct | 7 ct | Tunes oscillator 2 against oscillator 1, in cents (1/100 semitone); a few cents give a wider sound |
| | | **Osc Mix** | 0 to 1 | 0.5 | Balance: 0 = only oscillator 1, 1 = only oscillator 2 |
| 2 | **Filter** | **Cutoff** | 20 to 20000 Hz | 2000 Hz | Frequency above which the low-pass filter removes the highs |
| | | **Resonance** | 0 to 1 | 0.2 | Emphasis around the cutoff frequency |
| | | **Filter Env** | −4 to +4 oct | 2 oct | How far the filter envelope moves the cutoff, in octaves; negative values move it down |
| 3 | **Filter envelope** | **Filter Attack** | 1 to 5000 ms | 5 ms | Time to open the filter fully after a key is pressed |
| | | **Filter Decay** | 1 to 5000 ms | 300 ms | Time to fall to the sustain level |
| | | **Filter Sustain** | 0 to 1 | 0.3 | Level held while the key is down |
| | | **Filter Release** | 1 to 5000 ms | 300 ms | Time to fall back after the key is released |
| 4 | **Amp envelope** | **Amp Attack** | 1 to 5000 ms | 5 ms | Fade-in time of the volume |
| | | **Amp Decay** | 1 to 5000 ms | 100 ms | Time to fall to the sustain level |
| | | **Amp Sustain** | 0 to 1 | 0.8 | Volume held while the key is down |
| | | **Amp Release** | 1 to 5000 ms | 200 ms | Fade-out time after the key is released |
| 5 | **Output** | **Master** | −36 to +6 dB | −9 dB | Overall volume |

**Playing:**

- The velocity sets the volume of each note.
- The **pitch bend** wheel bends all notes by up to ±2 semitones.
- The **modulation wheel** (CC 1) adds vibrato: fully up, the pitch moves by ±50 cents, 5.5 times per second.
- Left and right carry the same signal.

### 14.2 FK Sampler

A sampler for instruments in the SFZ format: an `.sfz` file describes which audio files play on which keys and velocities. FK Sampler plays up to 64 voices. It is also the instrument behind library instruments, sampler tracks from audio files and drum kits ([Tracks §3.2](tracks.md#32-instrument-tracks), [Drum Editor](drum-editor.md)).

![FK Sampler](images/instruments-and-effects/fk-sampler.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Instrument** | **Load...** | – | – | Opens the file dialog **Choose SFZ instrument** (only `.sfz` files). It starts in the folder of the loaded file. |
| | | Status line | – | – | Without a file: *No SFZ file loaded. Load... chooses a file.* With a file: *file name* \| *n* **regions** \| *n* **voices** (regions in the file, notes sounding right now) |
| 2 | **Output** | **Volume** | −36 to +12 dB | 0 dB | Overall volume |

**To load an SFZ instrument:**

1. Click **Load...**.
2. Choose an `.sfz` file and click **Open**.

The status line shows the file name and the number of regions. While the file loads, the sampler is silent for a moment.

- FK Sampler reacts to notes, controllers (CC), pitch bend, channel and polyphonic aftertouch, and *All notes off*. What they do depends on the SFZ file.
- The project stores the **full path** of the SFZ file. If the file or its samples are moved or deleted, the track stays silent after the project is opened again.
- **Outputs:** FK Sampler has eight stereo outputs (**Output 1+2** to **Output 15+16**). An SFZ file chooses them per region with `output=0` to `output=7`. On a normal instrument track all regions play on output 1+2. Use a rack instrument to mix the outputs separately ([§8](#8-instruments-with-several-outputs)).

<!-- FIX F-1509: loading errors may be shown in a message -->
> **Note:** If a file cannot be loaded, no message appears; the status line keeps showing the previous state. The reason is only written to the log file: *SFZ file not found:* *path* or *SFZ file contains no playable regions:* *file*.

### 14.3 FK EQ

A parametric equalizer with eight bands, a high-pass and a low-pass filter. Every band can be a bell, a shelf or a notch and can work on the whole signal, only on the middle or only on the sides (**Mode**).

![FK EQ](images/instruments-and-effects/fk-eq.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Frequency response** | Graph | – | – | The curve shows the sum of all bands over the spectrum of the signal. Every band that is switched on has a round handle: drag it to change frequency and gain, use the mouse wheel on it for Q, double-click it to set its gain back to 0 dB. Clicking a handle selects the band in the band strip below. |
| 2 | **Bands** | Graph | – | – | One column per band (1 to 8) with its switch and its settings. All bands have the same controls; the rows below list them for band 1. Default frequencies of bands 1 to 8: 60, 100, 250, 500, 1000, 3000, 6000 and 10000 Hz; band 2 starts as **Low Shelf**, band 8 as **High Shelf**, all others as **Bell**. |
|  |  | **On** | on/off | on | Switches the band on or off |
|  |  | **Type** | **Bell**, **Low Shelf**, **High Shelf**, **Notch** | see above | **Bell** raises or lowers around the frequency, the shelves everything below or above it, **Notch** removes a narrow range |
|  |  | **Mode** | **Stereo**, **Mid**, **Side** | Stereo | **Stereo**: the whole signal. **Mid**: only what is the same left and right. **Side**: only the difference between left and right |
|  |  | **Freq** | 20 to 20000 Hz | see above | Frequency of the band |
|  |  | **Gain** | −18 to 18 dB | 0 dB | Boost or cut (not for **Notch**) |
|  |  | **Q** | 0.10 to 10 | 0.71 | Width of the band: higher = narrower |
| 3 | **High-pass** | **HP On** | on/off | off | Switches the high-pass filter on |
|  |  | **HP Freq** | 20 to 1000 Hz | 80 Hz | Everything below this frequency is removed |
|  |  | **HP Slope** | **12 dB/Oct**, **24 dB/Oct**, **48 dB/Oct** | 12 dB/Oct | Steepness of the high-pass filter |
| 4 | **Low-pass** | **LP On** | on/off | off | Switches the low-pass filter on |
|  |  | **LP Freq** | 1000 to 20000 Hz | 18000 Hz | Everything above this frequency is removed |
|  |  | **LP Slope** | **12 dB/Oct**, **24 dB/Oct**, **48 dB/Oct** | 12 dB/Oct | Steepness of the low-pass filter |
| 5 | **Output** | **Output** | −24 to 24 dB | 0 dB | Output level |

### 14.4 FK Compressor

A clean, digital compressor: it lowers the level when the signal gets louder than the threshold. With a sidechain, another track can control it ([MixConsole §13](mixconsole.md#13-sidechain)). **Lookahead** adds latency.

![FK Compressor](images/instruments-and-effects/fk-compressor.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Curve** | Graph | – | – | The curve shows the output level for every input level with the current settings. While signal arrives, a dot marks the current input level on the curve. |
| 2 | **Dynamics** | **Threshold** | −60 to 0 dB | −18 dB | Level above which the processor starts to work |
|  |  | **Ratio** | 1 to 20 :1 | 4 :1 | Strength of the reduction above the threshold |
|  |  | **Knee** | 0 to 24 dB | 6 dB | Range around the threshold in which the reduction sets in gradually; 0 = abrupt |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |
| 3 | **Time** | **Attack** | 0.1 to 200 ms | 10 ms | How fast it reacts when the level rises |
|  |  | **Release** | 5 to 2000 ms | 100 ms | How fast it lets go when the level falls |
|  |  | **Lookahead** | 0 to 10 ms | 0 ms | *Delays the signal so the compressor reacts before a peak arrives. Catches fast transients; adds latency, so leave at 0 while recording* |
| 4 | **Sidechain** | **Ext. Sidechain** | on/off | off | *Measure the level of another track (e.g. the kick ducks the bass). Source: right-click the insert slot, then Sidechain source* |
|  |  | **SC High Pass** | Off to 500 Hz | Off | *The compressor ignores everything below this frequency when measuring. Keeps kick and bass from pulling the whole mix down* |
| 5 | **Output** | **Makeup** | 0 to 24 dB | 0 dB | Raises the output to make up for the reduction |
|  |  | **Auto Makeup** | on/off | off | *Makes up for the level the compression takes away, depending on threshold and ratio* |
|  |  | **Mix** | 0 to 100 % | 100 % | *Blends the uncompressed signal back in (parallel compression): dense but still lively* |

### 14.5 FK Limiter

A limiter keeps the level below a ceiling, for example on the sum of a mix. It looks ahead so it can react before a peak arrives, and with **True Peak** it also catches peaks between the samples.

![FK Limiter](images/instruments-and-effects/fk-limiter.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The input level of the last 10 seconds (blue, newest at the right), the gain reduction hanging from the top (orange) and the ceiling as a line. Drag up or down in the display to move the ceiling. |
| 2 | **Limiter** | **Input** | 0 to 24 dB | 0 dB | *Raises the level into the limiter: more input, louder and denser* |
|  |  | **Ceiling** | −12 to 0 dB | −0.3 dB | *Maximum output level; nothing gets past it* |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |
| 3 | **Release** | **Release** | 10 to 1000 ms | 100 ms | *How fast the level comes back after a peak. Short: loud but can distort bass. Long: clean but can pump* |
|  |  | **Auto Release** | on/off | off | *Adapts the release to the material: single hits recover quickly, dense passages are held longer* |
|  |  | **True Peak** | on/off | on | *Also catches peaks between the samples, so the converter and MP3 encoders do not clip. Recommended on the master* |

### 14.6 FK Gate

A gate lowers the signal while it is quieter than a threshold, for example to silence the noise between drum hits. With a sidechain, another track opens it ([MixConsole §13](mixconsole.md#13-sidechain)).

![FK Gate](images/instruments-and-effects/fk-gate.png)

| # | Section | Control | Range | Default | What it does (tooltip) |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The input level of the last 10 seconds (blue, newest at the right), the gain reduction hanging from the top (orange) and the threshold as a line. Drag up or down in the display to move the threshold. |
| 2 | **Gate** | **Threshold** | −80 to 0 dB | −40 dB | *The gate closes below this level* |
| | | **Range** | −80 to 0 dB | −80 dB | *How far it attenuates: -80 dB = closed, -10 dB = just quieter* |
| | | **Hysteresis** | 0 to 12 dB | 6 dB | *Closes only this far below the threshold: prevents chattering* |
| | | **Ext. Sidechain** | on/off | off | *Open by another track (e.g. the bass opens with the kick). Source: right-click the insert slot, then Sidechain source*. Switched automatically with the sidechain source. |
| | | **GR** meter | 0 to 24 dB | – | Current attenuation. The insert slot shows no bar for FK Gate. |
| 3 | **Time** | **Attack** | 0.05 to 50 ms | 0.5 ms | *How fast it opens: short = the attack stays crisp* |
| | | **Hold** | 0 to 500 ms | 50 ms | *Stays open this long after the level drops below the threshold* |
| | | **Release** | 5 to 2000 ms | 150 ms | *How slowly it closes: long = natural decay* |

The gate listens to the average of the left and right channel (of its own track, or of the sidechain source).

### 14.7 FK Distortion

Saturation and distortion with three characters, a tone filter and a dry/wet mix. It works internally at double sample rate, which keeps the added overtones clean.

![FK Distortion](images/instruments-and-effects/fk-distortion.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Curve** | Graph | **Input** −1 to 1, **Output** −1 to 1 | – | Shows how the current **Drive**, **Shape** and **Output** bend the waveform |
| 2 | **Distortion** | **Drive** | 0 to 40 dB | 12 dB | How hard the signal is driven into the distortion |
| | | **Shape** | **Soft**, **Hard**, **Tube** | **Soft** | Character: soft rounding, hard clipping or tube-like |
| | | **Tone** | 500 to 20000 Hz | 8000 Hz | Low-pass filter on the distorted signal: lower = darker |
| 3 | **Output** | **Output** | −24 to +12 dB | −6 dB | Level of the distorted signal |
| | | **Mix** | 0 to 100 % | 100 % | Share of the distorted signal; the rest is the unchanged input |

### 14.8 FK Delay

A stereo delay with tempo sync, separate times for left and right, ping-pong, filters in the feedback path, modulation and ducking.

![FK Delay](images/instruments-and-effects/fk-delay.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The echoes over time: the original at the left, then every repeat, left channel above the line and right channel below it, each quieter by the feedback. Drag sideways to change the time (the note value when synced), up or down to change **Feedback**. |
| 2 | **Time** | **Sync** | on/off | on | *Time in the project's tempo (note value) instead of milliseconds* |
|  |  | **Note** | **1/32**, **1/16T**, **1/16**, **1/16.**, **1/8T**, **1/8**, **1/8.**, **1/4T**, **1/4**, **1/4.**, **1/2**, **1/1** | 1/8. | *Note value when synced: . = dotted, T = triplet* |
|  |  | **Time** | 1 to 2000 ms | 375 ms | *Time in milliseconds when Sync is off* |
|  |  | Display | – | – | The delay time in milliseconds that results from the settings |
| 3 | **Repeats** | **Feedback** | 0 to 95 % | 35 % | *How much of the echo is fed back: more = more repeats* |
|  |  | **Ping-Pong** | on/off | off | *Echoes alternate between left and right* |
|  |  | **Low Cut** | 20 to 2000 Hz | 120 Hz | *Each repeat gets thinner: keeps the bass clean* |
|  |  | **High Cut** | 1000 to 20000 Hz | 6000 Hz | *Each repeat gets duller, like a tape echo* |
| 4 | **Stereo and movement** | **R Time** | 50 to 150 % | 100 % | *Time of the right channel against the left. Away from 100 % the echoes spread across the stereo field* |
|  |  | **Mod Depth** | 0 to 100 % | 0 % | *Lets the echo time drift slowly: the repeats shimmer like a chorus* |
|  |  | **Mod Rate** | 0.05 to 5 Hz | 0.50 Hz | *Speed of the drift* |
| 5 | **Output** | **Ducking** | 0 to 100 % | 0 % | *Lowers the echo while the signal plays and lets it come up in the gaps* |
|  |  | **Mix** | 0 to 100 % | 30 % | *Amount of echo. On an FX track (send) use 100 %* |

### 14.9 FK Reverb

An algorithmic reverb with seven kinds of space, from a small room to a cathedral, plus plate and ambience. **Classic** is the reverb of earlier versions; projects saved with them open with it and sound as before.

![FK Reverb](images/instruments-and-effects/fk-reverb.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | How the reverb dies away: the original at the left, the gap of the pre-delay, the first reflections (green) and the tail falling to −60 dB after the decay time (blue); the yellow line shows the highs, which die away faster with more damping. Drag sideways to change **Decay** (at the far left: **Pre-Delay**), up or down to change **Mix**. |
| 2 | **Room** | **Room Type** | **Classic**, **Room**, **Chamber**, **Hall**, **Cathedral**, **Plate**, **Ambience** | Hall | *The kind of space: Room, Chamber, Hall and Cathedral grow in size, Plate is a dense metal plate without early reflections, Ambience adds space without an audible tail. Classic is the reverb of earlier versions* |
|  |  | **Pre-Delay** | 0 to 250 ms | 20 ms | *Gap before the first reflections: separates the voice from the room* |
|  |  | **Decay** | 0.20 to 20 s | 2 s | *Reverb time: how long until the tail has decayed by 60 dB* |
|  |  | **Size** | 50 to 150 % | 100 % | *Room size: spacing of the reflections* |
|  |  | **Early / Late** | 0 to 100 % | 50 % | *Balance between the first reflections off the walls and the tail. Left: only tail, far away. Right: only reflections, close and dry* |
| 3 | **Tone** | **Damping** | 1000 to 20000 Hz | 8000 Hz | *Highs decay faster: lower = darker, warmer* |
|  |  | **Bass Decay** | 50 to 200 % | 100 % | *Reverb time of the bass against the mids. Above 100 %: big and warm. Below: tight, does not boom* |
|  |  | **Low Cut** | 20 to 1000 Hz | 80 Hz | *Keeps bass out of the reverb so it does not boom* |
|  |  | **High Cut** | 1000 to 20000 Hz | 20000 Hz | *Removes highs from the whole reverb, also from the first reflections* |
| 4 | **Character** | **Diffusion** | 0 to 100 % | 70 % | *Density: low = single echoes, high = smooth cloud* |
|  |  | **Modulation** | 0 to 100 % | 30 % | *Slight movement against a metallic sound* |
|  |  | **Width** | 0 to 100 % | 100 % | *Stereo width of the reverb* |
| 5 | **Output** | **Ducking** | 0 to 100 % | 0 % | *Lowers the reverb while the signal plays and lets it bloom in the gaps: lots of space without washing out the voice* |
|  |  | **Freeze** | on/off | off | *Holds the current tail endlessly and takes no new input* |
|  |  | **Mix** | 0 to 100 % | 25 % | *Amount of reverb. On an FX track (send) use 100 %* |

### 14.10 FK Gain

Changes the level, for example to balance a loud plugin. Changes are smoothed over 20 ms, so turning the knob does not click.

![FK Gain](images/instruments-and-effects/fk-gain.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Level** | **Gain** | −24 to +24 dB | 0 dB | Level change |

### 14.11 FK Transpose

Transposes all notes and shifts their velocity before they reach the instrument.

![FK Transpose](images/instruments-and-effects/fk-transpose.png)

| # | Section | Control | Range | Default | What it does (tooltip) |
|---|---|---|---|---|---|
| 1 | **MIDI** | **Transpose** | −24 to +24 st | 0 st | *Semitones, +/-2 octaves* |
| | | **Velocity** | −64 to +64 | 0 | *Shift the velocity of all notes* |

- Notes that would fall below the lowest or above the highest MIDI note (0–127) are left out.
- The velocity stays between 1 and 127.
- Moving **Transpose** while notes are held does not leave hanging notes: each note ends on the pitch it started with.

### 14.12 FK Chord

Plays a chord for every note you play: the played note is the root.

![FK Chord](images/instruments-and-effects/fk-chord.png)

| # | Section | Control | Range | Default | What it does (tooltip) |
|---|---|---|---|---|---|
| 1 | **Chord** | **Chord** | see below | **Major** | *A chord above every played note* |

| Chord | Notes above the root (semitones) |
|---|---|
| **Major** | 4, 7 |
| **Minor** | 3, 7 |
| **Sus4** | 5, 7 |
| **Maj7** | 4, 7, 11 |
| **Min7** | 3, 7, 10 |
| **Dom7** | 4, 7, 10 |
| **Power** | 7, 12 |
| **Octave** | 12 |

All chord notes get the velocity of the played note. Notes above the highest MIDI note (127) are left out.

### 14.13 FK Arpeggiator

Plays the held notes one after another in a rhythm.

![FK Arpeggiator](images/instruments-and-effects/fk-arpeggiator.png)

<!-- FIX F-1510: the note values may be listed in order of length -->
| # | Section | Control | Range | Default | What it does (tooltip) |
|---|---|---|---|---|---|
| 1 | **Arpeggio** | **Rate** | **1/4**, **1/8**, **1/8 Triplet**, **1/16**, **1/16 Triplet**, **1/32**, **1/2** (in this order) | **1/16** | *Note value of the steps, in the project tempo* |
| | | **Direction** | **Up**, **Down**, **Up and down**, **Random**, **As played** | **Up** | *Order of the held notes* |
| | | **Octaves** | 1 to 4 | 1 | *Over how many octaves* |
| | | **Gate** | 5 to 100 % | 50 % | *How long each note sounds, in % of the step* |

- **Up** and **Down** play the held notes sorted by pitch; **Up and down** goes up and back down without repeating the top and bottom note; **Random** picks a held note at random for each step; **As played** keeps the order in which you pressed the keys.
- With **Octaves** above 1, the pattern is repeated one octave higher each time.
- During playback the steps follow the bars and beats of the project; when the transport is stopped, the arpeggiator runs on its own clock in the project tempo, so you can play it live.
- Controllers and pitch bend pass through unchanged.

### 14.14 FK Graphic EQ 10

A graphic equalizer with ten bands, one octave apart: quick tone shaping with faders.

![FK Graphic EQ 10](images/instruments-and-effects/fk-graphic-eq-10.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Bands** | Graph | – | – | One fader per band, with the resulting curve behind the faders. Drag a fader up or down; double-click sets it back to 0 dB. |
| | | Band faders | −12 to 12 dB | 0 dB | One fader each for 31 Hz, 63 Hz, 125 Hz, 250 Hz, 500 Hz, 1k Hz, 2k Hz, 4k Hz, 8k Hz and 16k Hz |
| 2 | **Output** | **Output** | −24 to 12 dB | 0 dB | Output level |
|  |  | **Flat** button | – | – | Sets all bands to 0 dB |

### 14.15 FK Graphic EQ 30

A graphic equalizer with thirty bands, a third of an octave apart, for fine corrections.

![FK Graphic EQ 30](images/instruments-and-effects/fk-graphic-eq-30.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Bands** | Graph | – | – | One fader per band, with the resulting curve behind the faders. Drag a fader up or down; double-click sets it back to 0 dB. |
| | | Band faders | −12 to 12 dB | 0 dB | One fader each for 25 Hz, 31 Hz, 40 Hz, 50 Hz, 63 Hz, 80 Hz, 100 Hz, 125 Hz, 160 Hz, 200 Hz, 250 Hz, 315 Hz, 400 Hz, 500 Hz, 630 Hz, 800 Hz, 1k Hz, 1k25 Hz, 1k6 Hz, 2k Hz, 2k5 Hz, 3k15 Hz, 4k Hz, 5k Hz, 6k3 Hz, 8k Hz, 10k Hz, 12k5 Hz, 16k Hz and 20k Hz |
| 2 | **Output** | **Output** | −24 to 12 dB | 0 dB | Output level |
|  |  | **Flat** button | – | – | Sets all bands to 0 dB |

### 14.16 FK Dynamic EQ

An equalizer whose bands only work when the signal gets loud in their range: it lowers a boomy note or a harsh tone only when it occurs.

![FK Dynamic EQ](images/instruments-and-effects/fk-dynamic-eq.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The spectrum of the output with the curve of all bands, including what each band is doing dynamically right now. Every band has a handle: drag it to change frequency and gain, use the mouse wheel on it for Q. |
| 2 | **Band 1** | **On** | on/off | on | Switches this part on or off |
|  |  | **Freq** | 20 to 20000 Hz | 120 Hz | Centre frequency of the band |
|  |  | **Q** | 0.30 to 10 | 1.50 | Width of the band: higher = narrower |
|  |  | **Gain** | −18 to 18 dB | 0 dB | Level of the band after processing |
|  |  | **Threshold** | −60 to 0 dB | −24 dB | Level above which the processor starts to work |
|  |  | **Range** | −18 to 18 dB | 0 dB | How far the band may be lowered or raised at most |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |
| 3 | **Band 2** | **On** | on/off | on | Switches this part on or off |
|  |  | **Freq** | 20 to 20000 Hz | 500 Hz | Centre frequency of the band |
|  |  | **Q** | 0.30 to 10 | 1.50 | Width of the band: higher = narrower |
|  |  | **Gain** | −18 to 18 dB | 0 dB | Level of the band after processing |
|  |  | **Threshold** | −60 to 0 dB | −24 dB | Level above which the processor starts to work |
|  |  | **Range** | −18 to 18 dB | 0 dB | How far the band may be lowered or raised at most |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |
| 4 | **Band 3** | **On** | on/off | on | Switches this part on or off |
|  |  | **Freq** | 20 to 20000 Hz | 3000 Hz | Centre frequency of the band |
|  |  | **Q** | 0.30 to 10 | 1.50 | Width of the band: higher = narrower |
|  |  | **Gain** | −18 to 18 dB | 0 dB | Level of the band after processing |
|  |  | **Threshold** | −60 to 0 dB | −24 dB | Level above which the processor starts to work |
|  |  | **Range** | −18 to 18 dB | 0 dB | How far the band may be lowered or raised at most |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |
| 5 | **Band 4** | **On** | on/off | on | Switches this part on or off |
|  |  | **Freq** | 20 to 20000 Hz | 8000 Hz | Centre frequency of the band |
|  |  | **Q** | 0.30 to 10 | 1.50 | Width of the band: higher = narrower |
|  |  | **Gain** | −18 to 18 dB | 0 dB | Level of the band after processing |
|  |  | **Threshold** | −60 to 0 dB | −24 dB | Level above which the processor starts to work |
|  |  | **Range** | −18 to 18 dB | 0 dB | How far the band may be lowered or raised at most |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |

### 14.17 FK Tube Compressor

A compressor with the character of a tube unit: it measures the loudness rather than peaks, sets in softly and lets go more slowly after long loud passages. A tube stage behind it adds overtones and density. With a sidechain, another track can control it ([MixConsole §13](mixconsole.md#13-sidechain)).

![FK Tube Compressor](images/instruments-and-effects/fk-tube-compressor.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Curve** | Graph | – | – | The curve shows the output level for every input level with the current settings. While signal arrives, a dot marks the current input level on the curve. |
| 2 | **Dynamics** | **Threshold** | −40 to 0 dB | −18 dB | Level above which the processor starts to work |
|  |  | **Ratio** | 1.5 to 10 :1 | 3 :1 | Strength of the reduction above the threshold |
|  |  | **Attack** | 1 to 100 ms | 15 ms | How fast it reacts when the level rises |
|  |  | **Release** | 50 to 2000 ms | 250 ms | *Release after short peaks. After long loud passages the compressor lets go up to five times slower by itself* |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |
| 3 | **Tube** | **Drive** | 0 to 24 dB | 6 dB | *How hard the tube stage is driven: more overtones and density, the level of quiet passages stays the same* |
|  |  | **Character** | −100 to 100 % | 0 % | *Operating point of the tube. Left: softer and warmer (more second harmonic). Right: harder, more bite* |
| 4 | **Sidechain** | **Ext. Sidechain** | on/off | off | *Measure the level of another track (e.g. the kick ducks the bass). Source: right-click the insert slot, then Sidechain source* |
|  |  | **SC High Pass** | Off to 500 Hz | Off | *The compressor ignores everything below this frequency when measuring. Keeps kick and bass from pulling the whole mix down* |
| 5 | **Output** | **Output** | −12 to 24 dB | 0 dB | Output level |
|  |  | **Mix** | 0 to 100 % | 100 % | *Blends the uncompressed signal back in (parallel compression): dense but still lively* |

### 14.18 FK Multiband Compressor

Four compressors, one for each frequency band. Use it to tame only the lows of a bass or only the harshness of a voice, or to glue a mix. Each band has the same controls; the tables list them once per band.

![FK Multiband Compressor](images/instruments-and-effects/fk-multiband-compressor.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Bands** | Graph | – | – | The spectrum of the output with the four bands as coloured fields. Drag a dividing line sideways to move a crossover; drag the horizontal line of a band up or down to change its threshold; from the top of each band hangs a bar that shows its gain reduction. Click a band name to solo the band, double-click it to bypass the band. |
| 2 | **Crossover** | **Split 1** | 30 to 16000 Hz | 120 Hz | Frequency between band 1 and band 2 |
|  |  | **Split 2** | 30 to 16000 Hz | 1000 Hz | Frequency between band 2 and band 3 |
|  |  | **Split 3** | 30 to 16000 Hz | 6000 Hz | Frequency between band 3 and band 4 |
|  |  | **Ext. Sidechain** | on/off | off | *Each band measures its own range of another track. Source: right-click the insert slot, then Sidechain source* |
|  |  | **Output** | −24 to 12 dB | 0 dB | Output level |
| 3 | **Low** | **Threshold** | −60 to 0 dB | −20 dB | Level above which the processor starts to work |
|  |  | **Ratio** | 1 to 20 :1 | 3 :1 | Strength of the reduction above the threshold |
|  |  | **Attack** | 0.1 to 200 ms | 30 ms | How fast it reacts when the level rises |
|  |  | **Release** | 5 to 2000 ms | 200 ms | How fast it lets go when the level falls |
|  |  | **Gain** | −12 to 12 dB | 0 dB | Level of the band after processing |
|  |  | **Solo** | on/off | off | Listen to this band alone |
|  |  | **Bypass** | on/off | off | Leaves this band unprocessed |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |
| 4 | **Low Mid** | **Threshold** | −60 to 0 dB | −20 dB | Level above which the processor starts to work |
|  |  | **Ratio** | 1 to 20 :1 | 3 :1 | Strength of the reduction above the threshold |
|  |  | **Attack** | 0.1 to 200 ms | 15 ms | How fast it reacts when the level rises |
|  |  | **Release** | 5 to 2000 ms | 150 ms | How fast it lets go when the level falls |
|  |  | **Gain** | −12 to 12 dB | 0 dB | Level of the band after processing |
|  |  | **Solo** | on/off | off | Listen to this band alone |
|  |  | **Bypass** | on/off | off | Leaves this band unprocessed |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |
| 5 | **High Mid** | **Threshold** | −60 to 0 dB | −20 dB | Level above which the processor starts to work |
|  |  | **Ratio** | 1 to 20 :1 | 3 :1 | Strength of the reduction above the threshold |
|  |  | **Attack** | 0.1 to 200 ms | 10 ms | How fast it reacts when the level rises |
|  |  | **Release** | 5 to 2000 ms | 100 ms | How fast it lets go when the level falls |
|  |  | **Gain** | −12 to 12 dB | 0 dB | Level of the band after processing |
|  |  | **Solo** | on/off | off | Listen to this band alone |
|  |  | **Bypass** | on/off | off | Leaves this band unprocessed |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |
| 6 | **High** | **Threshold** | −60 to 0 dB | −20 dB | Level above which the processor starts to work |
|  |  | **Ratio** | 1 to 20 :1 | 3 :1 | Strength of the reduction above the threshold |
|  |  | **Attack** | 0.1 to 200 ms | 5 ms | How fast it reacts when the level rises |
|  |  | **Release** | 5 to 2000 ms | 80 ms | How fast it lets go when the level falls |
|  |  | **Gain** | −12 to 12 dB | 0 dB | Level of the band after processing |
|  |  | **Solo** | on/off | off | Listen to this band alone |
|  |  | **Bypass** | on/off | off | Leaves this band unprocessed |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |

### 14.19 FK Expander

The opposite of a compressor: it makes quiet parts quieter. Softer than a gate, for noise and room sound between phrases. With a sidechain, another track can control it ([MixConsole §13](mixconsole.md#13-sidechain)).

![FK Expander](images/instruments-and-effects/fk-expander.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Curve** | Graph | – | – | The curve shows the output level for every input level with the current settings. While signal arrives, a dot marks the current input level on the curve. |
| 2 | **Expander** | **Threshold** | −80 to 0 dB | −40 dB | *Below this level the signal is pushed down* |
|  |  | **Ratio** | 1 to 10 :1 | 2 :1 | *How strongly: 2 doubles every dB below the threshold, high values work like a gate* |
|  |  | **Range** | 0 to 80 dB | 40 dB | *Largest reduction: a small range keeps some of the room* |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |
| 3 | **Time** | **Attack** | 0.1 to 100 ms | 2 ms | *How fast it opens when the signal comes back* |
|  |  | **Release** | 10 to 2000 ms | 150 ms | *How fast it pushes down after the signal ends* |
|  |  | **Ext. Sidechain** | on/off | off | *Measure the level of another track. Source: right-click the insert slot, then Sidechain source* |

### 14.20 FK De-Esser

Lowers sharp S and T sounds of a voice, and only those.

![FK De-Esser](images/instruments-and-effects/fk-de-esser.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The input level of the last 10 seconds (blue, newest at the right), the gain reduction hanging from the top (orange) and the threshold as a line. Drag up or down in the display to move the threshold. |
| 2 | **De-Esser** | **Frequency** | 2000 to 12000 Hz | 6000 Hz | *Everything above this frequency is watched and lowered. Sibilance sits at 5 to 8 kHz; find it with Listen* |
|  |  | **Threshold** | −60 to 0 dB | −30 dB | *Highs louder than this are lowered* |
|  |  | **Range** | 0 to 24 dB | 9 dB | *Largest reduction: keeps the voice from lisping* |
|  |  | **Listen** | on/off | off | *Plays only the part the de-esser works on* |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |

### 14.21 FK Transient Shaper

Makes the attack of a sound stronger or softer and its sustain longer or shorter, independent of the level. For drums, plucked and picked instruments.

![FK Transient Shaper](images/instruments-and-effects/fk-transient-shaper.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | A drum hit before (pale) and after shaping. Drag up or down in the left part to change **Attack**, in the right part to change **Sustain**. |
| 2 | **Transients** | **Attack** | −100 to 100 % | 0 % | *The first milliseconds of every hit. Right: snappier, cuts through. Left: softer, further back* |
|  |  | **Sustain** | −100 to 100 % | 0 % | *What rings after the hit. Right: more body and room. Left: shorter, drier* |
|  |  | **Output** | −24 to 12 dB | 0 dB | Output level |

### 14.22 FK Clipper

A clipper cuts peaks instead of turning the level down. It makes drums and whole mixes louder without the pumping of a limiter; **Oversampling** keeps the cut clean.

![FK Clipper](images/instruments-and-effects/fk-clipper.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Curve** | Graph | – | – | The curve shows where peaks are cut: straight up to the ceiling, then bent over (soft) or cut flat (hard). |
| 2 | **Clipper** | **Input** | −12 to 24 dB | 0 dB | *Level into the clipper: more input, more clipping* |
|  |  | **Ceiling** | −24 to 0 dB | −0.3 dB | *Peaks above this level are cut off* |
|  |  | **Softness** | 0 to 100 % | 25 % | *0 %: hard edge, loud and aggressive. Higher: rounded edge, fewer harsh overtones* |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |
| 3 | **Output** | **Oversampling** | **Off**, **2x**, **4x**, **8x** | 4x | *Works at a higher sample rate so that overtones do not fold back as noise. With oversampling, peaks can exceed the ceiling slightly; Off keeps it exactly* |
|  |  | **Output** | −24 to 12 dB | 0 dB | Output level |

### 14.23 FK Mass

One knob for size: it makes quiet parts denser and louder without raising the peaks, like the **MASS** control of FK Wave.

![FK Mass](images/instruments-and-effects/fk-mass.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The input level of the last 10 seconds (blue) and, from the top, how much the plugin adds (green). Drag up or down in the display to change **Mass**. |
| 2 | **Mass** | **Mass** | 0 to 100 % | 30 % | *Makes the sound denser and bigger: quiet details and tails come forward, lows and highs move closer to the mids, the bass narrows to the centre. Peaks stay where they are* |
|  |  | **Output** | −24 to 12 dB | 0 dB | Output level |
|  |  | Display | – | – | How many dB the plugin is adding right now, for example **+3.2 dB** |

### 14.24 FK Channel Strip

The most important tools of a channel in one plugin: high-pass, a four-band equalizer, a compressor, saturation and a limiter.

![FK Channel Strip](images/instruments-and-effects/fk-channel-strip.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The spectrum of the output with the curve of the equalizer. Handles for the high-pass (HP) and the four bands (L, LM, HM, H): drag them to change frequency and gain. |
| 2 | **Gate** | **On** | on/off | off | Switches this part on or off |
|  |  | **Threshold** | −80 to 0 dB | −50 dB | Level above which the processor starts to work |
|  |  | **Release** | 10 to 1000 ms | 120 ms | How fast it lets go when the level falls |
| 3 | **Compressor** | **On** | on/off | on | Switches this part on or off |
|  |  | **Threshold** | −60 to 0 dB | −18 dB | Level above which the processor starts to work |
|  |  | **Ratio** | 1 to 20 :1 | 3 :1 | Strength of the reduction above the threshold |
|  |  | **Attack** | 0.1 to 200 ms | 10 ms | How fast it reacts when the level rises |
|  |  | **Release** | 5 to 2000 ms | 120 ms | How fast it lets go when the level falls |
|  |  | **Makeup** | 0 to 24 dB | 0 dB | Raises the output to make up for the reduction |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |
| 4 | **EQ** | **On** | on/off | on | Switches this part on or off |
|  |  | **HP On** | on/off | off | Switches the high-pass filter on |
|  |  | **HP Freq** | 20 to 1000 Hz | 80 Hz | Everything below this frequency is removed |
|  |  | **Low Freq** | 20 to 20000 Hz | 100 Hz | Corner frequency of the low shelf |
|  |  | **Low Gain** | −18 to 18 dB | 0 dB | Boost or cut of the lows |
|  |  | **Low Mid Freq** | 20 to 20000 Hz | 400 Hz | Centre frequency of the low mids |
|  |  | **Low Mid Gain** | −18 to 18 dB | 0 dB | Boost or cut of the low mids |
| 5 | **EQ High** | **High Mid Freq** | 20 to 20000 Hz | 2500 Hz | Centre frequency of the high mids |
|  |  | **High Mid Gain** | −18 to 18 dB | 0 dB | Boost or cut of the high mids |
|  |  | **High Freq** | 20 to 20000 Hz | 8000 Hz | Corner frequency of the high shelf |
|  |  | **High Gain** | −18 to 18 dB | 0 dB | Boost or cut of the highs |
| 6 | **Saturation** | **On** | on/off | off | Switches this part on or off |
|  |  | **Drive** | 0 to 24 dB | 6 dB | How hard the saturation stage is driven |
| 7 | **Limiter** | **On** | on/off | off | Switches this part on or off |
|  |  | **Ceiling** | −12 to 0 dB | −0.3 dB | Maximum output level |
|  |  | **GR** meter | – | – | Current gain reduction; the insert slot shows it too |
|  |  | **Output** | −24 to 12 dB | 0 dB | Output level |

### 14.25 FK Tape

The saturation and tone of a tape machine: soft compression of peaks, more density, slightly rounded highs.

![FK Tape](images/instruments-and-effects/fk-tape.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Curve** | Graph | – | – | The curve shows how the tape saturates: the louder the input, the more it is pressed together. |
| 2 | **Tape** | **Drive** | 0 to 24 dB | 6 dB | *How hard the tape is driven: denser, louder, peaks get rounded. The level stays roughly the same* |
|  |  | **Bias** | 0 to 100 % | 20 % | *Shifts the operating point: adds second harmonic, warmer* |
|  |  | **Head Bump** | 0 to 6 dB | 2 dB | *The bass lift of a tape head around 80 Hz* |
|  |  | **Tone** | 4000 to 20000 Hz | 16000 Hz | *Tape loses highs above this frequency: lower = slower tape speed, darker* |
| 3 | **Output** | **Output** | −24 to 12 dB | 0 dB | Output level |
|  |  | **Mix** | 0 to 100 % | 100 % | Balance between the unprocessed and the processed signal |

### 14.26 FK Bitcrusher

Lowers the bit depth and the sample rate on purpose: the gritty sound of old samplers and games.

![FK Bitcrusher](images/instruments-and-effects/fk-bitcrusher.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | A sine wave as it looks after crushing (the pale line is the original): steps in height from the bit depth, steps in time from the sample rate. Drag sideways to change **Sample Rate**, up or down to change **Bits**. |
| 2 | **Bitcrusher** | **Bits** | 1 to 24 bit | 8 bit | *Fewer bits: the signal snaps to coarse steps, gritty noise that follows the sound* |
|  |  | **Sample Rate** | 200 to 48000 Hz | 48000 Hz | *Lower sample rate: metallic mirror tones, like old samplers* |
|  |  | **Mix** | 0 to 100 % | 100 % | Balance between the unprocessed and the processed signal |

### 14.27 FK Tube Delay

A warm echo in the style of a tape delay with a tube in the feedback path: every repeat gets darker and denser, and the tape speed wavers slightly.

![FK Tube Delay](images/instruments-and-effects/fk-tube-delay.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The echoes over time: the original at the left, then every repeat, each quieter by the feedback. Drag sideways to change the time (the note value when synced), up or down to change **Feedback**. |
| 2 | **Time** | **Sync** | on/off | on | *Time in the project's tempo (note value) instead of milliseconds* |
|  |  | **Note** | **1/32**, **1/16T**, **1/16**, **1/16.**, **1/8T**, **1/8**, **1/8.**, **1/4T**, **1/4**, **1/4.**, **1/2**, **1/1** | 1/8. | *Note value when synced: . = dotted, T = triplet* |
|  |  | **Time** | 1 to 2000 ms | 375 ms | *Time in milliseconds when Sync is off* |
|  |  | Display | – | – | The delay time in milliseconds that results from the settings |
| 3 | **Tape and tube** | **Feedback** | 0 to 110 % | 40 % | *How much of the echo is fed back. Above 100 % the echo builds up by itself and the tube holds it at a steady level* |
|  |  | **Drive** | 0 to 24 dB | 6 dB | *How hard the tube in the feedback path is driven: each repeat gets denser and richer in overtones* |
|  |  | **Tone** | 800 to 8000 Hz | 3500 Hz | *Each repeat loses highs above this frequency, like tape* |
|  |  | **Wow & Flutter** | 0 to 100 % | 20 % | *Uneven tape speed: the pitch of the echoes wavers slightly and they spread across the stereo field* |
| 4 | **Output** | **Mix** | 0 to 100 % | 30 % | *Amount of echo. On an FX track (send) use 100 %* |

### 14.28 FK Convolution Reverb

A reverb that uses the recording of a real room (an impulse response, a WAV file). FK Audio Suite does not come with impulse responses; load your own with **Load...**. The file is remembered in the project.

![FK Convolution Reverb](images/instruments-and-effects/fk-convolution-reverb.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Impulse response** | **Load...** button | – | – | Opens a file window to choose the file |
|  |  | Display | – | – | Name of the loaded impulse response, or a hint when none is loaded |
| 2 | **Reverb** | **Pre-Delay** | 0 to 250 ms | 0 ms | *Gap before the first reflections: separates the voice from the room* |
|  |  | **Low Cut** | 20 to 1000 Hz | 80 Hz | *Keeps bass out of the reverb so it does not boom* |
|  |  | **High Cut** | 1000 to 20000 Hz | 20000 Hz | *Removes highs from the reverb: darker, further away* |
|  |  | **Mix** | 0 to 100 % | 25 % | *Amount of reverb. On an FX track (send) use 100 %* |

### 14.29 FK Chorus

Doubles the signal with copies whose pitch moves slowly: wider and thicker, for guitars, pads and voices.

![FK Chorus](images/instruments-and-effects/fk-chorus.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The movement of the delay time for the left (blue) and right channel (yellow) with a running dot. Drag sideways to change **Rate**, up or down to change **Depth**. |
| 2 | **Chorus** | **Rate** | 0.05 to 10 Hz | 0.80 Hz | *Speed of the wavering* |
|  |  | **Depth** | 0 to 100 % | 40 % | *How far the copies drift in pitch: low = subtle thickening, high = seasick* |
|  |  | **Delay** | 5 to 30 ms | 12 ms | *Distance of the copies from the original: short = tight, long = roomy* |
| 3 | **Output** | **Width** | 0 to 100 % | 100 % | *Left and right waver out of step: wider* |
|  |  | **Mix** | 0 to 100 % | 50 % | *50 % gives the strongest effect* |

### 14.30 FK Flanger

A very short, moving delay mixed with the signal: the sweeping, jet-like sound.

![FK Flanger](images/instruments-and-effects/fk-flanger.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The movement of the delay time for the left (blue) and right channel (yellow) with a running dot. Drag sideways to change **Rate**, up or down to change **Depth**. |
| 2 | **Flanger** | **Rate** | 0.05 to 10 Hz | 0.30 Hz | *Speed of the sweep* |
|  |  | **Depth** | 0 to 100 % | 70 % | *How far the notches travel through the spectrum* |
|  |  | **Delay** | 0.30 to 10 ms | 2.50 ms | *Position of the notches: short = bright and metallic, long = deep* |
|  |  | **Feedback** | −95 to 95 % | 50 % | *Sharpens the notches into a jet sound. Negative values sound hollow* |
| 3 | **Output** | **Width** | 0 to 100 % | 50 % | *Left and right sweep out of step: wider* |
|  |  | **Mix** | 0 to 100 % | 50 % | *50 % gives the strongest effect* |

### 14.31 FK Phaser

Moving notches in the spectrum: the swirling sound of phaser pedals.

![FK Phaser](images/instruments-and-effects/fk-phaser.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The movement of the notches for the left (blue) and right channel (yellow) with a running dot. Drag sideways to change **Rate**, up or down to change **Depth**. |
| 2 | **Phaser** | **Stages** | **4**, **6**, **8**, **12** | 6 | *Every two stages make one notch: more stages = denser, more pronounced* |
|  |  | **Rate** | 0.05 to 10 Hz | 0.40 Hz | *Speed of the sweep* |
|  |  | **Depth** | 0 to 100 % | 70 % | *How far the notches travel, up to two octaves up and down* |
|  |  | **Centre** | 100 to 5000 Hz | 800 Hz | *Frequency the notches move around* |
|  |  | **Feedback** | 0 to 95 % | 30 % | *Sharpens the notches: from soft swirl to resonant whistle* |
| 3 | **Output** | **Width** | 0 to 100 % | 50 % | *Left and right sweep out of step: wider* |
|  |  | **Mix** | 0 to 100 % | 50 % | *50 % gives the strongest effect* |

### 14.32 FK Tremolo

Moves the volume up and down in a rhythm, optionally from left to right (auto-pan).

![FK Tremolo](images/instruments-and-effects/fk-tremolo.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The movement of the volume in the chosen shape, at the real rate (also when synced); with **Auto Pan** a second line shows the right channel. Drag sideways to change **Rate**, up or down to change **Depth**. |
| 2 | **Time** | **Sync** | on/off | off | *Time in the project's tempo (note value) instead of Hertz* |
|  |  | **Note** | **1/32**, **1/16T**, **1/16**, **1/16.**, **1/8T**, **1/8**, **1/8.**, **1/4T**, **1/4**, **1/4.**, **1/2**, **1/1** | 1/8 | *One swell per note value when synced: . = dotted, T = triplet* |
|  |  | **Rate** | 0.10 to 20 Hz | 5 Hz | *Swells per second when Sync is off* |
| 3 | **Tremolo** | **Depth** | 0 to 100 % | 60 % | *How far the level drops: 100 % = down to silence* |
|  |  | **Shape** | **Sine**, **Triangle**, **Square** | Sine | *Sine: soft. Triangle: even. Square: chopped* |
|  |  | **Auto Pan** | 0 to 100 % | 0 % | *0 %: both sides swell together (tremolo). 100 %: the sound travels between left and right* |

### 14.33 FK Rotary

The rotating speaker cabinet of an electric organ: a treble horn and a bass rotor that turn at two speeds.

![FK Rotary](images/instruments-and-effects/fk-rotary.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The cabinet from above: horn and drum turn at the speed the motors have right now, so you see them speed up and slow down after switching. |
| 2 | **Rotor** | **Speed** | **Stop**, **Slow**, **Fast** | Slow | *Slow (chorale) or fast (tremolo). On switching, the light horn follows quickly and the heavy drum slowly* |
|  |  | Display | – | – | Current speed of the treble horn in Hz; it follows **Speed** with a delay, like the real motor |
| 3 | **Cabinet** | **Drive** | 0 to 24 dB | 6 dB | *The tube amplifier in the cabinet: from clean to growl* |
|  |  | **Depth** | 0 to 100 % | 70 % | *Strength of the pitch and level wobble: like moving the microphones closer* |
|  |  | **Horn / Drum** | 0 to 100 % | 50 % | *Left: more of the bass drum rotor. Right: more of the treble horn* |
|  |  | **Width** | 0 to 100 % | 100 % | *Angle between the two microphones* |
|  |  | **Mix** | 0 to 100 % | 100 % | Balance between the unprocessed and the processed signal |

### 14.34 FK Pitch Shifter

Shifts the pitch of the incoming signal up or down in real time while it keeps its length. To correct single notes of a recording, use the **Pitch** view of the Sample Editor instead ([Sample Editor §9](sample-editor.md#9-pitch-correcting-notes)).

![FK Pitch Shifter](images/instruments-and-effects/fk-pitch-shifter.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | A scale from −24 to +24 semitones with the original in the middle and the shifted pitch as a dot, plus the interval and the frequency ratio. Drag sideways to change **Semitones**, up or down to change **Cents**. |
| 2 | **Pitch** | **Semitones** | −24 to 24 st | 0 st | *Interval in semitones: 12 = one octave, 7 = a fifth* |
|  |  | **Cents** | −100 to 100 ct | 0 ct | *Fine tuning. A few cents against the original, mixed in, gives a doubling effect* |
|  |  | **Grain** | 20 to 120 ms | 60 ms | *Length of the pieces: long = smoother, short = keeps attacks. Single notes come out cleanest* |
| 3 | **Output** | **Feedback** | 0 to 90 % | 0 % | *Feeds the shifted sound back in: each repeat climbs or falls another step* |
|  |  | **Mix** | 0 to 100 % | 100 % | Balance between the unprocessed and the processed signal |

### 14.35 FK Auto Filter

A filter whose frequency is moved by an LFO or by the level of the signal (envelope): from slow sweeps to auto-wah.

![FK Auto Filter](images/instruments-and-effects/fk-auto-filter.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The filter curve from type, cutoff and resonance; the shaded range is what the LFO sweeps over. Drag sideways to change **Cutoff**, up or down to change **Resonance**. |
| 2 | **Filter** | **Type** | **Low-pass**, **Band-pass**, **High-pass** | Low-pass | *Low-pass removes highs, high-pass removes lows, band-pass keeps a region (wah)* |
|  |  | **Cutoff** | 20 to 20000 Hz | 1000 Hz | *Frequency at rest; LFO and envelope move it from here* |
|  |  | **Resonance** | 0 to 100 % | 40 % | *Emphasis at the cutoff frequency: from smooth to whistling* |
| 3 | **LFO** | **Sync** | on/off | off | *Time in the project's tempo (note value) instead of Hertz* |
|  |  | **Note** | **1/32**, **1/16T**, **1/16**, **1/16.**, **1/8T**, **1/8**, **1/8.**, **1/4T**, **1/4**, **1/4.**, **1/2**, **1/1** | 1/4 | *One sweep per note value when synced: . = dotted, T = triplet* |
|  |  | **Rate** | 0.05 to 10 Hz | 1 Hz | *Sweeps per second when Sync is off* |
|  |  | **LFO Depth** | 0 to 4 oct | 0 oct | *How far the cutoff sweeps up and down, in octaves* |
| 4 | **Envelope** | **Envelope** | −4 to 4 oct | 0 oct | *The level of the signal moves the cutoff: positive opens on loud notes (auto-wah), negative closes* |
| 5 | **Output** | **Width** | 0 to 100 % | 0 % | *Left and right sweep out of step: wider* |
|  |  | **Mix** | 0 to 100 % | 100 % | Balance between the unprocessed and the processed signal |

### 14.36 FK Stereo Enhancer

Makes a stereo signal wider or narrower and can keep the bass in the middle.

![FK Stereo Enhancer](images/instruments-and-effects/fk-stereo-enhancer.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The stereo width as a fan (the small arc marks normal stereo, 100 %) and below it the measured correlation from −1 to +1. Drag sideways to change **Width**. |
| 2 | **Stereo** | **Width** | 0 to 200 % | 100 % | *0 %: mono. 100 %: unchanged. Above: wider, the difference between left and right gets louder* |
|  |  | **Bass Mono** | Off to 500 Hz | Off | *Below this frequency everything comes from the centre: the bass stays tight on every system* |
|  |  | **Enhance** | 0 to 100 % | 0 % | *Adds width to narrow or mono sources. Folded down to mono it disappears completely, the mono signal stays the original* |
| 3 | **Output** | **Output** | −24 to 12 dB | 0 dB | Output level |
|  |  | **Correlation** display | – | – | Stereo correlation from −1 to +1: near +1 is mono-compatible, below 0 parts cancel in mono |

### 14.37 FK Tuner

A tuner for guitar, bass and any other single-note instrument. Put it on the track and play one string at a time.

![FK Tuner](images/instruments-and-effects/fk-tuner.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Tuner** | Graph | – | – | Shows the note that is played, a scale from −50 to +50 cents with a marker (in the middle the note is in tune), and below it the deviation in cents and the frequency. |
| 2 | **Settings** | **Reference** | 430 to 450 Hz | 440 Hz | *Concert pitch: frequency of the A above middle C* |
|  |  | **Mute** | on/off | off | *Silences the output while tuning* |

### 14.38 FK Meter

Measures a signal without changing it: spectrum, loudness in LUFS, true peak and stereo correlation. Put it last on the master to check a mix.

![FK Meter](images/instruments-and-effects/fk-meter.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Spectrum** | Graph | – | – | The spectrum of the signal from low (left) to high (right). |
| 2 | **Loudness** | **M** display | – | – | Momentary loudness in LUFS (the last 400 ms) |
|  |  | **S** display | – | – | Short-term loudness in LUFS (the last 3 s) |
| 3 | **Integrated** | **I** display | – | – | Integrated loudness in LUFS since the last reset |
|  |  | **Reset** button | – | – | Starts the measurement again |
| 4 | **Peak and stereo** | **TP** display | – | – | Highest true peak in dBTP since the last reset |
|  |  | **Correlation** display | – | – | Stereo correlation from −1 to +1: near +1 is mono-compatible, below 0 parts cancel in mono |

### 14.39 FK Test Generator

Generates test signals: sine tones, noise and sweeps, for checking levels, speakers and signal paths.

![FK Test Generator](images/instruments-and-effects/fk-test-generator.png)

| # | Section | Control | Range | Default | What it does |
|---|---|---|---|---|---|
| 1 | **Display** | Graph | – | – | The waveform of the chosen signal at its level (grey while the generator is off). Drag sideways to change **Frequency**, up or down to change **Level**. |
| 2 | **Generator** | **On** | on/off | off | *Replaces the signal on this track with the test signal. Start with a low level* |
|  |  | **Type** | **Sine**, **White Noise**, **Pink Noise**, **Sweep** | Sine | *Sine: one tone. White noise: all frequencies, bright. Pink noise: equal per octave, for speaker setup. Sweep: a tone rising from 20 Hz to 20 kHz* |
|  |  | **Frequency** | 20 to 20000 Hz | 1000 Hz | *Frequency of the sine* |
|  |  | **Level** | −80 to 0 dB | −18 dB | *Peak of the sine or average level of the noise* |
|  |  | **Sweep Time** | 1 to 60 s | 10 s | *Duration of one sweep* |

---

## 15. Undo and messages

**Undoable with Ctrl+Z** (name in the undo history):

| Action | Undo step |
|---|---|
| Adding an effect | *Insert plugin* |
| Removing an effect | *Remove plugin* |
| Replacing an instrument | *Replace instrument* |
| Loading a preset / a factory program | *Load preset* / *Load program* |
| Setting a sidechain source | *Sidechain source* |
| Creating a rack instrument, adding a MIDI track to it, changing its MIDI channel, switching an output | *Add rack instrument*, *MIDI track to rack*, *MIDI channel*, *Enable output* |

**Not undoable:** scans and changes to the plugin list, favourites, hidden plugins, categories and tags, saving and deleting presets, loading a file into FK Sampler with **Load...**.

**Messages** (in a window titled **Error**, in the hint line of **My Plugins**, or in the log):

| Message | Where | Cause |
|---|---|---|
| *No plugins found (Plugin Manager: Search and Scan)* | Plugin menu | No plugin of this kind is known ([§4](#4-search-and-scan)) |
| *Plugin not found.* | My Plugins | The plugin was removed from the list in the meantime |
| *Unknown category:* *name* | My Plugins | Internal error with the category list |
| *Select an entry in the list first.* | Instrument browser | **New Track** without a selection |
| *Instrument not found.*, *Unknown entry.* | Instrument browser | The entry is no longer available |
| *Entry not found.*, *Empty tag.*, *Only your own tags can be removed.* | Instrument browser | Favourites and tags ([§6.4](#64-favourites-and-tags)) |
| *Instrument not found:* *id*, *Could not load the instrument:* *name* | Replacing or creating an instrument | [§7](#7-choosing-and-replacing-an-instrument) |
| *The track plays a rack instrument; the instrument belongs to the rack, not the track.* | Replacing an instrument | [§8](#8-instruments-with-several-outputs) |
| *Plugin not found:* *id*, *Could not insert the plugin:* *name* | Adding an effect | [MixConsole §17](mixconsole.md#17-undo-and-messages) |
| *Plugin is not loaded:* *name*, *Could not create the plugin window.* | Opening a plugin window | [§13](#13-latency-crashes-and-missing-plugins), [MixConsole §5](mixconsole.md#5-plugin-windows) |
| *The preset needs a name.*, *The preset belongs to a different plugin.*, *The preset is damaged.*, *Preset not found.*, *Could not read the preset:* *path*, *Could not write the preset:* *path* | Presets | [§11](#11-presets) |
| *FK Sampler is not registered.*, *FK Trim is not registered.* | Sampler tracks, trim | FK plugins were removed from the list ([§4.4](#44-removing-plugins-from-the-list)); restart FK Audio Suite |
| *SFZ file not found:* *path*, *SFZ file contains no playable regions:* *file* | Log only | [§14.2](#142-fk-sampler) |
| *There are some problems in launching a child-process to scan for plugins.* | Scan | [§4.3](#43-crashing-plugins-during-a-scan) |

---

## 16. Quick reference

| What | How |
|---|---|
| Open the Plugin Manager | **Studio › Plugin manager...** or the plugin manager button in the toolbar |
| Scan for new plugins | Plugin Manager › **Search and Scan** › **Options...** › **Scan for new or updated VST3 plug-ins** (or LV2) |
| Retry a red (failed) plugin | Right-click it › **Remove plug-in from list**, then scan again |
| Mark a favourite | **My Plugins**: click **★**; instrument browser: click the star |
| Hide a plugin from the menus | **My Plugins**: click **visible** |
| Change the menu category | **My Plugins**: **Category** list; **automatic** to reset |
| Show the instrument browser | **F10**, **View › Instrument browser**, or the **Instruments** tab |
| New track from the browser | Double-click an entry, or select it and click **New Track** |
| Add a tag | Instrument browser: right-click › **Add tag...** |
| Replace the instrument | Inspector: replace button next to the instrument name |
| Use more than one output | **Track › Rack instrument (multi-out, several MIDI tracks)**, then **Outputs** in the Inspector |
| Add an effect | Click an empty insert slot (**+**) |
| Save or load a preset | Right-click an insert slot › **Presets** |
| Reset a knob of an FK plugin | Double-click it |
| Fine adjustment | **Ctrl**+drag |
| Type a value | Click the value below the knob |
| EQ band in the graph | Drag: frequency and gain; mouse wheel: Q; double-click: 0 dB |
| Link a hardware control | **Studio › MIDI Learn**, move the plugin control, move the hardware control |
