# fk::ui – JUCE-Oberfläche. Kennt nur Services, ruft keine Tracktion-Methoden auf (ADR 0004).
set(FK_UI_SOURCES
  fk/ui/Theme.h
  fk/ui/Theme.cpp
  fk/ui/FkLookAndFeel.h
  fk/ui/FkLookAndFeel.cpp
  fk/ui/TimeMapping.h
  fk/ui/Icons.h
  fk/ui/Icons.cpp
  fk/ui/IconButton.h
  fk/ui/IconButton.cpp
  fk/ui/Tool.h
  fk/ui/TransportBar.h
  fk/ui/TransportBar.cpp
  fk/ui/TimeRuler.h
  fk/ui/TimeRuler.cpp
  fk/ui/TrackHeader.h
  fk/ui/TrackHeader.cpp
  fk/ui/FolderHeader.h
  fk/ui/FolderHeader.cpp
  fk/ui/TrackHeightHandle.h
  fk/ui/TrackHeightHandle.cpp
  fk/ui/ColourPicker.h
  fk/ui/ColourPicker.cpp
  fk/ui/ClipView.h
  fk/ui/ClipView.cpp
  fk/ui/TrackLane.h
  fk/ui/TrackLane.cpp
  fk/ui/ClipStretchPanel.h
  fk/ui/ClipStretchPanel.cpp
  fk/ui/EditorRuler.h
  fk/ui/EditorRuler.cpp
  fk/ui/SampleEditor.h
  fk/ui/SampleEditor.cpp
  fk/ui/SampleEditorPitch.cpp
  fk/ui/SampleEditorWarp.cpp
  fk/ui/AutomationLane.h
  fk/ui/AutomationLane.cpp
  fk/ui/AutomationHeader.h
  fk/ui/AutomationHeader.cpp
  fk/ui/SignatureTrack.h
  fk/ui/SignatureTrack.cpp
  fk/ui/MarkerTrack.h
  fk/ui/MarkerTrack.cpp
  fk/ui/ArrangeView.h
  fk/ui/ArrangeView.cpp
  fk/ui/LevelMeter.h
  fk/ui/LevelMeter.cpp
  fk/ui/InsertSlot.h
  fk/ui/InsertSlot.cpp
  fk/ui/SendRow.h
  fk/ui/SendRow.cpp
  fk/ui/ChannelStrip.h
  fk/ui/ChannelStrip.cpp
  fk/ui/PluginWindow.h
  fk/ui/PluginWindow.cpp
  fk/ui/MixConsole.h
  fk/ui/MixConsole.cpp
  fk/ui/PluginManagerWindow.h
  fk/ui/PluginManagerWindow.cpp
  fk/ui/VirtualKeyboard.h
  fk/ui/VirtualKeyboard.cpp
  fk/ui/MediaBrowser.h
  fk/ui/MediaBrowser.cpp
  fk/ui/LowerZone.h
  fk/ui/LowerZone.cpp
  fk/ui/Inspector.h
  fk/ui/Inspector.cpp
  fk/ui/VelocityLane.h
  fk/ui/VelocityLane.cpp
  fk/ui/ControllerLane.cpp
  fk/ui/NoteDrag.h
  fk/ui/NoteDrag.cpp
  fk/ui/NoteEditing.h
  fk/ui/NoteEditing.cpp
  fk/ui/NoteGridBackground.h
  fk/ui/NoteGridBackground.cpp
  fk/ui/NoteGrid.h
  fk/ui/NoteGrid.cpp
  fk/ui/KeyEditor.h
  fk/ui/KeyEditor.cpp
  fk/ui/ExportDialog.h
  fk/ui/ExportDialog.cpp
  fk/ui/ProjectSettingsDialog.h
  fk/ui/ProjectSettingsDialog.cpp
  fk/ui/StudioConnectionsDialog.h
  fk/ui/StudioConnectionsDialog.cpp
  fk/ui/UndoHistoryPanel.h
  fk/ui/UndoHistoryPanel.cpp
  fk/ui/OverviewBar.h
  fk/ui/OverviewBar.cpp
  fk/ui/Commands.h
  fk/ui/Commands.cpp
  fk/ui/ShortcutEditor.h
  fk/ui/ShortcutEditor.cpp
  fk/ui/PluginMenu.h
  fk/ui/PluginMenu.cpp
  fk/ui/PluginLibraryPanel.h
  fk/ui/PluginLibraryPanel.cpp
  fk/ui/DrumEditor.h
  fk/ui/DrumEditor.cpp
  fk/ui/ListEditor.h
  fk/ui/ListEditor.cpp
  fk/ui/ArticulationLane.h
  fk/ui/ArticulationLane.cpp
  fk/ui/ContentManagerDialog.h
  fk/ui/ContentManagerDialog.cpp
  fk/ui/InstrumentBrowser.h
  fk/ui/InstrumentBrowser.cpp
  fk/ui/AudioSettingsComponent.h
  fk/ui/AudioSettingsComponent.cpp
  fk/ui/ZoneSplitter.h
  fk/ui/ZoneSplitter.cpp
  fk/ui/ProjectComponent.h
  fk/ui/ProjectComponent.cpp
  fk/ui/StartCardContent.h
  fk/ui/StartCardContent.cpp
  fk/ui/ProjectWindow.h
  fk/ui/ProjectWindow.cpp)

add_library(fk_ui STATIC ${FK_UI_SOURCES})
add_library(fk::ui ALIAS fk_ui)

target_include_directories(fk_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# Logos der Startkarte (resources/brand, nicht unter der GPL: siehe README dort), eingebettet.
juce_add_binary_data(fk_brand
  HEADER_NAME FkBrand.h
  NAMESPACE FkBrand
  SOURCES
    ../../resources/brand/fk_audiosuite.png
    ../../resources/brand/fk_rig.png
    ../../resources/brand/fk_grand.png
    ../../resources/brand/fk_drums.png
    ../../resources/brand/fk_wave.png
    ../../resources/brand/fk_orchestra.png)
set_target_properties(fk_brand PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_link_libraries(fk_ui PUBLIC fk::core fk::services PRIVATE fk_brand)

fk_set_warnings_for_sources(fk_ui ${FK_UI_SOURCES})
