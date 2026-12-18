# EmbroideryStudio Project Handoff

This document consolidates the plan, decisions, progress, and working preferences recovered from these ChatGPT conversations:

- **Wilcom Research Blueprint** (`6b0e6227-f3d0-83ee-b2d6-e634881adcdc`)
- **Wilcom Research Blueprint (1)** (`6b0fe68f-b2d4-83ee-9506-adbb1f6700a7`)
- **Wilcom Research Blueprint (2)** (`6b0feba0-f11c-83e8-a092-c4714ef0d0f8`)
- **Wilcom Research Blueprint (3)** (`6b1105ff-087c-83ec-8f24-f81a5da2dc70`)

The first three conversations contain the step-by-step project work and the fourth records the move to Codex and the mouse-drag Undo/Redo milestone. This handoff also reflects the current source files in `D:\appdevelopment\EmbroideryStudio` and the user's confirmation that drag Undo/Redo works.

## Project goal and working vision

Build EmbroideryStudio as a Windows desktop design application, progressing in small, understandable stages from a working Qt application to an interactive design canvas, object editing, a native embroidery object model, and a first stitch-generation engine. The chats do not define embroidery-machine output or a complete production roadmap.

Current design objects are rectangles and ellipses. An earlier design decision was to keep an object's scene position separate from its local shape geometry. That supports moving and editing shape dimensions and transformations independently.

## Environment and project structure

Verified from the current project files and earlier conversation:

- C++ desktop application using Qt 6 Widgets.
- CMake project; `CMakeLists.txt` requests Qt 6.5 or newer and builds `EmbroideryStudio`.
- The prior ChatGPT build report said the Windows application built successfully. The current workspace also contains a Qt 6.12.1 MinGW 64-bit Debug build directory and executable.
- Main files:
  - `main.cpp` — application entry point.
  - `mainwindow.h`, `mainwindow.cpp`, `mainwindow.ui` — main window, toolbars, Objects and Properties panels, and object actions.
  - `designcanvas.h`, `designcanvas.cpp` — `QGraphicsView` canvas, drawing tools, mouse interaction, and drawing/move commands.
  - `embroideryobject.h`, `embroideryobject.cpp` — native embroidery-object data record and JSON conversion.
  - `CMakeLists.txt` — Qt/CMake build configuration.
- The canvas uses `QGraphicsScene` and graphics items. It draws a light grid on a white background and has a scene rectangle of `(-500, -350, 1000, 700)`.
- The main window owns a shared `QUndoStack` and passes it to the canvas. Undo/Redo actions use Qt's `QUndoStack` and standard shortcuts.

## Agreed staged plan and recorded progress

The prior chats built the application incrementally. The sequence below records the plan and status; completed behavior is labeled as user-confirmed where possible.

### Milestone 1 — Desktop foundation

- Qt/CMake Windows application configured and launched.
- User reported the build result as successful.

### Milestone 2 — Drawing engine

- Select, Rectangle, and Ellipse tools.
- Drag on the canvas to create rectangle/ellipse shapes.
- Select and move created objects.
- White canvas with grid background.
- The drawing implementation uses local geometry and separately stored scene position.
- Drawing rectangles and ellipses is part of Undo/Redo.

### Milestone 3 — Object editing and Properties

- Select an object and inspect/edit X and Y position, width, height, and rotation in a Properties panel.
- Selection updates the Properties panel.
- Properties changes are recorded as undoable commands.
- Properties edits apply to one selected object at a time.
- The original lesson also described live resizing handles; the current source implements size edits through Properties. Do not assume drag-resize handles exist without checking the running UI.

### Milestone 4 — Object management

- Objects panel listing named objects (for example, `Object 1`).
- Select an object from the Objects panel.
- Delete and Duplicate actions.
- Rename selected objects from the toolbar or with F2. Renames update the Objects panel and share the Undo/Redo history.
- These operations are integrated into the shared Undo/Redo history.
- The current commands and drawing tools cover rectangles and ellipses.

### Milestone 5 — Undo/Redo completeness

The previous conversation reported the following as working, and the user subsequently confirmed the mouse-drag case:

- Draw rectangles and ellipses.
- Duplicate objects.
- Delete objects.
- Change X/Y through Properties.
- Resize through Properties.
- Rotate through Properties.
- Drag selected objects on the canvas.

Mouse-drag Undo/Redo is the latest completed step. The code captures starting positions when the left mouse button is pressed in Select mode, lets `QGraphicsView` handle its normal drag, and on release pushes one `MoveItemsCommand` if positions changed. The command handles one or multiple selected movable items. Ctrl+Z restores old positions; Ctrl+Y reapplies final positions. The user tested the drag behavior and said it works.

### Milestone 6 — Native embroidery object model (in progress)

The original roadmap explicitly listed a native embroidery object model after the Undo/Redo command system, followed by a first stitch-generation engine.

The first model foundation is now in the source:

- `EmbroideryObject` records stable ID, name, rectangle/ellipse shape type, position, size, rotation, thread color, and stitch type.
- The record converts to/from JSON and is stored on the corresponding graphics item.
- Drawing, moving, resizing/rotating through Properties, and duplicating initialize or synchronize the object record. Duplicates receive a new stable ID and retain thread/stitch metadata.
- Thread color defaults to blue so the first stitch preview is easy to see; stitch type defaults to Unassigned. Thread color and stitch type can be changed in the Stitch Settings panel; style changes regenerate the selected type's preview.
- This is still a foundation: the graphics item remains the live geometry used by the canvas; project-level save/load and a fully independent model/controller are not implemented.

This first model step needs a successful build and user regression check before the milestone is marked complete.

### Milestone 7 — First stitch-generation engine (planned)

The recovered roadmap names this as the next milestone after the native object model. The chats do not specify stitch algorithms or parameters, so the first implementation is intentionally a small running-stitch outline preview.

The initial implementation is now in progress:

- `StitchEngine` generates evenly spaced running stitches around a rectangle or ellipse outline, with a default maximum stitch length of 4 canvas units.
- Fill generation has no stitch-count cap and does not change the user's row spacing or stitch length automatically. It uses the selected settings to generate all fill rows and stitches.
- Fill rows now support an angle from 0° to 180°. Rectangles and ellipses are clipped to the shape in the rotated scanline direction. The angle is stored on the object and changing it regenerates existing fill as an undoable edit.
- A **Generate Running Stitches** toolbar action generates stitches for one selected object and shows the stitch preview in blue over the shape.
- The Stitch Settings panel now has a thread-color picker for the selected object. Choosing a color updates its stitch previews and is undoable/redoable through the shared history.
- The Stitch Settings panel lets the user choose Unassigned, Running, Satin, or Fill. Choosing a style regenerates that preview immediately while preserving the other preview types; choosing Unassigned clears all previews. These changes are undoable/redoable.
- Satin band width is adjustable from 0.5 to 20 units and stored per object. Changing it regenerates the existing Satin preview as an undoable edit, with width clamped to keep the band inside the shape.
- Stitch Settings displays counts for Running, Satin, and Fill on the selected object, plus the total across the design. The summary refreshes with selection and Undo/Redo changes.
- File menu actions support New, Save, Save As, and Open. New project files use the uppercase `.EMB` extension and contain EmbroideryStudio JSON data. Legacy `.embdesign` files remain openable; pressing Save on one prompts for a new `.EMB` path. This extension change does not make the file Wilcom's native binary EMB format. Saved objects retain shape, geometry, outline, thread/stitch settings, and all three stitch-preview lists. Opening validates file format and object shapes before replacing the scene; unsaved changes prompt to Save, Discard, or Cancel. Closing the app uses the same unsaved-change prompt.
- File menu includes **Export Tajima DST**. `DstExporter` converts local stitch preview segments to scene coordinates, scales canvas pixels at 96 DPI to 0.1 mm DST steps, writes the 512-byte header and ternary movement records, and splits movements over 12.1 mm. Different thread colors add color-change stops; DST does not embed the actual RGB thread colors. Preview segments are linked with jump movements, so inspect the exported design in compatible embroidery software before using a machine.
- The user reported a Qt compile error because `QByteArray` did not accept a three-byte brace initializer in the DST encoder. This was replaced with `reserve(3)` plus three `append(char)` calls. The next local build stopped in `mainwindow.cpp`, and a direct exporter compile exited without diagnostics, so the full build remains unverified; check Qt Creator's Build Output for any remaining compiler message.
- Satin width is adjustable from 0.5 to 20 units and saved per object. Changing it regenerates existing Satin stitches as an undoable edit; the actual band is kept inside the shape boundary.
- Stitch data is kept in the object's JSON record. Generation is one Undo/Redo action, and moving/resizing an object regenerates the preview to match its current geometry.
- Running-outline and fill stitches are stored in separate lists and rendered as separate previews, so generating one type preserves the other. The user reported that generating running stitches after fill had removed the fill; this was traced to the shared list and changed to independent data/previews. The user confirmed the fix works.
- These previews are introductory algorithms, not production-ready embroidery output. Satin creates a basic border band of inward stitches around rectangle and ellipse shapes; machine-format export is not implemented.

The user confirmed that fill and running previews now coexist after the separate-list fix. Running length, fill stitch length, and fill-row spacing are configurable in a **Stitch Settings** panel and saved on the object when generation is run. The user reported that stitch previews appeared as solid straight lines and changing settings did not alter existing stitches. Stitch segments now use visibly separated dashes with a zoom-stable pen, and editing a selected stitched object's setting regenerates its existing preview as an undoable change. Zoom In, Zoom Out, Reset Zoom, and Ctrl+mouse-wheel zoom are also present. These fixes await a fresh build and user check.

## Current implementation notes

- `DesignCanvas` holds the `QUndoStack` pointer and records drag movement in `mousePressEvent()` / `mouseReleaseEvent()`.
- `MoveItemsCommand` is implemented in `designcanvas.cpp`; it stores a list of `QGraphicsItem*` and matching old/new `QPointF` positions.
- The main window defines commands for adding, removing, duplicating, and changing object properties.
- The undo stack's index change refreshes the Properties panel and Objects list.
- Drawing creates an item and pushes an add command; it does not directly bypass the history stack.
- No source edits were needed when the user asked to implement drag Undo/Redo in Codex: that behavior was already in the current source. The user exercised it in the app and confirmed it works.

## Exact current stopping point and next agreed action

**The user confirmed the native object-model foundation, running-outline preview, independent fill/running previews, and zoom controls work. Stitch rendering and live settings update have now been revised to address the user's report, but the revision has not yet been built successfully or checked by the user.**

The user requested three drawing/preview changes: a live shape outline during mouse drag, no blue shape fill, and hiding the base shape outline while running-stitch preview is active (restoring it when running stitches are undone). These changes are now implemented in the working tree but await build and user verification.

Implementation details for this drawing request:

- `DesignCanvas::drawForeground()` paints a dashed outline that follows the pointer while a rectangle or ellipse is being dragged.
- Newly drawn and duplicated shapes use `Qt::NoBrush`, leaving only their outline.
- When running stitches exist, `StitchEngine::updatePreview()` hides the graphics-item pen. Clearing/undoing running stitches restores the saved outline color and width.
- The latest CMake build attempt stopped at compilation of `mainwindow.cpp` without diagnostic text in this environment; use Qt Creator's build output to identify any issue if it fails there.

The fill generator previously stopped at a 10,000-stitch cap and could leave large shapes partly filled. That cap and the automatic density-adjustment behavior have been removed; generated fill now follows the user's selected row spacing and stitch length without a stitch-count cap. This update is not build-verified yet: the latest Qt build attempt stopped at `mainwindow.cpp` without printing compiler diagnostics.

Immediate user verification checklist:

1. Build in Qt Creator with Ctrl+B and report any compiler text shown in its Build Output pane.
2. Draw/select a large rectangle, generate fill, and confirm rows cover the whole shape.
3. Repeat with a large ellipse and confirm the fill reaches the curved edges.
4. Confirm the displayed fill uses the row spacing and stitch length selected in the settings.
5. Confirm Undo removes the generated fill and Redo restores it.

The next user check is DST export: create a design with running, satin, and fill previews, choose **File → Export Tajima DST**, and open the `.dst` file in embroidery software to check its size, paths, and color-change stops. Confirm that different RGB thread colors require manual assignment in the machine software. The exporter is an introductory path based on the current previews; it does not add trims, tie-offs, or production digitizing.

## Caveats and ownership

- Progress in the old chats was often described as working before the user reported test results. This handoff distinguishes those claims from the current user's explicit confirmation of mouse-drag Undo/Redo.
- The Qt CMake/Ninja toolchain was found and builds were attempted after adding the model foundation and stitch engine. CMake regenerated successfully, but the compiler steps exited unsuccessfully without showing diagnostic text in the captured output. Treat the current change as not yet build-verified. No automated tests were run.
- Undo commands store raw `QGraphicsItem*` references. The existing add/remove commands retain removed objects for undo, and the user has confirmed basic drag history works. If future changes touch deletion, object lifetime, undo-stack clearing, or multi-object editing, review ownership and command ordering carefully.
- `git status` could not be used because this project directory is not a Git repository.
- Preserve the existing Qt Designer setup and make small, focused changes that match the current command pattern.

## Native Wilcom EMB investigation (2026-12-04)

The user supplied `C:\Users\P21-0186\Downloads\Tiger.EMB` (195,584 bytes) and requested support for opening native Wilcom EMB designs. The file begins with the Microsoft Compound File Binary signature `D0 CF 11 E0 A1 B1 1A E1`, so it is not the JSON project this application currently writes despite sharing the `.EMB` suffix. Its OLE streams include `Contents`, `DesignDocument`, `DESIGN_ICON`, and Wilcom metadata. `DESIGN_ICON` contains a compressed bitmap preview. `Contents` contains compressed proprietary binary data; `DesignDocument` is an opaque serialized stream. Metadata strings identify Wilcom and `SP4 R2`. No public complete parser/specification or local Wilcom converter was found during this investigation.

`mainwindow.cpp::openDesign()` detects the CFB signature before JSON parsing. `WilcomEmbReader` extracts/decompresses the embedded `DESIGN_ICON` and displays it in a clearly marked read-only preview dialog. This does not import editable objects or stitches. It should be built in Qt Creator and checked with Tiger.EMB before being treated as working. A build attempt in this environment stopped while compiling `wilcomembreader.cpp` and `mainwindow.cpp` without compiler diagnostics; a standalone syntax-only compile also did not finish promptly and was interrupted. Native EMB is documented by Wilcom as a proprietary all-in-one format containing objects/properties and stitches; support for arbitrary designs and versions needs a licensed Wilcom reader/converter/API or a validated format implementation. Do not claim that renaming the app's JSON `.EMB` projects makes them compatible with Wilcom files. The next sensible step is to establish a supported import route (vendor API/converter, or machine-file import as a separate stitch-only feature), then validate it with Tiger.EMB and more than one sample/version. The user expects a short app checklist after each implemented step.

### DST stitch-only import milestone (2026-12-07)

`DstReader` decodes the Tajima DST 512-byte header, three-byte movement records, jump motions, color-change stops, and end marker. `ExpReader` decodes Melco EXP signed-byte movements and its jump, trim, and color-change controls. `JefReader` decodes the Janome JEF header, color-count table, signed-byte movement records, jump/color controls, and end marker. `Open Design` offers `*.dst`, `*.exp`, and `*.jef`; these load stitch paths onto the canvas as a movable `StitchOnly` object. The object preserves ordered stitch/color layers in EmbroideryStudio JSON projects, supports selection, movement, deletion, duplication, rename, and DST re-export. Geometry editing, thread recoloring, and re-digitizing are disabled for this object because machine formats do not contain the original editable outlines or actual thread colors. Native Wilcom EMB still opens only its embedded thumbnail preview. Machine imports currently omit explicit jumps/trims when storing and re-exporting. This milestone is not build-verified: CMake/Ninja returns exit code 1 for multiple compile units, including unchanged units, without printing diagnostics. A build rerun outside the sandbox did not resolve it; the environment compiler invocation may be failing before diagnostics are emitted. Do not mark it confirmed until the user reports the result.

### Brother PES/PEC stitch-only import milestone (2026-12-07)

Added `PesReader` and the Open Design filters for `.pes` and `.pec`. The reader obtains a PES file's embedded PEC block from the recorded block offset, decodes PEC movement records and color-change boundaries, and converts coordinates into canvas scale. It supports the shared PEC stitch block used by PES wrappers and standalone `#PEC0001` files; PES editable objects and true thread RGB information are not imported. Stitch-only limitations above still apply, including loss of jump/trim records on subsequent storage/export. Added the source files to CMake. This change has not been built or exercised in Qt Creator yet. Format layout was checked against the open-source PyEmbroidery PEC/PES reader implementation: https://github.com/EmbroidePy/pyembroidery/blob/main/pyembroidery/PecReader.py and https://github.com/EmbroidePy/pyembroidery/blob/main/pyembroidery/PesReader.py.

**User checklist before continuing:**

1. In Qt Creator, press **Ctrl+B**. If it fails, copy the first compiler error above any final `collect2.exe` or Ninja failure summary.
2. Open a valid Brother `.PES` file. Expected: stitch paths appear as a selectable/movable stitch-only object, and the status bar reports stitch and color-change counts.
3. If available, repeat with a standalone `.PEC` file. Expected: its stitches load in the same way.
4. Save the imported design as this app's `.EMB`, reopen it, and check the stitch-only preview remains. Expected: its paths and layer ordering remain visible; editable shape outlines are not created.

Wait for the user's report before declaring this milestone verified.

### Canvas Fit Design action (2026-12-07)

Added a **Fit Design** button beside Zoom In, Zoom Out, and Reset Zoom. `DesignCanvas::fitDesign()` computes the scene items' combined bounds, adds a small margin, expands the scene rectangle when needed, and centers/scales the view so the full design is visible. Empty scenes return to the default zoom and center. This change has not been built or checked in the running app.

**User checklist:**

1. In Qt Creator, press **Ctrl+B** and report the first compiler error if the build fails.
2. Draw a rectangle or ellipse, zoom in or out, then press **Fit Design**. Expected: the whole shape is visible with a small margin.
3. Move or resize the shape outside the original canvas area and press **Fit Design** again. Expected: the view recenters and includes the full object.
4. With an empty scene, press **Fit Design**. Expected: the view returns to its default zoom and center.

Wait for the user's report before marking this feature verified.

### Align selected objects (2026-12-08)

Added **Edit → Align Horizontal Centers**, **Align Vertical Centers**, **Align Left**, **Align Right**, **Align Top**, and **Align Bottom**. Each action requires at least two selected movable top-level objects, aligns their scene bounds to the combined selection's center or matching outer edge, and records the position changes through the existing `MoveItemsCommand` for Undo/Redo. Also added **Distribute Horizontally** and **Distribute Vertically**; these require at least three objects, order them by their current top/left edge, keep the first and last objects in place, and space the intermediate objects evenly by their bounding-box gaps. The distribution actions use the same undoable move command. These changes have not been built or tried in the app.

**User checklist:**

1. In Qt Creator, press **Ctrl+B** and report the first compiler error if it fails.
2. Draw three shapes at different heights and select them all. Choose **Edit → Align Horizontal Centers**. Expected: all shape centers line up vertically.
3. Press **Ctrl+Z** and **Ctrl+Y**. Expected: the original positions return, then alignment reapplies.
4. Choose **Edit → Align Vertical Centers**. Expected: all centers line up horizontally.
5. Select only one object and try either action. Expected: it stays in place.
6. Select objects with different sizes and choose **Align Left**, then **Align Bottom**. Expected: all left edges, then all bottom edges line up; **Align Right** and **Align Top** should behave in the matching direction.
7. Use **Ctrl+Z** and **Ctrl+Y** after an edge alignment. Expected: all selected objects return and realign together.
8. Select three objects with uneven spacing and choose **Distribute Horizontally**. Expected: the gaps between their bounding boxes become equal while the first and last objects stay put.
9. Try **Distribute Vertically** with three objects arranged at different heights. Expected: vertical gaps become equal, with the first and last unchanged; Undo restores their previous positions.

Wait for the user's report before marking this feature verified.

### Deselect All editing action (2026-12-08)

Added **Edit → Deselect All** and an Escape shortcut scoped to the canvas. It clears the scene selection without changing object data or the undo stack. This change has not been built or tried in the running app.

**User checklist:**

1. In Qt Creator, press **Ctrl+B** and report the first compiler error if it fails.
2. Select several objects and press **Escape** while the canvas has focus. Expected: all selection highlights clear.
3. Select several objects and choose **Edit → Deselect All**. Expected: selection clears with the same result.
4. Press **Ctrl+Z**. Expected: it undoes the last design edit, not the selection change.

Wait for the user's report before marking this feature verified.

### Select All editing action (2026-12-08)

Added an **Edit → Select All** command and Ctrl+A shortcut scoped to the canvas. It selects all selectable top-level design objects, including stitch-only imports. The shortcut is active while the canvas has focus so standard Ctrl+A behavior in text/property fields is not replaced. This change has not been built or checked in the running app.

**User checklist:**

1. In Qt Creator, press **Ctrl+B** and report the first compiler error if it fails.
2. Draw two objects, focus the canvas, and press **Ctrl+A**. Expected: both objects are selected and the Objects list reflects the selection.
3. Drag one selected object. Expected: both move together; press **Ctrl+Z** to restore both.
4. Click a text/property field and press **Ctrl+A**. Expected: text in that field is selected instead of selecting canvas objects.

Wait for the user's report before marking this feature verified.

### Live canvas coordinate readout (2026-12-08)

Added a permanent status-bar label that reports the pointer's scene X/Y coordinates to one decimal place, in canvas units. `DesignCanvas` calls a coordinate callback during pointer movement, including while panning. This is a readout only; it does not change project units or object geometry. The change has not been built or checked in the running app.

**User checklist:**

1. In Qt Creator, press **Ctrl+B** and report the first compiler error if it fails.
2. Move the pointer across the canvas. Expected: the status bar's X and Y values update as it moves.
3. Pan while holding the middle mouse button. Expected: the readout continues tracking the canvas coordinate under the pointer.
4. Draw or move an object. Expected: the readout does not change or interfere with the operation.

Wait for the user's report before marking this feature verified.

### Show Grid toggle (2026-12-08)

Added a **Show Grid** checkable toolbar action, on by default. Turning it off hides only the background grid; it does not change snapping, objects, or stitch previews. The setting is session-only. The change has not been built or checked in the running app.

**User checklist:**

1. In Qt Creator, press **Ctrl+B** and report the first compiler error if it fails.
2. Turn **Show Grid** off. Expected: the grid disappears while shapes and stitch previews remain.
3. Turn **Show Grid** on again. Expected: the grid returns.
4. Hide the grid, enable **Snap to Grid**, and draw a shape. Expected: the shape still snaps to the hidden grid.

Wait for the user's report before marking this feature verified.

### Optional Snap to Grid (2026-12-08)

Added a checkable **Snap to Grid** toolbar action, off by default. When on, rectangle/ellipse start and end points snap to multiples of the 20-scene-unit canvas grid, and mouse-dragged object groups are aligned by the first moved object's position while preserving spacing between selected objects. The setting is session-only and does not affect arrow-key nudging. This change has not been built or checked in the running app.

**User checklist:**

1. In Qt Creator, press **Ctrl+B** and report the first compiler error if it fails.
2. Draw a rectangle with **Snap to Grid** off. Expected: it follows the pointer freely.
3. Turn **Snap to Grid** on and draw a rectangle. Expected: its corners align to the visible grid; the live outline should follow the same snapped points.
4. Select and drag one object. Expected: its position snaps to the grid on release.
5. Select two objects and drag them together. Expected: the group snaps while the distance between the objects stays the same; Undo restores their original positions.
6. Turn snapping off and drag again. Expected: movement is free.

Wait for the user's report before marking this feature verified.

### Keyboard object nudging (2026-12-07)

In Select mode, arrow keys move selected movable objects by one scene unit. Holding Shift changes the step to ten units. Each key press pushes a `MoveItemsCommand` onto the shared undo stack and synchronizes the `EmbroideryObject` model. The canvas takes keyboard focus when clicked. This change has not been built or checked in the running app.

**User checklist:**

1. In Qt Creator, press **Ctrl+B** and report the first compiler error if it fails.
2. Draw and select an object, then click the canvas and tap an arrow key. Expected: the object moves a small amount.
3. Hold **Shift** and tap an arrow key. Expected: the object moves a larger amount.
4. Press **Ctrl+Z**, then **Ctrl+Y**. Expected: the last nudge is undone and redone.
5. Select two objects and use an arrow key. Expected: both move together and Undo restores both.

Wait for the user's report before marking this feature verified.

### Fit Selection canvas action (2026-12-07)

Added a **Fit Selection** button. It calculates the scene bounds of all selected top-level objects and zooms/centers to those bounds using the same scale limits and margin as **Fit Design**. With no selection, it leaves the view unchanged. This change has not been built or checked in the app.

**User checklist:**

1. In Qt Creator, press **Ctrl+B** and report the first compiler error if it fails.
2. Draw two shapes far apart, select one, and click **Fit Selection**. Expected: the selected shape fills the view with a margin.
3. Select both shapes and click **Fit Selection**. Expected: both selected shapes are visible.
4. Deselect all objects and click **Fit Selection**. Expected: the current view does not jump or zoom.

Wait for the user's report before marking this feature verified.

### Middle-button canvas panning (2026-12-07)

Added middle-button drag panning to `DesignCanvas`: while the middle button is held, pointer movement scrolls the view and a closed-hand cursor indicates panning. Left-button selection, drawing, and object movement remain on their existing paths. This change has not been built or tried in the running app.

**User checklist:**

1. In Qt Creator, press **Ctrl+B** and report the first compiler error if it fails.
2. Draw a shape and zoom in. Hold the mouse wheel button (middle button) and drag. Expected: the canvas view moves while the shape stays in place.
3. Release the middle button, then left-click and drag the shape. Expected: object selection and movement still work normally.
4. Switch to the Rectangle tool and pan with the middle button. Expected: panning does not create a shape.

Wait for the user's report before marking this feature verified.

### Husqvarna HUS stitch-only import milestone (2026-12-07)

Added `HusReader` and a `.hus` option to Open Design. HUS stores commands, X movement, and Y movement in three separately compressed streams; the reader implements the format's Huffman/LZ decompression, validates stream offsets and counts, and maps stitch, jump, trim, color-change, and end commands into the common stitch-only document. The reader does not preserve jump/trim command records in saved project data, and actual HUS thread palette colors are not applied to the generic preview. The file structure and decompression were checked against the open-source PyEmbroidery references: https://github.com/EmbroidePy/pyembroidery/blob/main/pyembroidery/HusReader.py and https://github.com/EmbroidePy/pyembroidery/blob/main/pyembroidery/EmbCompress.py. This change has not been built or checked with a real HUS file.

**User checklist before continuing:**

1. In Qt Creator, press **Ctrl+B**. If it fails, copy the first compiler error above any final linker or Ninja failure summary.
2. Open a valid `.HUS` file. Expected: stitch paths appear as a selectable/movable stitch-only object, and the status bar reports stitch and color-change counts.
3. Save it as this app's `.EMB`, reopen it, and check that the preview is still visible.

Wait for the user's report before declaring this milestone verified.

### Husqvarna/Viking VP3 stitch-only import milestone (2026-12-07)

Added `Vp3Reader`, registered it in CMake, and added a `.vp3` option to Open Design. The reader handles VP3 header fields, color blocks, thread metadata, signed short movements, long movements, and trim markers, then creates the same stitch-only canvas object as the other machine-format readers. VP3 import does not recover editable outlines, and its trim markers are not preserved in the stitch-only representation. The reader layout was checked against the open-source PyEmbroidery reader and writer: https://github.com/EmbroidePy/pyembroidery/blob/main/pyembroidery/Vp3Reader.py and https://github.com/EmbroidePy/pyembroidery/blob/main/pyembroidery/Vp3Writer.py. This change has not been built or checked using a real VP3 file.

**User checklist before continuing:**

1. In Qt Creator, press **Ctrl+B**. If it fails, copy the first compiler error above any final linker or Ninja failure summary.
2. Open a valid `.VP3` file. Expected: the stitch paths appear as a selectable/movable stitch-only object, and the status bar reports stitch and color-change counts.
3. Save the design as this app's `.EMB`, reopen it, and check that the stitch preview remains visible.

Wait for the user's report before declaring this milestone verified.

### Wilcom API route investigated (2026-12-07)

Wilcom's official Embroidery Web API accepts native `.EMB` input and supports machine-format output such as `.DST`. Requests require an approved Developer Portal subscription plus `appId` and `appKey`; file contents are included Base64-encoded in XML sent to Wilcom's cloud. Request size is limited to under 20 MB. This can provide a cloud conversion bridge to the app's stitch-only DST importer, but does not expose Wilcom's editable object model to this application. Do not transmit user designs or add an automatic upload flow without a clear in-app opt-in. Before implementing this optional bridge, ask whether the user has an approved EWA account and wants to send files to Wilcom for conversion. Never ask the user to paste the secret app key into chat; use local environment variables or secure storage. Official references: https://wilcom.com/web-api/developers/guide and https://help.wilcom.com/portal/en/kb/wilcom-international/embroidery-web-api/ewa-product/articles/ewa-api-technical-notes.

## User's preferred collaboration and verification style

The user is following the project as a beginner and wants to proceed step by step. For every implementation change:

1. Explain briefly what is being added and which files are affected.
2. Implement one coherent milestone at a time, preserving already-working features.
3. Provide a short, numbered checklist the user can perform in the app.
4. State the expected result for each check.
5. Wait for the user's report and update the milestone status before continuing.
6. Do not claim the feature is confirmed until the user has tried it or a relevant verification has actually been performed.

The user explicitly said they will perform the checklist and report updates before moving further.

## Historical implementation issue to remember

An earlier attempt used `scene()->addRect()` / `scene()->addEllipse()` before pushing an add command. Because those functions add items to the scene immediately, the command's first `redo()` could not perform the intended add operation. The corrected pattern creates `QGraphicsRectItem` / `QGraphicsEllipseItem`, applies pen and brush with setters, and lets the command add the item. Do not reintroduce the earlier pattern.

## Conversation provenance

- **Wilcom Research Blueprint** records the desktop foundation, drawing engine, object editing/Properties, and the Lesson 4 Objects panel/Delete/Duplicate/Undo/Redo plan.
- **Wilcom Research Blueprint (1)** records the staged Undo/Redo work for drawing and the correction to item creation.
- **Wilcom Research Blueprint (2)** records undoable Duplicate/Delete, Properties edits, the reported working milestones, and mouse-drag Undo/Redo as the next lesson.
- **Wilcom Research Blueprint (3)** records the Codex handoff request and repeats the exact mouse-drag Undo/Redo stopping point.
