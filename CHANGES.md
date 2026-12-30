# BrickStore 2.9 Round A: scanning, fixed viewports and Change Part

December 29, 2026, CT.

## Changes

- src/common/document.cpp, src/common/document.h: included the autosave changes, which save after a short idle period and during continuous scanning.
- src/desktop/quickaddbar.cpp, src/desktop/quickaddbar.h: webcam and phone scans auto-add only at 90% confidence or above. Lower-confidence scans open a pick dialog, which also supports clicking its part picture to show 3D.
- src/desktop/cockpitbottomshelf.cpp: connected the "Classic ↗" buttons so they switch to Classic view.
- src/desktop/mainwindow.cpp: renamed the Options label to "Auto-Apply Recognized Color".
- src/desktop/shutterpanel.h, src/desktop/mainwindow.cpp, src/desktop/cockpithelp.cpp: disabled the Shutter dock, its Panels entry, F9 shortcut and place in built-in layouts behind \`ShutterPanelEnabled = false\`. Saved layouts containing Shutter still restore. The duplicate docks and Show-all-colors toggle are unchanged.
- src/desktop/sortingcockpit.cpp, src/desktop/sortingcockpit.h: Scanner preview scroll bars appear whenever the image extends past the view, including Fill at 1×, and overlay the image without changing the layout. The confirmation popup hint is shortened to fit.
- src/desktop/view.cpp, src/desktop/view.h, src/desktop/minifigbreakdownlayout.h: zoom and picture-size changes affect only the content inside fixed viewports. The alternates popup opens at a size that fits its tiles and keeps its position and size while the picture-size slider moves.
- src/desktop/picturewidget.cpp, src/desktop/picturewidget.h, src/desktop/sortingcockpit.cpp: clicking a part picture in scan popups switches in place to a rotatable 3D model in the lot color, with the existing fallback when no model is available. The confirmation countdown pauses while 3D is open. Each alternates tile has its own 3D button.
- src/desktop/selectitemdialog.cpp, src/desktop/selectitemdialog.h, src/desktop/selectitem.cpp, src/desktop/documentdelegate.cpp: the dialog is titled "Change Part" ("Change Item" for other types). Removed the duplicate in-content header and its × button, which were drawn by selectitemdialog.cpp above the picker. Removed the bottom-left "Reset the position to automatic mode" button and its saved-position behavior. The dialog now opens next to the clicked row and stays put if the user moves it during that opening. Tightened margins and spacing so the lists fill the dialog. OK, Cancel, double-click confirmation and the 200% picture-zoom control remain.
- src/desktop/selectitemdialog.cpp, src/desktop/documentdelegate.cpp: Change Part reuses SelectColor in a fixed-width side pane. It starts on the lot's current color, lists known colors and keeps the usual filter choices. OK applies the part and color as one undoable change. A color not known for the new part is kept and marked with a warning.
- src/desktop/selectitem.cpp, src/desktop/selectitem.h, src/desktop/mainwindow.cpp: the catalog picker's webcam and phone-camera buttons are hidden and disabled in Sorting Cockpit mode, behind \`SelectItemScanButtonsInCockpitEnabled = false\`. Their shortcuts are disabled and the picker's phone server is stopped in Cockpit. Both return in Classic view. There were no separate leftover QR or phone-status labels in the picker. The main Scanner's phone QR path is unchanged.
- src/desktop/brickcockpiticon.h, src/desktop/icons/cockpit-light.svg, src/desktop/icons/cockpit-dark.svg, src/common/application.cpp: new light and dark SVG icon showing a windscreen and driver over a brick base, for the existing Sorting Cockpit toolbar toggle. Its position and Shift+Cmd+K shortcut are unchanged. The same checkable action and icon are now the first item in the View menu as "Sorting Cockpit".
- src/desktop/picturewidget.cpp, src/desktop/view.cpp, src/desktop/selectitemdialog.cpp: made picture and variant clicks consistent, as recorded below.
- src/desktop/mainwindow.h, src/desktop/selectitem.h, tests/tst_inlineadd.cpp: added and updated isolated regression and screenshot tests.

## Picture and variant flow

Reproduced in an isolated session with 14769pb0160 and its variant 14769pb0858.

Before:
- Double-clicking the picture already opened only Change Part, because the 3D tap was delayed. Double-clicking the +N badge opened the variants popup on the first click, then opened Change Part, leaving both windows open.
- A single click on a variants-popup tile immediately swapped the lot and closed the popup.
- Change Part opened on the current part, with no variant strip.

After:
- Single clicks on both the picture and the +N badge wait for QApplication::doubleClickInterval(). A double-click cancels the pending action and opens only Change Part. If no second click arrives, the picture opens 3D or the badge opens the variants popup.
- In the variants popup, a single click, scrolling or the arrow keys only move the highlight. Double-clicking a tile or pressing Return/Enter swaps the lot and closes the popup, as one undo operation.
- Change Part shows a compact, horizontally scrollable "Variants" strip at the top when the lot has variants. Clicking a thumbnail selects that variant; OK applies it.


## Round A checks

- Isolated macOS tests passed across the recorded runs: testVariantPictureFlows, testChangePartColorAndVariants, testModifyItemOpensClickedPart, testResizableAlternatePartPopout, testV24AutoPriceMinifigBreakdownVariantWheelAndNoPinButton, testRoundAFixedViewports, testClassicAddItemKeepsScanButtons, testRoundAConfidenceClickAndShutter, test3DViewAndColoredTooltip and testPhoneQrRestored.
- Screenshots: ~/psb73/shots (before screenshots preserved in ~/psb73/shots/baseline).

## Queued for Round B

- Phone session memory; removal of hidden cards if low-risk; Surface build in psb73\3dtap and a local commit.
- Show the current view as "Cockpit" or "Classic" in words.
- Save and restore each dock's floating state, geometry and Keep-on-top, keeping old layouts loadable.
- Name the phone QR codes by purpose: "Phone clicker: adds parts to this document" and "Phone camera: find a part for this picker".
- Add a clickable "Needs check" count for uncertain or flagged lots; checking or editing a lot clears it.
- Three distinct desktop sounds for phone events: added (current sound), added but check (softer two-tone), and not recognized (short low tone). One sound per event, preserving existing sound settings and volume.


# BrickStore 2.9 scanner cleanup and review fixes

December 29, 2026, CT.

- src/desktop/sortingcockpit.cpp, src/desktop/sortingcockpit.h, src/desktop/cockpithelp.cpp: removed the magnifier, the duplicate bottom Fill and How to use buttons, and the session counter. The top Fill and Help buttons remain. Camera adjustments, including focus and exposure, are always shown when the camera provides them; both camera-settings toggle buttons were removed.
- src/desktop/mainwindow.cpp: added a "Span full width" button beside the Don't Snap pin on the Scanner and other Cockpit dock title bars. It switches and reflects the matching top or bottom View-menu setting, and is disabled for side or floating panels. Toggling immediately refreshes the dock layout, and the saved corner settings are reapplied after switching to Cockpit.
- src/desktop/sortingcockpit.cpp: changing a color in the ordinary scanner popup now splits the scanned pieces off a merged lot instead of recoloring the whole lot. Scanner Undo stops and keeps the entry if the latest scanned part was edited, instead of undoing an older scan.
- src/desktop/cockpitlayoutstore.h: renaming a saved layout with only a change in capitalization preserves its data on Windows.
- src/desktop/sortingcockpit.cpp: Windows text now refers to drawer barcodes, and camera permission instructions refer to Windows Settings.
- tests/CMakeLists.txt, tests/tst_inlineadd.cpp: tests use isolated settings through CTest and automatically use a temporary settings file when run directly. Added phone-add sound, focus, and layout tests; merged-color and edited-scan Undo tests; dock title-bar and full-width tests; layout rename and Cockpit action tests.
- src/desktop/phoneaddfeedback.h, src/desktop/view.cpp, src/desktop/quickaddbar.cpp: each phone add plays one sound: the normal add sound, or a single warning sound for an uncertain, variant, rare-color, or drawer-warning result. Other sounds are allowed while the drawer prompt is open. Phone uploads handled by the Photo tab now finish the phone request.
- bundle_macos_qml.py: removes developer Qt search paths, signs nested code and then the app, and verifies the complete signature.
- src/desktop/mainwindow.cpp, src/desktop/mainwindow_p.h: the dock context menu opens only from the title area; Keep on top is remembered; the first launch after upgrading opens Cockpit when a saved Cockpit layout exists; dock-span menu text updates after a language change; repeated close requests do not start overlapping shutdowns.
- src/common/application.cpp: closing all documents skips documents that were already destroyed or closed.

BrickStore is a Qt app and has no `?v=` web asset version strings.

Manual checks: on macOS and Windows, float a panel, enable Don't Snap, and dock it again; open the 3D panel and hover over a colored or transparent lot to check its preview.

## Multi-part scanning removed

- src/common/multipartscanfeature.h: new constant MultiPartScanEnabled, set to false. Setting it to true restores the multi-part entry points.
- src/desktop/mainwindow.cpp, src/common/actionmanager.cpp: removed Edit → Multi-Part Scan, its toolbar entry, and the Ctrl+Shift+M shortcut, including a customized shortcut. The old Multi-Part Scan dock stays hidden when saved layouts are restored.
- src/desktop/sortingcockpit.cpp, src/desktop/quickaddbar.cpp: stopped creating the hidden legacy Snap Mat card and hid the Quick Add multi-part button. Cam, Phone, and Photo remain.
- tests/tst_inlineadd.cpp: added testMultiPartScanEntryPointsRemoved.

## Dock title bars

- src/desktop/mainwindow.cpp: gave the Cockpit dock title bars an explicit theme background and text color so their titles and icons remain visible.

## QA cleanup

- src/desktop/view.cpp: hid "Show in Catalog (Category & Nearby)" in Classic view, where it opened a hidden Cockpit panel.
- src/desktop/cockpitbottomshelf.cpp: corrected the Recent Scans tooltip to describe dragging scan cards.
- src/desktop/cockpithelp.cpp: updated help to point to the top Help button and replaced the recommendation to use the Shutter dock. The magnifier help text was already removed.
- src/desktop/cockpitsounds.cpp: looks for Piper in platform-specific locations on macOS, Linux, and Windows, then on PATH.
- The Classic Quick-Add Multi-Part button and the View Info Docks entry are also disabled by MultiPartScanEnabled.

## Checks

- macOS: app and tests built successfully.
- Isolated macOS tests passed: minifig breakout, full-width docks and title-bar buttons, phone-add sound and focus, restored phone QR, layout rename, Cockpit switching, compact Scanner, scanner split-color and Undo, popup dragging, 3D view and colored tooltip, and removal of multi-part scanning.
- testScannerCleanupAndGestures ("box did not move") and testWebcamChoiceClickAddsChosenCandidate ("choice caption stayed after the popup closed") fail identically on the previous 3dfix build. Both are pre-existing failures.
- testDockTitleSpanButtons passed on its own, but in a combined run it failed the check that the Catalog is above the bottom Scanner. The Scanner itself was full width in that run.

# BrickStore 2.9 larger, resizable minifig parts popup

December 29, 2026, CT.

- src/desktop/view.cpp: changed the minifig breakdown into a separate resizable window with a resize grip. Pictures default to 112 px instead of 36 px and use higher-resolution rendered images when available. Added a remembered picture-size slider and Ctrl/Cmd + wheel resizing. Rows now read picture, ID, name, color swatch and name, price, quantity, + Add, followed by the existing Include checkbox for Part Out. Retained the Parts vs Fig price comparison and Part Out button.
- src/desktop/minifigbreakdownlayout.h: new helper that sizes the popup to fit its parts within the screen, arranges long lists into multiple columns when needed, preserves manual resizing, and handles zooming and closing.
- tests/tst_inlineadd.cpp: checks picture size, field order, clipping, slider and wheel resizing, and remembering the picture size.


# BrickStore 2.9 3D preview, phone scanning, and Sorting Cockpit

December 29, 2026, CT.

## Causes and behavior

- The 3D panel was blank because the packaged app did not include the QtQuick3D QML modules and plugins. The document table also passed no lot color to its hover preview.
- The phone QR stopped adding parts after the auto-add change. That change made the Scanner's Phone tab start a separate phone server and generate a QR URL with mode=scanner. The separate server only displayed received images and never sent them to recognition. The Phone tab's default QR now uses the original QuickAddBar connection and adds parts as before. The newer local photo and live-feed connection is a separate, collapsed option. The phone page and relay/ are unchanged.
- Phone adds could play several sounds: the normal new-part or merged-part cue, followed by a variant, low-confidence, rare-color, or drawer-warning cue. Each new sound stopped the previous audio sink, cutting the sounds off. Phone adds now play only the normal new-part or merged-part cue, the same standard cues used by webcam adds. Visual warnings remain.
- The phone-add glitch happened twice because the status changed when recognition started and again when it finished. Each change restyled the phone button and phone panel, could dismiss the QR popup, and could show or remove a temporary label from the compact add bar. At the end, the phone path also activated the window and moved focus several times. Unchanged connection states no longer restyle these controls, the compact cockpit row no longer inserts temporary non-error phone labels, and automatic phone adds preserve keyboard focus.
- Sorting Cockpit previously did not remember its mode across launches, and accessibility presses on the toolbar could change the menu check mark without switching the layout. Both actions now switch the layout, and the last mode is restored at startup.
- No separate December 28 click-to-open-3D feature was found, so that item was skipped.

## Changed files

- bundle_macos_qml.py: new script that bundles QtQuick3D, camera QML modules, their imports, plugins, and dependent libraries into the macOS app.
- bundle_windows_qml.py: new script that fills the Windows qml folder with the same modules and plugins.
- src/common/application.cpp: adds the bundled macOS or Windows QML folder to the import paths.
- src/ldraw/renderwidget.cpp, src/ldraw/renderwidget.h: show a readable error when the 3D QML cannot load.
- src/desktop/documentdelegate.cpp: passes the hovered lot's color to the hover preview.
- src/bricklink/delegate.cpp, src/bricklink/delegate.h: give the hover preview a solid theme background and render the hovered lot's color, including transparent colors.
- src/desktop/desktopapplication.cpp: connects the hover preview to the offscreen LDraw image renderer.
- src/desktop/mainwindow.cpp, src/desktop/mainwindow_p.h: add remembered View-menu options for top and bottom panels spanning the full width; add Float over, Keep on top, and Dock panel to dock context menus while preserving Don't Snap pins and the macOS dock-pin guard; remove the standalone Webcam menu entry; add one Panels → Scanner entry that opens the Cam tab; switch Sorting Cockpit from the checked View action and remember the last mode; preserve full-width corner preferences when applying default layout presets.
- src/desktop/standalonewebcampanel.h: new constant StandaloneWebcamPanelEnabled, set to false. The old hidden dock remains only to preserve saved layouts; setting the constant to true restores the panel.
- src/desktop/sortingcockpit.cpp: hides Scanner preview scrollbars unless the image overflows; compacts the Scanner top row while keeping Fill and How to use; restores the original phone QR and separates the newer local connection; avoids redundant phone-control restyling and coalesces phone-panel updates; tightens phone-panel spacing.
- src/desktop/quickaddbar.cpp: marks phone results so they use a single normal sound cue, keeps automatic phone adds from activating the window or moving focus, and stabilizes the compact status row.
- src/desktop/view.cpp: plays exactly the normal new-part or merged-part cue for a phone add in Sorting Cockpit, including asynchronous adds, and suppresses additional cues.
- src/desktop/phoneaddfeedback.h: new scoped state identifying phone-add processing.
- tests/tst_inlineadd.cpp: moves one existing screenshot from a hard-coded Linux path to the temporary folder; adds tests for the restored phone QR, 3D view and colored tooltip, dock spanning and floating, and the compact Scanner and preview scrollbars.
- tests/CMakeLists.txt: links the Qt QML and Quick modules needed by the 3D test.
- CHANGES.md: records this work.

## Checks

- macOS: rebuilt, bundled QML modules, signed, and verified the signature. Saved and verified Chris's open document before replacing the Desktop app. The new app reopened that document in Sorting Cockpit mode.
- macOS isolated tests: testPhoneQrRestored, test3DViewAndColoredTooltip, testDockFullWidthAndFloating, testScannerCompactTopAndFillScrollbars, testSortingCockpitToggleAndDrawerFilter, testPhoneConnectedHeaderCompactAndScreenshot, and testV25InteractiveMinifigBreakdown passed.
- Windows: built separately to C:\Users\acorn\psb71\3dfix and bundled QML modules; the existing running Surface app was not replaced or closed.
- Not pushed or deployed remotely.

# BrickStore 2.9 webcam scan feedback

December 28, 2026, CT. Built only; the running BrickStore was not restarted or replaced.

- src/desktop/sortingcockpit.cpp, src/desktop/sortingcockpit.h
  - Kept the existing camera capture and the existing auto-add path shared with phone scans.
  - Webcam snaps now show "Scanning…" immediately, then "Added <part> (qty N)" after an auto-add, or the match, recognition, or error message.
  - Camera capture and recognition time out after 8 seconds, clearing the in-flight state and ignoring late results.
  - Small webcam crops are upscaled so their short side is at least 320 pixels.
  - Added clearer tooltips for the preview, Center/Point toggle, Box −/+, and Center-mode corner dragging.
  - Added a one-time hint under the preview in Point mode; it disappears permanently after the first successful add.

# BrickStore 2.9 named cockpit layouts

December 28, 2026, CT. Built only; the running BrickStore was not restarted or replaced.

- src/desktop/mainwindow.cpp, src/desktop/mainwindow.h
  - Replaced the single-slot Save My Layout and Restore My Layout actions with one numbered Layouts list: built-in layouts 1–6, followed by user layouts starting at 7.
  - Added Save Layout As…, Save Current Layout Over, rename and delete for user layouts, and reset actions for built-ins. Overwriting and deleting require confirmation.
  - Saved layouts include dock state, floating dock geometry, inspector visibility, drawer mode, Scanner source tab, and the bottom shelf tab. Existing named layouts are retained, and the old single-slot layout migrates as My Layout.
  - Resetting built-ins keeps user layouts.
  - The default PC Cam & Catalog preset no longer opens Colors and still selects the Cam tab.
- src/desktop/cockpitlayoutstore.h
  - New file storing named layouts and separate built-in overrides in Config, and performing the one-time migration.
- src/desktop/cockpithelp.cpp
  - Updated the Layouts help text.
- BrickStore is a Qt app and has no `?v=` web asset version strings.

Checks: ninja BrickStore built without warnings or errors. An offscreen storage test passed with both INI and isolated native macOS settings, covering save, list, restore, rename, delete, built-in reset, and migration. The full BrickStore interface was not opened.

# BrickStore 2.9 faster phone scanning

December 28, 2026, CT. Built only; the running BrickStore was not restarted or replaced.

- src/scanner/phonecamera.cpp, src/scanner/phonecamera.h
  - Phone scans upload only the guide crop, up to 1024 px at JPEG quality 0.80. The full frame is encoded and sent only when recognition needs a retry or the Multi-Part Mat needs it.
  - The upload response returns the recognized part as soon as recognition finishes. Long polling delivers later updates immediately when they change, without overlapping polls.
  - Removed the post-scan recognizer box from the single-part phone flow, including overlay rendering, frozen-photo drawing, blob URLs and recognizerHold. Boxes drawn around each part are saved for multi-part scanning later. The fixed, resizable center guide and its crop remain.
  - Enlarged the center guide's corner marks to 28 px long and 4 px thick, and increased their touch area from 22 px to 30 px.
  - The phone shows the part name and number before loading pictures, price, alternatives and inventory. Repeated rendering and obsolete image retries were reduced.
- src/desktop/quickaddbar.cpp, src/desktop/quickaddbar.h
  - Publish the initial identification immediately after recognition, before desktop updates.
  - Handle on-demand full-frame uploads for retries and preserve full-size Multi-Part Mat images.
  - Encode banner and alternative pictures after publishing results, and cache encoded pictures.
  - Build the minifig parts list and its prices only when requested.
  - Compute color set counts once when preparing the phone's color list.
- src/scanner/core.cpp
  - Skip unnecessary upscaling of smaller phone images before recognition, and add timing logs.
- BrickStore is a Qt app and has no \`?v=\` web asset version strings. The cloud relay page was not changed; porting these changes remains deferred.

# BrickStore 2.9 phone center guide

December 28, 2026, 8:06 PM CT. Built and signed; not opened because Chris was still using the previous build.

## Changed files

- src/scanner/phonecamera.cpp
  - Fully removed the live phone detector: offscreen canvas sampling, background model, skin, shadow and Sobel masks, blob tracking, smoothing, crop-safety checks, and detector-specific styles.
  - Replaced it with a centered square green guide with four corner brackets, initially 62% of the stage's shorter side.
  - The guide can be resized by pinching the camera view or dragging a corner, between 25% and 90% of the shorter side. Its size is saved in localStorage. These gestures don't trigger a scan. The previous pinch-to-zoom is now used for resizing; the zoom buttons and slider still control camera zoom.
  - A scan crops to the current guide plus 8% padding. The one-time full-frame retry and the solid recognizer box shown for 4 seconds are retained.
  - The page JavaScript went from 81,779 bytes to 55,028 bytes.

## Checks

- Combined page JavaScript passed node --check.
- Built successfully. Ad-hoc signed Desktop/BrickStore-r7-2.9-phone-center-guide.app; codesign verification passed.
- Headless 390x844 screenshot of the guide taken without scanning. Resize gestures were not exercised on an iPhone.


# BrickStore 2.9 phone steady box

December 28, 2026, 8:00 PM CT. Local build; not switched over because the open document's count dropped.

## Changed files

- src/scanner/phonecamera.cpp and phonecamera.h
  - Stabilized the live phone box with a persistent background model, exposure and white-balance normalization, confirmation over several frames, hysteresis, smoothing, and a 600 ms hold.
  - Removes edge-connected skin and shadows, adds adaptive edge detection for clear and low-contrast parts, and trims boxes extending into a hand.
  - Uploads the full frame when the live box is mostly skin or unwanted edge-connected content.
  - Accepts a cropped photo together with its full frame.
- src/desktop/quickaddbar.cpp and quickaddbar.h
  - If a cropped photo isn't recognized, retries once with the full frame before reporting Not recognized. The phone maps a successful retry's box to the full frame.

## Checks

- Combined page JavaScript passed node --check.
- Built successfully. Ad-hoc signed Desktop/BrickStore-r7-2.9-phone-steady-box.app; codesign verification passed.
- Headless Chrome on synthetic plain off-white clips: red 1x3 held, bright and dark clear 1x2 held, nougat alone, empty mat, and hand only passed.
- Nougat held, hand entering from the right, and jitter/flicker clips sometimes extended the box beyond the part.
- Crop upload, full-frame fallback upload, crop safety, recognizer overlay mapping, and pause while hidden passed in the browser. The desktop retry itself was compiled but not exercised with a live recognition request.


# BrickStore 2.9 Colors follow-up

December 28, 2026, 12:10 PM CT. Not deployed.

## Changed files

- `src/desktop/view.cpp`
  - When the Colors dock is on the bottom shelf, it no longer switches to the shorthand chip strip. It keeps the sidebar Colors layout: Wheel, Groups, List, and the vertical color list with names and set counts.
  - Horizontal chip styles, if those chips are shown elsewhere, now use dark text on the light chip. Hover keeps dark text instead of turning white.
- `src/desktop/cockpitbottomshelf.cpp`
  - Bottom shelf color chips use dark text on the light chip. Hover keeps dark text.

## Checks

- Built `BrickStore.app` successfully.
- Ad-hoc signed `Desktop/BrickStore-r7-2.9-colors.app`. `codesign --verify --deep --strict` passed.
- Not visually checked on screen.

## Design-review request, not a code change

December 28, 2026, 12:14 PM CT. No code was changed for this note.

Chris asked for a Claude redesign of the cockpit color selector, covering the bottom-shelf Colors view, Groups, Known, the filter field, chip layout, label contrast, and hover states. The later instruction was not to narrow that scope: Claude should look for a better color selector overall, and may put proposed changes on a new branch for review. Do not merge or deploy.

Added finding: in the Catalog panel, Chris compared All Related and Nearby # side by side and saw no difference. Ask Claude whether one of those buttons should be merged or removed, or whether the distinction is worth keeping.

This request has not been sent to Claude yet, and the latest Mac source has not been pushed.


# BrickStore 2.9 independent panels and recent camera snaps

December 28, 2026, 12:20 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

## Changed files

- `src/desktop/quickaddbar.h`, `src/desktop/quickaddbar.cpp`
  - A recognized camera scan now emits `cameraScanRecorded` with the part, color, photo, confidence, and the auto-added row when there is one.
  - Before this, `recentScanRecorded` was connected but never emitted, so the Recent Scans list stayed empty.
- `src/desktop/cockpitbottomshelf.h`, `src/desktop/cockpitbottomshelf.cpp`
  - Recent Scans still records up to 15 snaps.
  - Added independent Recent Scans, Fig Rebuilder, and Set/Fig panel widgets.
  - The Bottom Shelf tabs stay in place.
- `src/desktop/mainwindow.h`, `src/desktop/mainwindow.cpp`
  - Added cockpit docks Recent Scans, Fig Rebuilder, and Set/Fig, listed in Panels.
  - Camera scans are stored on the bottom shelf list, and the Recent Scans panel reads that same list.
  - The three new docks are shown once, even if the saved layout does not include them.
  - Catalog search was not changed to include recent parts.

## Checks

- Built successfully.
- Ad-hoc signed `Desktop/BrickStore-r7-2.9-panels.app`. `codesign --verify --deep --strict` passed.
- The running window is still `BrickStore-r7-2.9-colors.app`. The new app was not opened, so the panels and snap list were not checked on screen.


# BrickStore 2.9 unified recent list

December 28, 2026, 12:24 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

## Changed files

- `src/desktop/quickaddbar.h`, `src/desktop/quickaddbar.cpp`
  - A Quick add that was not a camera recognition now reports the added or picked part as a manual recent item.
- `src/desktop/cockpitbottomshelf.h`, `src/desktop/cockpitbottomshelf.cpp`
  - Recent Scans keeps camera snaps and manually added or picked parts in one list, up to 20.
  - Saved Quick add history is loaded as added items.
  - The Bottom Shelf Recent Scans tab and the Recent Scans panel both have All, Camera, and Added filters.
  - Each row is labeled Camera or Added.
- `src/desktop/mainwindow.cpp`
  - Manual recent adds are stored with the recent list.
  - Saved Quick add history is loaded into that list at startup.

## Checks

- Built successfully.
- Ad-hoc signed `Desktop/BrickStore-r7-2.9-recent.app`. `codesign --verify --deep --strict` passed.
- Not opened on screen, so the unified list and filters were not visually checked.


# BrickStore 2.9 on-screen check

December 28, 2026, 12:24 PM CT. Not deployed. No code was changed for this note.

Chris checked these on screen:

- Auto-Price down arrow: verified. The down arrow works.
- Drawers panel: verified. Clicking between drawers u4980 and u4982 shows the contents correctly.
- Colors in the bottom shelf: in progress. It is improved, and it is still waiting on Claude's redesign.


# BrickStore 2.9 Catalog wrap when narrow

December 28, 2026, 12:27 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

## Changed files

- `src/desktop/catalogsidebarwidget.h`, `src/desktop/catalogsidebarwidget.cpp`
  - Catalog now chooses its scroll direction from its own size, including when it is resized while docked.
  - It stays a side-scrolling strip only when it is at least 420 px wide and wider than 1.45 times its height.
  - When it is narrower than that, or tall enough for more than one row, the cards wrap and the list scrolls down.
- `src/desktop/mainwindow.cpp`
  - The Catalog dock no longer forces side-scrolling just because it is in the top or bottom area. It uses the size check above.

## Checks

- Built successfully.
- Ad-hoc signed `Desktop/BrickStore-r7-2.9-catalog.app`. `codesign --verify --deep --strict` passed.
- Not opened on screen, so the wrap and scroll change was not visually checked.


# BrickStore 2.9 Catalog vertical default and alphabetical shelf tabs

December 28, 2026, 12:29 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

## Changed files

- `src/desktop/catalogsidebarwidget.cpp`
  - Correction: Catalog no longer switches to side-scrolling just because it is wide and short, which is what happened as soon as it was placed in the bottom shelf.
  - Catalog now defaults to wrapping cards and scrolling down.
  - Side-scrolling is used only when the Catalog itself is shorter than 110 px, so one card cannot fit for a down scroll.
- `src/desktop/cockpitbottomshelf.cpp`
  - The Set/Fig catalog inside the bottom shelf no longer starts in horizontal side-scroll mode.
  - Bottom shelf tabs are now in alphabetical order: Colors, Drawers, Fig Rebuilder, Recent Scans, Set/Fig, Variants.
  - Each tab still opens the same page. Only the tab order changed.

## Checks

- Built successfully.
- Ad-hoc signed `Desktop/BrickStore-r7-2.9-shelf.app`. `codesign --verify --deep --strict` passed.
- Not opened on screen, so the Catalog scroll and tab order were not visually checked.


# BrickStore latest code pushed for Claude color redesign

December 28, 2026, 12:29 PM CT. Not deployed. Not merged.

- The latest Mac working copy was committed and pushed to branch `v2.9-mac-latest` on GreatBrickLab/brickstore.
- A separate branch, `v2.9-color-selector-redesign`, was created from that code for Claude's color selector redesign.
- The redesign is for Chris to evaluate. It is not merged and not deployed.


# BrickStore 2.9 larger Set/Fig and Fig Rebuilder images

December 28, 2026, 12:31 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

## Changed files

- `src/desktop/cockpitbottomshelf.cpp`
  - Bottom shelf Set/Fig picks now use 72 px thumbnails, with the id under the picture, larger label text, and more space between cards. The row starts at the top left instead of sitting in the middle.
  - Bottom shelf Fig Rebuilder cards now use an 88 px fig picture, larger id and name text, and 36 px sibling pictures. The card is a bit wider.
  - The separate Fig Rebuilder panel uses the same 88 px fig picture and larger labels.
  - The separate Set/Fig panel uses the same 72 px thumbnails.

## Checks

- Built successfully.
- Ad-hoc signed `Desktop/BrickStore-r7-2.9-images.app`. `codesign --verify --deep --strict` passed.
- Not opened on screen, so the larger images were not visually checked.


# BrickStore bottom shelf redesign request

December 28, 2026, 12:31 PM CT. Not deployed. Not merged.

- The latest Mac code, including the larger Set/Fig and Fig Rebuilder images, was pushed to `v2.9-mac-latest`.
- Claude was asked for a full bottom shelf redesign proposal on branch `v2.9-bottom-shelf-redesign`, covering shared layout rules, consistent image sizing, scrolling, panel structure, and the Drawers resize lock.
- That proposal is for Chris to evaluate. It is not merged and not deployed.
- The separate color selector redesign is still on `v2.9-color-selector-redesign`.

# BrickStore bottom shelf redesign scope update

December 28, 2026, 12:36 PM CT. Not deployed. Not merged.

- The bottom shelf redesign request for Claude now includes Set/Fig, Fig Rebuilder, Recent Scans, Variants, Colors, Drawers, and Catalog.
- Chris reported that Recent Scans is not working. Claude is to investigate why and include the fix on branch `v2.9-bottom-shelf-redesign`.
- Variants images are too small and cannot be resized by the user. Image sizes should be adjustable, or consistently larger, across all bottom shelf panels.
- The latest code is already on `v2.9-mac-latest`. The first redesign pass was still running, so this expanded scope is queued to be applied on the same redesign branch after that pass finishes.
- Nothing was merged or deployed.

# BrickStore mouse-wheel quantity and color

December 28, 2026, 12:36 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

## Changed files

- `src/desktop/view.cpp` and `src/desktop/view.h`
  - In the sorting cockpit, clicking a quantity cell and scrolling the wheel up or down increases or decreases that lot's quantity. The change is written to the lot immediately, so clicking off leaves the new value saved.
  - Clicking a color cell opens the color popup. Scrolling the wheel there cycles colors, starting at the recommended color and then moving downward through the list. Wheel up moves the other way after that start.
- `src/desktop/documentdelegate.cpp`
  - If the quantity editor is open and focused, the wheel changes the number in the editor. Clicking off commits that editor value.
- `src/desktop/quickaddbar.cpp`
  - While the Quick Add quantity field is focused, the wheel increases or decreases the quantity to add.
  - While the Quick Add color field is focused, the wheel cycles colors starting from the top color in that list and then downward.

## Checks

- Built successfully.
- Ad-hoc signed `Desktop/BrickStore-r7-2.9-wheel.app`. `codesign --verify --deep --strict` passed.
- Not opened on screen, so the wheel behavior was not visually checked.
- The already open images build was left running.

# BrickStore Recent Scans redesign and Colors panel wheel

December 28, 2026, 12:40 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

## Recent Scans

- `src/desktop/cockpitbottomshelf.cpp` and `src/desktop/cockpitbottomshelf.h`
  - Bottom shelf Recent Scans no longer uses a horizontal strip of small 44 px pictures.
  - Cards wrap and scroll down, closer to Catalog.
  - Each card shows an 88 px picture, the part number, the description, the color, and Camera or Added. Photo-only uses a 112 px picture and hides the text.
  - Cards can be dragged with the same item drag Catalog uses.
  - Filters: All, Camera, Added, Parts, Minifigs, Sets, and Photo-only.
  - The separate Recent Scans panel uses the same cards, filters, and drag behavior.
- This Recent Scans layout is also added to the queued Claude bottom shelf redesign brief.

## Colors panel wheel

- `src/desktop/view.cpp` and `src/desktop/view.h`
  - Vertical wheel in the Colors panel cycles the selected row's color, starting at the recommended color and moving downward through the list.
  - Horizontal wheel jumps to the next or previous color family.
  - The color popup uses the same split: vertical cycles colors, horizontal jumps families.
  - Shade or saturation within a family was not added. BrickLink colors are separate named colors, not a continuous shade scale.
  - Wheel over a chip was not given a separate select action, because vertical wheel already selects the next color in that list.

## Checks

- Built successfully.
- Ad-hoc signed `Desktop/BrickStore-r7-2.9-recent-look.app`. `codesign --verify --deep --strict` passed.
- Not opened on screen, so Recent Scans and the Colors wheel were not visually checked.
- `Desktop/BrickStore-r7-2.9-images.app` was left as it was, and it was still the running app.

# Cloud Relay default URL and bottom shelf feedback

December 28, 2026, 12:40 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

## Cloud Relay default URL

- `src/desktop/quickaddbar.h`
  - `QuickAddBar::defaultPhoneRelayUrl()` now returns `https://brickstore-cam-staging.gbl.rocks` instead of an empty string.
  - A blank saved Phone Relay URL already falls back to that default, so the Phone QR Cloud Relay URL field is filled with the staging address when nothing else is saved.
  - A non-empty saved URL is left unchanged.
- `tests/tst_inlineadd.cpp`
  - The check that the default relay URL is empty now expects the staging address.

## Bottom shelf feedback for Claude

- Added Chris's review to the queued brief for branch `v2.9-bottom-shelf-redesign`: the bottom shelf is still clunky, and the button layout needs improvement. The screenshot showed the tabs Colors, Drawers, Fig Rebuilder, Recent Scans, Set/Fig, and Variants, with Recent Scans cards whose Row, Undo, and Del buttons look poorly arranged.
- Asked Claude to improve the button layout and overall panel chrome, keep the existing tabs and actions, and not merge or deploy.
- The app build succeeded and was signed as `Desktop/BrickStore-r7-2.9-relay-default.app`. `codesign --verify --deep --strict` passed.
- `tst_inlineadd` did not compile because of existing unused-variable errors at line 4867, unrelated to the relay default. The updated default-URL check was not run.
- The open Recent Scans look build was left running. The new relay-default app was not opened on screen.
- Chris sent a screenshot of Bottom Shelf Recent Scans. The first row has two cards on the right and a large empty area on the left. The next row fills from the left. Row, Undo, and Del are not visible on those cards. That screenshot and note were added to the redesign branch as `bottom-shelf-feedback.png` and `BOTTOM-SHELF-FEEDBACK.md`, and to the queued Claude brief. Not merged or deployed.
- Chris asked that the bottom shelf match the Catalog panel's design pattern, which he says was built well. Users should be able to control what is visible and what is not in the bottom shelf panels, similar to Catalog's options. Claude should study Catalog's layout, visibility controls, and design language and apply that approach. Added to `BOTTOM-SHELF-FEEDBACK.md` on `v2.9-bottom-shelf-redesign` and to the queued Claude brief. Not merged or deployed.
- A Colors panel screenshot arrived with no caption and was saved on that branch as `colors-panel-feedback.png`.

# Colors panel stray down arrow

December 28, 2026, 12:42 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

- `src/desktop/view.cpp`
  - The gear button on the Colors panel, `CockpitColorCustomizeBtn`, is an instant popup menu. Qt draws a small down arrow on that kind of button.
  - That arrow was hidden only when Colors was in horizontal mode. The bottom shelf keeps the sidebar Colors layout, so the arrow stayed visible there.
  - The menu arrow is now hidden in both layouts. The gear button and its customize menu stay.
- Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-colors-arrow.app`. Not opened on screen, so the arrow removal was not visually checked.

# Larger gear icons

December 28, 2026, 12:43 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

The gear character is used as a button in two places:
- `src/desktop/view.cpp`: Colors panel customize button, `CockpitColorCustomizeBtn`.
- `src/desktop/catalogsidebarwidget.cpp`: Catalog options button, `CatalogOptionsBtn`.

Both were 11 px. Both are now 18 px, with a minimum size of 28 by 26 px. The Colors gear still hides the leftover menu arrow.

Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-gears.app`. Not opened on screen, so the larger gears were not visually checked.

# Button colors and gear colors

December 28, 2026, 12:45 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

- `src/desktop/view.cpp` and `src/desktop/view.h`
  - The Colors panel was hardcoded dark, so its buttons stayed dark while Catalog followed the light theme.
  - Colors now uses the same light and dark button colors as Catalog, and updates if the theme changes.
  - The Colors gear keeps the larger 18 px size, hides the leftover menu arrow, and uses the same gear button colors as Catalog.
- `src/desktop/catalogsidebarwidget.cpp`
  - The Catalog gear keeps the larger 18 px size and now sets the same light or dark button colors explicitly, so a gear-only stylesheet cannot leave it a different color.
- Bottom shelf tabs already follow the light or dark theme. Some bottom shelf cards still use their own dark card colors; those were not changed in this pass.
- Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-button-colors.app`. Not opened on screen, so the colors were not visually checked.

# Button colors launch crash

December 28, 2026, 12:47 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

- Crash reports at 12:43 PM CT are from `Desktop/BrickStore-r7-2.9-button-colors.app`.
- Cause: `CockpitColorPickerWidget::applyPanelTheme()` set the Colors stylesheet, Qt sent a palette change, and `changeEvent` called `applyPanelTheme()` again. That recursion overflowed the stack on launch.
- `src/desktop/view.cpp`: `applyPanelTheme()` now ignores re-entry while it is applying the theme.
- The same launch also logged that the Colors stylesheet still had unsubstituted placeholders, because `QString::arg` did not fill `%1` through `%6`. Those colors are now inserted with `replace`.
- Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-button-colors-fixed.app`.
- Launched from the command line. It stayed open, wrote no new crash report, and did not log the placeholder warning.
- The earlier Desktop BrickStore apps were no longer on the Desktop when this crash was checked.

# Phone color pills: recommended color first

December 28, 2026, 1:08 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

- `src/desktop/quickaddbar.cpp`: the local Wi-Fi phone color pills were ordered by photo-color distance, so the color BrickStore recommended could sit third. The pills now put the scan's recommended color first, the same color the desktop list marks as recommended, then fill the remaining pills from the photo match, up to four, with no duplicate.
- The cloud relay phone page does not have these color pills yet. When that page is matched to local Wi-Fi, it should use this same order. The order is decided in the desktop app, so the relay page only needs to show `topColors` in the order it receives them.
- Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-phone-color-first.app`. The running `BrickStore-r7-2.9-button-colors-fixed.app` was left open, so the new pill order is not on screen until the new app is opened.

# Phone colors match the desktop list, and tap the photo to scan

December 28, 2026, 1:12 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

- `src/desktop/quickaddbar.cpp`: the local Wi-Fi phone color pills now use the same order as the desktop Colors list. The recommended color is first, then pinned colors, then the known colors by set count. The phone still shows the first four of that list.
- `src/scanner/phonecamera.cpp`: tapping the live camera picture takes the same photo as the gold shutter. A pinch to zoom does not take a photo. Buttons on the fallback screen are unchanged.
- The cloud relay phone page should get the same tap-to-scan behavior, and the same color order, when it is matched to local Wi-Fi.
- Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-phone-match.app`. The earlier running app was left open. The new behavior is not on the phone until the new app is opened and the phone page is reloaded.

# Phone shows the added part picture

December 28, 2026, 1:15 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

- `src/desktop/quickaddbar.cpp`, `src/scanner/phonecamera.cpp`, `src/scanner/phonecamera.h`: after a local Wi-Fi scan is added, the phone banner shows the catalog picture of the part and color that was added, next to the text. If that picture is not loaded yet, it shows the photo that was scanned.
- This build also includes the earlier phone changes: recommended color first, phone color pills in the desktop list order, and tap the camera picture to scan.
- The cloud relay phone page should get the same picture when it is matched to local Wi-Fi.
- Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-phone-picture.app`.

# Phone camera larger, with color pills and zoom over the photo

December 28, 2026, 1:18 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

- `src/scanner/phonecamera.cpp`: on the local Wi-Fi phone page, the camera view now fills the space between the scan banner and the action buttons. The color pills float over the top of the camera picture, and the zoom buttons and slider float over the bottom of it. The scan banner, including the added-part picture, stays above the camera. Tapping the camera picture still takes a photo. Tapping a color pill or a zoom control does not.
- The cloud relay phone page does not have this layout yet. It should get the same overlay when it is matched to local Wi-Fi.
- Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-phone-overlay.app`.

# Phone overlay controls more translucent

December 28, 2026, 1:20 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

- `src/scanner/phonecamera.cpp`: on the local Wi-Fi phone page, the floating color pills and the floating zoom controls are more translucent, so more of the larger camera picture shows through them. The labels stay light, with a dark shadow, so they remain readable.
- Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-phone-overlay-translucent.app`. The running picture build was left open because the phone is connected to it.

# Phone drawer controls reduced to one button

December 28, 2026, 1:22 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

- `src/scanner/phonecamera.cpp`: the local Wi-Fi phone page had three drawer buttons, Next Drawer, Scan Drawer, and Set Drawer. Those three are now behind one Drawer button beside the shutter. Tapping Drawer opens Scan Drawer, Set Drawer, and Next Drawer, so none of the three actions was removed.
- Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-phone-one-drawer.app`.

# Phone camera shutter button removed

December 28, 2026, 1:23 PM CT. Not deployed.

BrickStore is a desktop app, so there is no asset version query string to bump.

- `src/scanner/phonecamera.cpp`: the gold shutter button is gone from the local Wi-Fi phone page. Tapping the camera picture still takes the photo. The Drawer button stays beside where the shutter was. The ready text now says to tap the picture to scan.
- Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-phone-no-shutter.app`.

## Phone glass strip and approved extras (December 28, 2026, 4:45 PM CT) — not deployed
Approved by Chris in chat, 4:34 PM CT. Local Wi-Fi phone page only; the cloud relay page (`relay/src/phone-ui.js`) still needs these later.
- `src/scanner/phonecamera.cpp`: bottom area is now one side-scrolling glass strip (`#glassStrip`) with Drawer, Flashlight, +1 Qty, Undo and a "N lots · M pcs" counter; "More" color pill opens a full color list sheet in desktop order; drawer tag (`#drawerTag`) over the camera; other-match chips (`#matchChips`) shown when the top guess is uncertain; banner flash on add; new `/api/candidate-image` route for chip pictures.
- `src/scanner/phonecamera.h`: candidate image storage and route declarations.
- `src/desktop/quickaddbar.cpp`: sends the best match plus up to 3 others with pictures, full color list, current drawer and document lot/piece counts (counts only, no values or costs) to the phone; tapping a chip swaps the last added part in place as one undo step; forward declaration for `phoneCandidateList`.
- Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-phone-glass-strip.app`. BrickStore has no `?v=` asset versioning (Qt desktop app).
- Backups of the previous three files are in `/Users/chrisjames/psb-glass-backup/`.

## Match chip pictures always load (December 28, 2026, 4:55 PM CT) — not deployed
Chris: other matches "need to have an image also."
- `src/desktop/quickaddbar.cpp`: chips always ask for a picture; the desktop refreshes the candidate pictures at 0.7, 1.8, 4 and 8 seconds after a scan so pictures that were still downloading show up.
- `src/scanner/phonecamera.cpp`: chip picture retries up to 6 times if not ready yet, then leaves an empty slot so the chip layout stays even.
- Rebuilt and ad-hoc signed `Desktop/BrickStore-r7-2.9-phone-glass-strip.app`.

## Phone glass strip test fixes and square color pills (December 28, 2026, CT) — not deployed
Local Wi-Fi phone page. Approved by Chris.

### Earlier phone test fixes
- `src/scanner/phonecamera.cpp`, `src/scanner/phonecamera.h`, `src/desktop/quickaddbar.cpp`: other-match chips with catalog pictures show whenever there are two or more candidates, including when a variant warning is present, and stay hidden for a single candidate. Tapping a chip still swaps the part in place as one undo step.
- The banner uses the part's catalog picture as soon as the desktop retry refresh gets it. Until then it shows the scanned photo cropped to fill the square without distortion. The picture also refreshes after changing the match or color.
- The banner shows the part name on up to two lines, with color and quantity on their own line.
- The lot and piece counter is filled from the current document when the page loads and stays updated.
- The temporary added-part notice is smaller and sits below the color pills and drawer tag.

### This round
- `src/scanner/phonecamera.cpp`: removed the "COLOR" label and replaced the color pills with square buttons filled with each color, using lowercase three-letter abbreviations with contrasting text and a ring around the selected color. More colors fit in the row. The More button and its color sheet with set counts are unchanged.
- `src/scanner/phonecamera.cpp`: removed the duplicate top-bar drawer pill. The drawer tag over the camera remains and now sits below the color row. The Drawer button in the glass strip remains.
- `src/scanner/phonecamera.cpp`, `src/desktop/quickaddbar.cpp`: the check warning now states which condition fired. `View::shouldPlayVariantOrLowConfidenceCue` returns true when the top score is under 0.70, when the runner-up has a score above 0 and is within 0.10, or when `View::alternateItemsForLot` contains more than one item. The banner reports the first applicable condition in that order.
- `src/scanner/core.cpp`, `src/scanner/core.h`, `src/desktop/quickaddbar.cpp`, `src/desktop/quickaddbar.h`: phone recognition previously sent no result-count or threshold parameters, so the same recognition service returned up to 10 items with similarity of at least 0.5. BrickStore used the first five, skipped items missing from its catalog, and sent the phone up to four. Phone scans now request up to 10 items without the similarity cutoff in the same single request. Results under 0.5 are used only as extra alternatives, never as the automatically added part. Extra alternatives resolve unresolved results or duplicates and fill up to three recognition alternatives.
- `src/desktop/quickaddbar.cpp`: the phone's Other Matches row now lists exactly the items from `View::alternateItemsForLot`, the desktop alternates popup's list: recognition candidates first, then local catalog variants, without duplicates or a cap. Pictures use the same `View::variantPictureColor` color choice as the desktop popup. The row supports horizontal touch scrolling and is hidden when there are no alternatives.
- `src/scanner/phonecamera.cpp`, `src/scanner/phonecamera.h`, `src/desktop/quickaddbar.cpp`: the banner's color and quantity line shows the added lot's unit price in the document's currency. It refreshes on each poll, including after a swap, and is hidden while no price is filled. No costs or totals are sent.
- `src/desktop/view.cpp`: the desktop alternates popup opens above the row when there is not enough room below, and is clamped to the available area of the screen containing the row. Its size is unchanged.
- Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-phone-square-colors.app`. The earlier fixes were built as `Desktop/BrickStore-r7-2.9-phone-glass-fixes.app`.
- BrickStore is a Qt desktop app with no `?v=` asset version query strings.

## Phone bounding box, camera resume, and scrollable colors (December 28, 2026, CT) — not deployed

BrickStore is a Qt desktop app and serves its phone page directly, so there are no `?v=` asset query strings to bump.

### Changed files
- `src/desktop/quickaddbar.h`, `src/desktop/quickaddbar.cpp`: The phone receives the recognizer's bounding box as normalized coordinates through `/api/last-scan`, including when the scan waits for a drawer prompt. Colorless items, such as minifigs, are marked so the phone can hide their colors.
- `src/scanner/phonecamera.cpp`:
  - Draws a thin green rounded rectangle over the live phone camera for 4 seconds or until the next scan. The rectangle uses the same cover cropping and zoom as the camera. No rectangle appears if the scan has no box.
  - Removed the "Check: ..." reason from the banner. The banner keeps the part name and the color, quantity, confidence, and price line, as well as the amber border and double-check cue.
  - Restarts the camera with the original constraints when returning to the page. The video and any fallback captured photo fill the frame with `object-fit: cover`, and the layout is recomputed after loading, resizing, and orientation changes.
  - The color row now contains every color in the same order as the full color sheet and scrolls horizontally with native touch scrolling and no scrollbar. More stays pinned on the right. The selected color remains marked, and the drawer and scan overlays do not capture touches.
  - Hides the color row and More button for colorless items and omits the color from their banner.

### Checks
- Built successfully and ad-hoc signed `Desktop/BrickStore-r7-2.9-phone-bbox.app`; `codesign --verify --deep --strict` passed.
- Headless Chrome test with a simulated camera and simulated scan responses passed for the bounding box, zoom mapping, resizing, color scrolling, colorless items, and camera restart. Not tested on a physical iPhone.
- Saved and reopened `RESTORED RESTORED Untitled.bsx` with 30 lots and 32 pieces, restored Sorting Cockpit Mode, started the local phone server, and confirmed Auto-Add is on.

## Phone minifig parts, drawer look-alike warning, and live box (December 28, 2026, CT) — not deployed

BrickStore is a Qt desktop app and serves its phone page directly, so there are no `?v=` asset query strings to bump.

### Changed files
- `src/scanner/phonecamera.h`, `src/scanner/phonecamera.cpp`
  - Added read-only `/api/inventory` and `/api/inventory-image` for the last scanned item's catalog inventory.
  - `/api/last-scan` includes `hasInventory`.
  - Tapping the banner picture of an item with a catalog inventory opens a bottom sheet of its parts: catalog picture, part number, name, color, quantity, and BrickStore's auto-price value for that part and color in the document currency, plus a total. Prices not loaded yet show "…" and fill in on later polls with the picture retry timing. The sheet does not add or change lots. A small "Parts" hint sits on the banner picture.
  - After a phone scan is added, `drawerLookAlike` can carry one short line such as "drawer has 3003 in lbg". The phone shows that line and plays the double-check tone once, unless the scan already played the variant tone.
  - Live box: from the camera's first frame, and again after the page resumes, the page samples the video about 9 times a second on a small canvas. It estimates the background from the border pixels, marks pixels whose chroma differs from that background (ignoring pixels much darker than the background, and also pixels clearly brighter than it), cleans the mask, and takes the largest blob that is at least 1% of the frame and does not touch more than 2 edges. The box is smoothed and follows the part. It is a dashed green box. When no blob is found, a faint dashed guide about 60% of the frame stays centered. The detector pauses while the page is hidden and makes no network calls.
  - This is a simple background-difference detector, so it works best on a plain mat.
  - When a tap-to-scan happens while a live box is locked on, the captured photo is cropped to that box plus about 12% padding before upload. With no live box, the full photo is uploaded. The recognizer's returned box is mapped back to full-frame coordinates so the solid post-scan box lands on the part. The solid box stays 4 seconds, then the live box returns.
- `src/desktop/quickaddbar.h`, `src/desktop/quickaddbar.cpp`
  - Builds the inventory from the item's catalog consists-of list, skipping alternates. Prices use the same price-guide lookup as cockpit auto-price. No costs, customer data, or pricing settings are sent.
  - Compares a newly auto-added phone lot only with other lots in the same drawer. A conflict is the new item appearing in another lot's alternates, or the same item in a look-alike color.

### Checks
- `node --check` on the combined page JavaScript passed.
- Built and ad-hoc signed `Desktop/BrickStore-r7-2.9-phone-minifig.app`. `codesign --verify --deep --strict` passed.
- Headless Chrome with the fake tan-plate camera: live dashed box around the plate soon after the camera connected, about 9 detector updates per second, detector stopped while hidden, tap upload cropped to the boxed part, recognizer box shown solid and then live again, Parts sheet showed "…" then filled prices, drawer warning line shown. Simulated scan responses; no parts were added to the document. Not tested on a physical iPhone.

## Camera-fix build (Dec 28, 2026, 8:15 PM CT) — BrickStore-r7-2.9-camera-fix.app
- src/desktop/sortingcockpit.cpp: CockpitInspectorWidget::startWebcam now calls Scanner::Capture::checkSystemPermissions before creating QCamera (macOS returned blank frames for HD Camera and iPhone Camera because the cockpit never requested camera access). Restarts the camera after the user answers the prompt; shows a status line if access is denied; shows QCamera::errorOccurred text in the status label.
- src/desktop/sortingcockpit.h: added m_cameraPermissionOk.
- Backup of pre-change file: ~/psb-glass-backup/sortingcockpit-before-campermission.cpp
- BrickStore is a Qt app with no ?v= asset strings.

## Quick-clear build (Dec 28, 2026, ~8:15 PM CT) — BrickStore-r7-2.9-quick-clear.app
- src/scanner/phonecamera.cpp (phone page JS): post-scan recognizer box now clears after 1.5 s instead of 4 s, and any touch on the camera stage clears it immediately so the guide can be resized/next scan taken without waiting. Backup: ~/psb-glass-backup/phonecamera-before-quickclear.cpp
- KNOWN BUG (open): on Cmd-Q with a modified document, the save prompt appears and BrickStore quits ~1 s later without saving. Seen twice at ~8:12 and ~8:16 PM CT.

## Webcam-resize build (Dec 28, 2026, ~8:22 PM CT) — BrickStore-r7-2.9-webcam-resize.app
- src/desktop/sortingcockpit.cpp (fitScanSourceStack): when the Webcam source is selected, the source stack and webcam card expand vertically (stretch 100) so the live preview grows with the floating Scanner window; Phone/Multi keep natural height. Backup: ~/psb-glass-backup/sortingcockpit-before-webcamgrow.cpp

## Webcam panel rebuild (Dec 28, 2026, ~8:30 PM CT) — built in build-mac/BrickStore.app only, not swapped in
- src/desktop/sortingcockpit.cpp/.h: the webcam card's QVideoWidget preview is replaced by WebcamPreviewWidget, a painted preview fed from its own QVideoSink. It aspect-fits the picture, uses an Expanding size policy and is at least 160 px tall, so it grows with the Scanner window. It draws a centered green square guide styled like the phone page (thin border, bold corners, corner handles). The guide resizes by dragging a corner, using the mouse wheel, or the Box -/+ buttons, from 25% to 90% of the picture's shorter side. The size is saved in Config key Scanner/WebcamGuideScale.
- Clicking the preview snaps a part, the same as Snap Part. A press that starts on a guide corner only resizes the box and never snaps.
- Snap Part and a preview click crop the captured still to the guide plus 8% padding before recognition. If that crop isn't recognized (no items, or the scan fails), the full frame is scanned once. Snap Mat, the Shutter view and auto-snap still use the full frame.
- Added a collapsible "Controls" row: zoom, focus (Auto/Manual plus a manual distance slider), exposure compensation, white balance, and Reset. Each control shows only if the selected camera supports it. The controls refresh when the camera starts or changes, and a note appears if the camera offers none of them.
- The camera permission request in startWebcam(), fitScanSourceStack(), and the existing buttons are unchanged. Qt app, so there are no ?v= asset strings.
- Backups: ~/psb-glass-backup/sortingcockpit-before-webcampanel.cpp, ~/psb-glass-backup/sortingcockpit-before-webcampanel.h, ~/psb-glass-backup/CHANGES-before-webcampanel.md

## Webcam panel narrow and short windows (Dec 28, 2026, 8:32 PM CT)
- src/desktop/sortingcockpit.cpp: webcam bottom buttons now wrap onto additional rows with FlowLayout. The camera list shrinks before Start/Stop. Preview minimum height is 100 px. The webcam card and Scanner scroll area get a minimum size that keeps all buttons and the status visible; other sources keep their previous sizing. Backup: ~/psb-glass-backup/sortingcockpit-before-webcamwrap.cpp (header also backed up, unchanged). Qt app, no ?v= asset strings.

## Webcam Center / Point modes (Dec 28, 2026)
- src/desktop/sortingcockpit.cpp/.h: added a Center/Point toggle to the webcam button row, saved in Scanner/WebcamGuideMode. In Point mode the green box follows the mouse, hides when the mouse leaves, and a click scans a square crop at that location plus 8% padding, clamped to the frame, without a full-frame retry. Clicks during a scan are ignored, and the clicked box flashes briefly. Both modes share the box size. Snap Mat and Shutter are unchanged. Qt app, no ?v= asset strings. Backups: ~/psb-glass-backup/sortingcockpit-before-pointmode.cpp and .h.

## Small-box build (Dec 28, 2026, ~8:38 PM CT) — BrickStore-r7-2.9-small-box.app
- src/desktop/sortingcockpit.cpp: webcam guide minimum scale 0.25 -> 0.05 (Chris needs a smaller box for tiny parts in Point mode); wheel and Box -/+ now resize proportionally (x1.08 / x1.12 per step) instead of fixed +-0.04/0.05. Backup ~/psb-glass-backup/sortingcockpit-before-smallbox.cpp

## PC Cam layout build (Dec 28, 2026, ~8:41 PM CT)
- src/desktop/mainwindow.cpp: layout preset "2. Desk Webcam & Catalog" renamed "2. PC Cam & Catalog"; applying it now selects the Cam tab in the Scanner panel. Backup ~/psb-glass-backup/mainwindow-before-pccam.cpp
- src/desktop/cockpithelp.cpp: help text updated to the new layout name.

## Wide Scanner dock, floating-dock pins, and webcam scan feedback (Dec 28, 2026, CT) — BrickStore-r7-2.9-widedock.app
- src/desktop/sortingcockpit.cpp/.h: when the Scanner dock is wider than 1.6 times its height, the Cam/Phone/Multi/Photo tabs share a horizontal top row with the camera list and Start/Stop. The preview takes the full width and remaining height, while the camera image keeps its aspect ratio and the whole frame remains visible. Snap Part, Snap Mat, box size, Center/Point, Controls, and Lock form a wrapping row below it, followed by the session count, with scan status at the right when it fits. Narrow or tall docks restore the previous layout.
- src/desktop/mainwindow.cpp: Scanner layout also updates when a docked Scanner is resized. A shared helper adds a "Don't snap: float freely without docking" pin to every cockpit dock's floating title bar. Pinning sets no allowed docking areas; unpinning restores the original areas. The setting is saved per dock.
- src/desktop/desktopapplication_mac.mm: adds that pin to the native macOS floating title bar, preserving the existing native title-bar buttons.
- src/desktop/sortingcockpit.cpp/.h: webcam scan feedback in Center and Point modes. An added part shows a fading click-point popup with its catalog image, part number, and known color; no candidates shows a "?" / "Not recognized" badge.
- Right-clicking the webcam preview undoes recent webcam-scan adds in reverse order, using the document undo stack when that scan is the top command and reversing the lot change otherwise. Shows "Undid <part>", a red flash, and tooltip guidance.
- If the best webcam match scores below 70% (the existing low-match threshold), a popup offers the top three candidates instead of auto-adding. Click or press 1/2/3 to add one through QuickAddBar; Esc, an outside click, or 6 seconds dismisses it.
- Added the compact "Session: N parts · M lots" counter under the preview. It counts added quantities and distinct new lots, resets when the camera starts or the × button is clicked, and decreases on right-click undo.
- Added a Lock button beside Controls, visible only for cameras with manual focus or exposure. It freezes supported focus, exposure, and white-balance settings and returns them to automatic when switched off.
- Webcam adds reuse existing cockpit sounds: existing View tones remain for drawer-mode adds, and missing normal tones or a new-drawer tone are played through View::playFeedbackTone, respecting mute. Not recognized keeps the existing buzz, and undo plays RowUndone. Showing the unsure popup plays no sound.
- src/desktop/quickaddbar.cpp/.h: an explicitly chosen candidate is added through the normal applyScannedCandidates path without changing the saved Auto-Add setting.
- src/desktop/flowlayout.cpp: the wrapping layout skips the Lock button while it is hidden.
- src/desktop/view.cpp: wheel color cycling ping-ponged between two colors. The wheel now cycles through the ordered colors unless the current color is unset or not in that list.
- Backups: ~/psb-glass-backup/*-before-widedock.*. Document backup: ~/psb59/before-widedock.bsx.
- Checks: ninja BrickStore built successfully; ad-hoc signing verified. An offscreen test of the wide/narrow layout controller passed. Live camera scanning was not exercised after the swap.
- BrickStore is a Qt app with no ?v= asset strings.


## Windows Surface build of the widedock source (Dec 28, 2026, ~9:30 PM CT)
- Synced this Mac r7 source to the Surface repo C:\Users\acorn\brickstore on local branch mac-r7-sync (not pushed). MSVC-only compile fixes, no behavior change:
- src/desktop/mainwindow.cpp/.h: renamed the local variable and parameter `data` to `layoutData` in captureCockpitLayout() and restoreCockpitLayoutData(), because MSVC /W4 /WX flags C4458 (hides QWidget::data).
- src/desktop/cockpitbottomshelf.cpp, catalogsidebarwidget.cpp, view.cpp: in stylesheet strings split across lines, the continuation line `"..."_qs` now has the `u` prefix (`u"..."_qs`). MSVC rejects a `u"..."` literal joined to a narrow `"_qs` literal (C3688). The string contents are unchanged.
- Mac backups: ~/psb-glass-backup/<name>-before-winsync.

## Click-point color pick and unsure-part pick fix (Dec 28, 2026, ~10:00 PM CT)
- src/desktop/sortingcockpit.cpp: after a recognized webcam scan is added, the click-point popup now shows up to 4 color swatches when the color is in question. Hovering a swatch shows "Change color to <name>"; the current color has a green border. Clicking a swatch changes the just-added lot's color and updates the popup text and thumbnail. Clicking a swatch never starts a new scan. While swatches are shown the popup stays about 4 s and does not fade while the pointer is over it. A new click elsewhere on the preview dismisses it and scans normally. Swatches have no number keys, so 1/2/3 stay with the part pick. No swatches when Color Lock is on, or when the part has one or fewer known colors.
- Uncertainty rule: the part has more than one known color (not counting Not Applicable), and View::photoMatchTopColors(item, crop, 4) returns at least two colors, and at least one of these is true: the recognizer returned no color, the crop could not be sampled, the best photo color differs from the lot's color, the best photo color is a poor match (deltaE > 20), or the runner-up is within 8 deltaE of the best. Swatches are the lot's current color first, then the photo-matched colors, deduplicated, max 4.
- Undo: when the scan's own undo command is still on top, the color change is folded into it with DocumentModel::amendLastCommand, so one right-click undo removes the add. Otherwise the color change is a normal undoable changeLot; the undo entry records the new color and those color commands, and right-click undo reverts them first, then undoes the add.
- Unsure part pick fix: candidates are deduplicated by item+color and null items are dropped. Only real candidates get a button. If one real candidate remains, it is shown as a single button that adds on click (it is not auto-added, because its score is under 70%). If none remain, the scan shows "Not recognized".
- Labels are dynamic: one choice says "Not sure — choose this part (1)"; otherwise "Not sure — choose a part (1–N)". Keys 1..N only; the existing check already limited keys to the shown count.
- Root cause of "clicking a choice does not add" (popup showed "Not recognized" after the click): mouse presses are delivered to the QWindow first, and the application event filter that dismisses the choices on an outside click saw that QWindow event. A QWindow is not a QWidget, so the old check treated every press, including a press on a choice button, as an outside click and hid the popup on mouse-down. The release then landed on the webcam preview, which started a new snap at that spot; that crop was often not recognized, hence "Not recognized", and the chosen candidate was never added. Fix: a press inside the popup's geometry is never treated as outside, and the preview ignores presses and releases that land on the popup, or on the spot it occupied during the click that closed it, so they cannot start a scan. The chosen candidate is added from the stored candidate list through QuickAddBar::applyScannedCandidates (chosen = true), never by re-recognition.
- src/desktop/sortingcockpit.h/.cpp: added testWebcamChoiceClick() regression helper. tests/tst_inlineadd.cpp: testWebcamChoiceClickAddsChosenCandidate shows two choices, clicks choice 2 through the window, and checks that exactly that part was added and no new scan started. Passed (offscreen).
- Windows: build-arm64\bin\BrickStore.exe is locked by the older running BrickStore, so the new exe was linked to C:\Users\acorn\psb66\colorpick\BrickStore.exe.
- Backups: C:\Users\acorn\psb66\*-before-colorpick.*; Mac ~/psb-glass-backup/*-before-colorpick.

## Dock pin crash on re-dock (Dec 28, 2026, ~10:03 PM CT)
- Crash on Mac when a floating cockpit panel was docked again (reports BrickStore-2026-12-28-215822/215846/215856.ips): CockpitDockPin::sync() called cockpitMacRemoveDockPin(), which asked every NSWindow for titlebarAccessoryViewControllers, including windows that no longer had a title bar. AppKit raises an NSException there, which aborted the app.
- src/desktop/desktopapplication_mac.mm: install, match, and remove helpers skip any NSWindow that is missing or lacks NSWindowStyleMaskTitled, and wrap the accessory calls in @try/@catch.
- src/desktop/mainwindow.cpp: the native pin is only installed or checked while the dock is floating and has a live window handle, which also covers topLevelChanged arriving before the native window is recreated. On Windows and other non-native title bars, the custom floating title bar is only created when the dock has a window handle.
- Backups: ~/psb-glass-backup/mainwindow.cpp-before-pincrash and desktopapplication_mac.mm-before-pincrash.

## Scanner cleanup and photo-click (Dec 28, 2026, 10:25 PM CT)
- src/desktop/sortingcockpit.cpp, src/desktop/sortingcockpit.h
  - Removed the Multi tab, Snap Mat, Snap Part, and Box −/+ buttons. Center is now Box and Point is now Point and click.
  - Box mode: the box can be dragged and stays where it is left (remembered). Dragging the box and releasing scans there; a plain click scans; corner or wheel resizing does not scan.
  - Point and click: a click scans at the pointer; pressing and dragging paints a green stroke, and releasing scans the painted area.
  - Click-point popup: scrolling over it steps through more colors. When the part's known colors match the photo poorly, the guesses also draw on all colors.
  - Hovering a swatch or a part choice shows its short name at once in a caption beside the popup, without the tooltip delay. Other color hover texts now show only the color name.
  - Both popups can be resized with the corner grip or Ctrl/Cmd+wheel, and the T toggle hides or shows their text. Size and text setting are remembered.
  - The Photo tab shows a still picture from the phone, an image file, or the clipboard, and scans it with Box and Point and click. Dots mark scanned spots.
  - How to use toggles a scrollable instruction panel. Camera only appears when the webcam has adjustable settings; Lock is inside it.
  - View controls: a magnifier loupe in Point and click (🔍 toggle; Alt/Option+wheel changes 1.5–5×); Shift+wheel digital zoom from 1–6× with a zoom badge; middle-drag or Space+drag panning; double-click to reset; and a Fit/Fill toggle. Fill and loupe settings are remembered. While zoomed or panned, a single click waits up to 0.3 s before scanning so a double-click reset does not add a part.
  - Added the Scan a Drawer webcam barcode scan to drawer prompts, and a popup on the drawer chip above the table to type, pick, or scan a drawer. The popup closes once a drawer is set.
  - Added testScannerGestures() for these gestures and the Fill, zoom, and pan coordinate mapping.
- src/desktop/cockpithelp.cpp, src/desktop/cockpithelp.h: the How to use instructions live here in one list; updated the Scanner and Smart Colors help.
- src/desktop/view.cpp, src/desktop/view.h: removed the Wheel and Groups color picker modes, leaving the list. Mouse-wheel color cycling stays. Added the hooks that put Scan a Drawer in the drawer prompt, repaint the Show in catalog button on hover, and simplified the color chip hover text.
- src/desktop/quickaddbar.cpp, src/desktop/quickaddbar.h: a chosen candidate is added in the color it was shown in unless Color Lock is on. Forwards phone still photos and applies scanned drawer codes.
- src/scanner/phonecamera.cpp, src/scanner/phonecamera.h: added a Send Photo button to the phone page that sends a full-size still to the Photo tab.
- src/desktop/documentdelegate.cpp: Modify Item now opens with the clicked row's part; the Picture column had passed an image instead of the part. Description text stops before the ⊞ button, which now has a background chip, a hover highlight, and the tooltip "Show in catalog".
- src/desktop/selectitem.cpp, src/desktop/selectitem.h: added selectItemInCategory(), which clears any filter and selects the part in its own item type and category.
- src/desktop/selectitemdialog.cpp, src/desktop/selectitemdialog.h: Modify Item re-selects and scrolls to the part after it is shown, has a × close button in the top-right corner, and closes with Esc.
- tests/tst_inlineadd.cpp: updated for the removed controls and color modes, and added tests for the scanner gestures, chosen candidate color with Color Lock, the drawer chip popup, and Modify Item.
- Backups: Mac ~/psb-glass-backup/*-before-cleanup. Windows exe: C:\Users\acorn\psb67\cleanup\BrickStore.exe.

## Scanner tabs always in top row (Dec 28, 2026, CT)
- src/desktop/sortingcockpit.cpp: Cam, Phone, and Photo tabs always stay in the top row, left of the camera list and Start/Stop. The row wraps when narrow, and the preview always uses the full width below. Removed the left-column layout. The existing wide/narrow arrangement of the controls below the preview is unchanged.
- src/desktop/flowlayout.cpp, src/desktop/flowlayout.h: added an opt-in setting used by the Scanner top row to skip hidden controls and keep wrapped controls within the row.
- Box mode is temporarily disabled for both the webcam and the Photo tab. The Box / Point and click toggle is not created, and point-and-click behavior is always used, ignoring the saved mode without overwriting it. Box mode code remains compiled. To restore it, set `ScannerBoxModeEnabled` to `true` near the top of the webcam preview section in src/desktop/sortingcockpit.cpp, and restore the previous help text from ~/psb-glass-backup/cockpithelp.cpp-before-toprow (Surface: C:\Users\acorn\psb68\cockpithelp.cpp-before-toprow) as needed.
- src/desktop/cockpithelp.cpp: How to use is now a short list of less obvious controls. The magnifier remains available.
- Painting uses the current green box size as the brush width, including changes made by scrolling mid-stroke. The minimum box scale is now 0.03.
- Result popup: resizing the corner changes width and height independently. It shows up to 16 colors in order, with 24–40 px swatches and a second row when tall enough. Parts with one or no known colors never show color swatches, and scrolling over their popup does not change color. Swatches still appear only when the color is uncertain.
- Choose-a-part popup: retaining up to 16 real recognition candidates, it shows additional candidates when enlarged and wraps into rows. No placeholder choices are added.
- Backups: Mac ~/psb-glass-backup/*-before-toprow; Surface C:\Users\acorn\psb68\*-before-toprow. Document backup: ~/psb59/before-toprow.bsx.
- Builds: Mac ~/Desktop/BrickStore-r7-2.9-toprow.app; Surface C:\Users\acorn\psb68\toprow\BrickStore.exe.

## Scanner auto-add, popup polish, drawers, and phone pairing (Dec 28, 2026, CT) — not deployed
- src/desktop/sortingcockpit.cpp, src/desktop/sortingcockpit.h
  - Both Scanner popups have a small × close button beside the existing T text toggle. Closing does not add or remove a part.
  - Popups are placed away from the clicked part, the brush box, and the painted stroke, and stay within the preview.
  - When Auto-Add is on, a top match with a score of at least WebcamConfidentAutoAddThreshold (0.90, 90%) and a decisive color is added immediately. A single known color, a colorless item, or a Color Lock matching a known color counts as decisive. Otherwise the sampled photo color must be within deltaE 20 of the best known color and at least 8 ahead of the runner-up. Special finishes also require the recognizer to agree.
  - A compact "Added" popup lets the user change the part or color. The change edits that lot; if the scan was merged into an existing lot, only the newly scanned quantity is split off.
  - The confirmation has a corner countdown that pauses on hover or interaction. Clicking it cycles 1, 1.5, 2, and 3 seconds (default 3), saved as Scanner/ConfirmDurationMs.
  - Scores below 90% keep the previous behavior: below 70% shows the pick popup, and the rest follows the existing Auto-Add setting. A score of 90% or more with an uncertain color shows the pick popup. AutoAddOnScan itself was not changed.
  - Popup scrolling and swatches use only the catalog's known colors.
  - Horizontal and vertical scrollbars pan a zoomed preview and are hidden when that direction cannot scroll.
  - Scan a Drawer continuously decodes live frames (about every 250 ms plus decoding time), alternating in full-resolution frames and, on Mac, system QR detection. Clicking its small preview or the main preview reads the drawer code. While it is active, the main preview does not add parts. Success shows a short confirmation and the existing audio cue; Cancel stops scanning.
  - Added copies of frequently used controls to the wrapping top row, after the existing tabs and camera controls: Scan Drawer / Scan Next Drawer and Undo; Brush size and Color Lock; Zoom and Fit/Fill; Camera settings; How to use. Existing controls remain where they were. The magnifier and other less frequent controls stay in the lower row to avoid crowding. To remove the top-row Color Lock button, set ScannerTopColorLockEnabled to false in src/desktop/sortingcockpit.cpp.
  - The Scanner's Phone tab now uses a separate local Wi-Fi phone server and QR code, leaving the regular phone clicker connection unchanged. Photos become stills; live frames appear in the same preview for clicking or painting.
- src/desktop/view.cpp: Color cell scrolling and photo color matching use only catalog known colors. Removed the paths that added observed colors, unrelated suggestions, or the full color catalog. A part with one known color does not change when scrolling.
- src/desktop/desktopapplication_mac.mm, src/desktop/CMakeLists.txt: macOS QR detection for drawer labels.
- src/scanner/phonecamera.cpp, src/scanner/phonecamera.h: added live preview frames through the existing authenticated full-frame endpoint (live=1). The phone page itself was not changed; the required page is specified in ~/psb69/APP-BUILDER-SCANNER-PHONE-SPEC.md on the Mac.
- src/common/config.cpp, src/common/config.h: optional BRICKSTORE_TEST_SETTINGS environment variable redirects settings to a separate INI file for tests. Normal launches are unchanged.
- tests/tst_inlineadd.cpp: added testScannerAutoAddPolish for popup placement and closing, countdown, scrollbars, known-color scrolling, replacing a just-added part, split corrections, and the new top-row controls.
- Checks: Mac build succeeded. testScannerAutoAddPolish passed on the Mac with isolated settings.
- Backups: Mac ~/psb-glass-backup/*-before-autoadd; Surface C:\Users\acorn\psb69\before-autoadd. Document backup: ~/psb59/before-autoadd.bsx.
- Builds: Mac ~/Desktop/BrickStore-r7-2.9-autoadd.app; Surface C:\Users\acorn\psb69\autoadd\BrickStore.exe.

## Draggable Scanner popups (Dec 29, 2026, CT) — not deployed
- src/desktop/sortingcockpit.cpp: The part picker and the auto-add confirmation can be dragged by a small dotted grip or by any area that isn't a control. Dropping saves the direction and distance from the clicked point to the popup center, shared by later popups (Scanner/PopupPositionDirection, Scanner/PopupPositionDistance, plus the saved popup size). Popups flip or clamp at the preview edges. Without a saved position, the existing automatic placement is used. Double-click the move grip or click the small Auto button to reset. The bottom-right resize grip is unchanged.
- src/desktop/sortingcockpit.h, tests/tst_inlineadd.cpp: Added testScannerPopupDrag, using isolated test settings.
- src/desktop/cockpithelp.cpp: Added a short How to Use note about moving popups and restoring automatic placement.
- Checks: Mac build succeeded. testScannerPopupDrag and testScannerAutoAddPolish passed on the Mac with isolated settings.
- Backups: Mac ~/psb-glass-backup/*-before-popupdrag; Surface C:\Users\acorn\psb70\before-popupdrag. Document backup: ~/psb59/before-popupdrag.bsx.
- Builds: Mac ~/Desktop/BrickStore-r7-2.9-popupdrag.app; Surface C:\Users\acorn\psb70\popupdrag\BrickStore.exe.

## [Dylan] Scanner discoverability in Sorting Cockpit (Dec 29, 2026, CT) — not deployed
- Requested by: Dylan.
- src/desktop/mainwindow.cpp, src/desktop/mainwindow.h: Cockpit now shows the Scanner on the Cam tab in the default layout, on first run, and when a saved layout does not include it. Older saved layouts that hid the Scanner show it once; closing it afterward is remembered. The Scanner sits at the top of the right-hand panels.
- src/desktop/mainwindow.cpp: Added a Scanner button with a camera icon to the Cockpit top bar, which replaces the standard toolbar in Cockpit. It shows and raises the Scanner on the Cam tab.
- src/desktop/mainwindow.cpp: The menu bar had no Panels menu on Windows or macOS; Panels was only a button on the Cockpit top bar. Added a Panels menu between View and Extras while in Cockpit, with Scanner first.
- src/desktop/mainwindow.cpp: Empty documents and the welcome page show "Click Scanner to add parts with your camera, or use Add Items."
- tests/tst_inlineadd.cpp: Added testCockpitScannerDiscoverability and updated the default-layout test.

## [Dylan] Scanner Cam tab top bar contrast (Dec 29, 2026, CT) — not deployed
- Requested by: Dylan.
- src/desktop/sortingcockpit.cpp: The Cam tab top bar used light text and icons intended for a dark background in both themes. Buttons, the camera list, sliders, labels and icons now follow light and dark mode. Every button has a visible background and border at rest. Disabled controls use readable muted text. Next/Drawer, Undo, Color, Fit and Help remain enabled when the camera is off.
- tests/tst_inlineadd.cpp: Added testScannerHeaderContrast, which checks rendered buttons in light and dark mode with the Fusion and Windows Qt styles: at least 4.5:1 for text and 3:1 for boundaries.

## [Dylan] Mouse wheel resizes the Scanner box (Dec 29, 2026, CT) — not deployed
- Requested by: Dylan.
- src/desktop/wheelguard.h, src/desktop/sortingcockpit.cpp: The global scroll-only wheel guard intercepted wheel events over the camera preview and sent them to the surrounding scroll area. The preview now receives those events. Plain wheel resizes the green box and updates the brush-size slider, including high-resolution and pixel-only wheel events; Shift + wheel still zooms. Other scroll areas keep their existing behavior.
- tests/tst_inlineadd.cpp, src/desktop/sortingcockpit.cpp: Added testScannerPreviewWheelResizesBox.

### Checks for the three Dylan changes
- Isolated macOS build succeeded. testCockpitScannerDiscoverability, testScannerHeaderContrast and testScannerPreviewWheelResizesBox passed on the final build. testRoundBCatalogClassicNoCrash and testRoundBChangePartFollowsSelection passed in the preceding run.
- Other tests that failed: testV6ModularDocksPresetsAndPersistence (restoring the legacy custom layout), testScannerAutoAddPolish (no scroll colors) and testScannerCleanupAndGestures (dragging the box).
- Screenshots: /workspace/psb72-3dtap/dylan-shots on the box.
- Not installed on Chris's Mac and not built for Dylan's Windows PC.

## [Dylan] Restore the roundb Scanner default and docking (Dec 29, 2026, CT) — not deployed
- Requested by: Dylan.
- src/desktop/mainwindow.cpp, src/desktop/mainwindow.h: Restored the roundb Fast Sort layout, where the Scanner is hidden until opened. Removed the code that forced the Scanner visible, including the one-time migration for older saved layouts and the overrides when restoring automatic, named and imported layouts. Saved layouts and docking now follow the roundb behavior.
- Retained the Scanner toolbar button, the Panels menu, the empty-document hint, the Cam tab contrast fix and the wheel-resizes-box fix.
- tests/tst_inlineadd.cpp: Added testCockpitScannerDockingPersists for the hidden default and for left, right, bottom, bottom-right and floating positions across named layouts, restoring, switching views and reopening the Scanner. Updated the existing Scanner discoverability and default-layout tests.
- Checks: Isolated macOS build succeeded. testCockpitScannerDockingPersists, testCockpitScannerDiscoverability, testDockFullWidthAndFloating, testScannerHeaderContrast and testScannerPreviewWheelResizesBox passed. Not installed on Chris's Mac or built for Dylan's PC.

## [Dylan] Roundd revert dropped; roundc stands (Dec 29, 2026, 8:02 AM CT) — not deployed
- Requested by: Dylan.
- The roundd revert was dropped at Dylan's request (8:02 AM CT), and roundc stands. Dylan found that the dock pin was on, which explained the docking problem.
- src/desktop/mainwindow.cpp, src/desktop/mainwindow.h: Restored roundc's default-visible Scanner and its migrations for older saved layouts.
- tests/tst_inlineadd.cpp: Restored roundc's Scanner tests and kept testCockpitScannerDockingPersists, adjusting its expectations to the default-visible Scanner.
- Checks: All five scanner tests passed in an isolated Linux build on the box.

## [Dylan] Jump to drawer on add (Dec 29, 2026, CT) — not deployed
- Requested by: Dylan.
- src/desktop/view.cpp, src/desktop/view.h, src/desktop/view_p.h, src/desktop/scanflyup.h, src/desktop/sortingcockpit.cpp: In Cockpit, adding a part by camera scan, phone scan, or manual Add switches to the destination drawer, scrolls to the new or merged row, and shows the existing flash or fly-up. All drawers remains on that page and scrolls to the row. Filters or collapsed groups that hide the added row are cleared or expanded. The view does not switch while a cell is being edited or while Change Part or Modify Color targets a row. A short status note says where the part was added.
- src/desktop/mainwindow.cpp: Added the Cockpit Options toggle "Jump to drawer on add", on by default, and applied the same behavior to catalog Add actions.
- tests/tst_inlineadd.cpp: Added testJumpToDrawerOnAdd.
- Checks: Isolated Linux build on the box succeeded. testJumpToDrawerOnAdd and all five scanner tests passed: testCockpitScannerDockingPersists, testCockpitScannerDiscoverability, testDockFullWidthAndFloating, testScannerHeaderContrast and testScannerPreviewWheelResizesBox. Not installed on Chris's Mac or built for Dylan's PC.

## [Dylan] Catalog names on the scan popup (Dec 29, 2026, CT) — not deployed
- Requested by: Dylan.
- src/desktop/sortingcockpit.cpp: The unified scan popup now has a label directly underneath it showing the scanned part's catalog name from the local catalog. Candidates and alternatives show their own names. Labels use fixed-height, wrapped or elided text with full-name tooltips and light and dark contrast colors. The name updates when the scanned part is corrected, and the main label follows the popup and closes with it.
- tests/tst_inlineadd.cpp, src/desktop/sortingcockpit.cpp: Added testScanPopupCatalogNames, covering the scanned item, candidates, alternatives, long names, light and dark mode, moving the popup, correcting the part, and stability during the countdown.
- Checks: Isolated Linux build on the box succeeded. testScanPopupCatalogNames, testJumpToDrawerOnAdd and all five scanner tests passed. testRoundBScannerPopupsThresholdAndFlyUp could not complete on the box because the 3001 3D model was not found. Not installed on Chris's Mac or built for Dylan's PC.

## [Chris] Compact scan popup labels and same-part multiples (Dec 29, 2026, CT) — not deployed
- Requested by: Chris.
- src/desktop/sortingcockpit.cpp: Made the catalog name under the scan popup a 20 px single-line strip with 11 px text. Candidate and alternative names are now 18 px captions. Labels remain readable in light and dark mode and keep the full-name tooltip.
- src/scanner/boxsimilarity.h, src/desktop/sortingcockpit.cpp, src/desktop/sortingcockpit.h: One click with the green box now uses MultiPartSegmenter to count separate parts inside the box only. If all parts match the same part and color above the auto-add threshold, that many are added. Closely matching parts reuse the existing recognition result; different-looking parts are recognized separately. If the parts differ, confidence is low, or recognition times out, only one is added when the whole-box result is confident; otherwise the normal choice popup appears. Both cases show uncertainty and a note such as "2 parts seen, they differ". The old Multi-Part Scan UI remains disabled (MultiPartScanEnabled = false).
- src/desktop/quickaddbar.cpp, src/desktop/quickaddbar.h, src/desktop/view.cpp: Pass the count through the existing add/merge path, including scans deferred by a drawer prompt, as one quantity change that a single Undo removes. The popup and status messages show ×N or the uncertainty note.
- src/desktop/sortingcockpit.cpp: Confident auto-adds, including single parts and multiples, now show the normal Added popup. Choosing a candidate from the choice popup is unchanged and closes the picker.
- tests/tst_inlineadd.cpp, src/desktop/sortingcockpit.cpp: Added tests for identical parts, different parts, a single part and manual picking, Undo, low confidence, and timeout. Updated the catalog-name test to check compact label heights.
- Checks: Isolated Linux build on the box succeeded. All 13 tests passed: the six new multi-part tests, testScanPopupCatalogNames, testJumpToDrawerOnAdd, testCockpitScannerDockingPersists, testCockpitScannerDiscoverability, testDockFullWidthAndFloating, testScannerHeaderContrast and testScannerPreviewWheelResizesBox. Not installed on Chris's Mac or built for Dylan's PC.

## [Chris] Webcam count of identical parts in the green box (Dec 29, 2026, CT) — not deployed
- Requested by: Chris.
- src/scanner/multipartsegmenter.cpp, src/scanner/multipartsegmenter.h: Fixed the green-box count that often saw only one part when two identical parts were inside it. The previous segmentation treated touching or shadow-connected parts as one and missed parts or picked up clutter on busy backgrounds. Green-box mode now compensates for lighting, removes shadows and border clutter, and separates repeated parts only when the split is clearly supported.
- src/scanner/boxsimilarity.h: Isolates each detected part for similarity checks and adds a count guard. Multiple copies are added only when the detected regions have similar area, size and shape (within about 25%) and the boundary does not suggest that one part was split. Otherwise the scan falls back to a single part.
- src/desktop/sortingcockpit.cpp, src/desktop/sortingcockpit.h: beginBoxAnalysis enables green-box mode. Multi-add uses the same threshold as normal auto-add (at or above the threshold). When every detected part is confidently the same part and the photo colors match, it uses the same color fallback as normal auto-add even if the exact catalog shade is uncertain. When several parts are seen but one is added, the status says "N seen, added 1 because …". MultiPartScanEnabled remains false.
- src/desktop/quickaddbar.cpp: Aligns the multi-add threshold and updates the fallback note and its logging.
- src/desktop/scanscores.h: Writes one box_count row per green-box scan to the local scan-score log, with the blob count, split and ignored counts, scores, recognized parts and the decision. No images or secrets are recorded.
- tests/tst_inlineadd.cpp, tests/fixtures/box-scan/, src/desktop/sortingcockpit.cpp: Added 32 realistic image cases using 29 JPEG fixtures, covering plain, wood and busy backgrounds, touching and separate pairs, and single parts in their original colors. Added testBoxMultiCountGuard. Updated testMultiPartScanDock, testScansDuringDrawerPrompt and testReviewR1LateScanKeepsItsDrawer to verify that the disabled legacy Multi-Part Scan feature stays disabled.
- Checks: Isolated Linux build on the box succeeded. 58 of 65 checks passed, including all 32 realistic image cases, the count guard, the six core multi-add tests, testScanPopupCatalogNames, testJumpToDrawerOnAdd and all five scanner tests. Seven tests still failed: testV27ScanToCatalogJumpAndVariantBadge (timed out), testReviewR8MatPhotoIsOnlyScannedOnce, testWebcamChoiceClickAddsChosenCandidate, testScannerCleanupAndGestures, testScannerAutoAddPolish, testRoundBScannerPopupsThresholdAndFlyUp and testRoundAConfidenceClickAndShutter. The actual webcam image from Dylan's PC was not available; only prepared images were tested. This change has not been installed by this work.

## [Dylan] Multi-add for naturally separate parts (Dec 29, 2026, CT) — not deployed
- Requested by: Dylan.
- src/desktop/sortingcockpit.cpp, src/desktop/sortingcockpit.h: Dylan's roundf scan log showed two naturally separate 3069 parts that were rejected because perspective, shadow and rotation changed their size and shape. When split=0 and all blobs are recognized as the same part and color, the shape and size guard no longer blocks the multiple add. Blobs created by splitting touching parts still use the strict guard.
- src/desktop/sortingcockpit.cpp, src/desktop/scanscores.h: Adds multiple copies when the blobs share the same part and color, the whole-box score is at or above the auto-add threshold, and every blob scores at least the higher of threshold minus 15 and 60. The final add uses the whole-box confidence in this case. Previous cases where every blob met the full threshold remain accepted. MultiPartScanEnabled remains false.
- src/desktop/sortingcockpit.cpp: Logs add_N_separate_same_part, add_N_relaxed_confidence and add_N_separate_same_part_relaxed_confidence for the new acceptances, and single_whole_low_confidence when the whole box is below the threshold. Naturally separate blobs of different parts or colors are logged as single_different_parts.
- tests/tst_inlineadd.cpp, src/desktop/sortingcockpit.cpp: Added testBoxMultiRoundFReplay, which replays Dylan's three exact log cases and adds boundary, different-color and split cases. Adjusted the existing low-confidence inputs and messages to the new limits.
- Checks: Isolated Linux build on the box succeeded. All 59 checks passed, with each test function or batch run in a separate process: 12 replay cases, 32 realistic image cases, testBoxMultiCountGuard, testV255CropPhotoToBoundingBox, six core multi-add tests, testScanPopupCatalogNames, testJumpToDrawerOnAdd and all five scanner tests. Not installed on Chris's Mac or built for Dylan's PC.

## Add-part lag fix and multi-add after a pick (Dylan, Dec 29 2026 ~11:45 AM CT)
- Requested by: Dylan.
- src/desktop/sortingcockpit.cpp, src/desktop/quickaddbar.cpp (color sorting path): sorting the popup's known colors re-decoded the part's catalog appearances on every comparison. Now read once per lookup. Add with 300 lots: 6.7–8.3 s before, 0.23–0.32 s after. Timings are written to a local scan-add-perf.log.
- Multi-add rule: when the blobs agree, confidence = max(whole_score, average(blob_scores)), and each blob must be >= max(threshold-15, 60). Picking the same part from the choice popup now adds N. A shared recognized color only resolves an uncertain shade; it never overrides different visible colors. One Undo removes the whole add.
- Tests: replays of Dylan's 11:24 AM log lines (auto-add 2; pick then add 2), red/orange mismatch adds 1, perf under 1 s. 66 checks pass in isolation.

## [Chris] Roundi scan popup and single add sound (Dec 29, 2026, 4:04–4:07 PM CT)
- Requested by: Chris.
- src/desktop/sortingcockpit.cpp, src/desktop/view.cpp, src/desktop/view.h: When the scanned color is uncertain, the popup shows up to six 32 px catalog color swatches, with the camera's best matches first, color names on hover, and a clear selected ring. **More colors…** opens the existing full color popup. The wheel guard and color lock still apply.
- src/desktop/sortingcockpit.cpp: The picture now fills the width of both Added and Not sure cards, with the confidence badge and 3D button as corner overlays. When the color is certain, the empty swatch row is removed and the popup is shorter.
- src/desktop/phoneaddfeedback.h, src/desktop/view.cpp, src/desktop/quickaddbar.cpp, src/desktop/sortingcockpit.cpp: Each desktop scan add plays one sound, including multi-adds and adds after picking. Confident adds play the normal new-part or merged-part sound; adds that need checking play the check sound.
- tests/tst_inlineadd.cpp, src/desktop/sortingcockpit.cpp: Added testRoundIScanPopup and testRoundIWebcamAddSound.

## [Chris] Round j brush color grouping and popup lag (Dec 30, 2026, CT)
- Requested by: Chris.
- src/scanner/boxsimilarity.h: Each blob's color is now sampled from interior pixels, away from the edges. When there are at least 8 samples, the darkest 15% and brightest 15% are dropped so shadow and glare do not rename the color.
- src/desktop/sortingcockpit.cpp, src/desktop/sortingcockpit.h: Green-box blobs group by catalog-color Lab ΔE instead of an exact color-id match plus photo ΔE. The single limit is BoxCatalogColorGroupDeltaE = 12, which groups Dark Bluish Gray with Dark Gray and Light Bluish Gray with Light Gray, and keeps white/black and red/blue apart. Photo ΔE no longer splits blobs whose catalog colors are the same or within 12. When the assigned catalog colors are the same, the blobs still split if both photo samples have chroma C* of at least 15 and their hues differ by 8° or more, so a red brick and an orange brick stay separate. Lightness differences from shadow and glare are ignored. Low-chroma colors keep using the catalog-color ΔE grouping. The beginBoxAnalysis "colors not close" check uses the same rule. A mixed group uses the color of the highest-confidence blob and is marked color-uncertain so the catalog swatches show. The confidence rule, same-part add of N, and one Undo are unchanged. MultiPartScanEnabled stays false.
- src/desktop/sortingcockpit.cpp: The popup card picture is cached by pixmap and size, so layout no longer rebuilds it every time. On the box, 95 popup layouts with a picture took 530 ms before the cache and 7.8 ms after it.
- src/desktop/sortingcockpit.cpp: QImage::flipped is Qt 6.9 and later. The horizontal camera mirror now uses mirrored(true, false), which does the same thing and builds on Qt 6.8.
- src/utility/addperf.h: The add log now includes add_unscoped_ms, the part of add_total that is not inside a timed section, so a slow add shows how much time was unaccounted for.
- tests/tst_inlineadd.cpp, src/desktop/sortingcockpit.cpp: Added testRoundJBrushColorGroup (DBG+DG, LBG+LG, white+black, red+blue, mixed uncertain, same-color drift, and r-different red+orange) and testRoundJPopupPictureCache.

## [Dylan] Round k whole-box fallback for weak blob recognition (Dec 30, 2026, CT)
- Requested by: Dylan.
- src/desktop/sortingcockpit.cpp: Added a whole-box fallback for green-box multi-add. When blob recognition is weak, empty, or leaves the color uncertain, and the whole box is at or above the auto-add threshold, all blobs pass the original BoxSimilarity size, shape and cut guard, and the colors pass the round j color grouping, the scan adds N of the whole-box part and color. The add is marked color-uncertain and logged as add_N_whole_box_fallback. Different shapes or sizes, uncertain cuts, a blob recognized at or above the blob threshold as a different part, color conflicts, a conflicting color lock, and timeouts do not use this fallback. The existing add path keeps one Undo for the whole add. MultiPartScanEnabled stays false.
- src/desktop/sortingcockpit.cpp: Writes one line per blob to scan-empty-blobs.log beside scan-scores.csv when blob recognition is empty, was not started, failed, or timed out. The line records crop width and height, whether padding and upscaling ran, foreground pixels, candidate count and top raw score. No images are recorded.
- src/desktop/sortingcockpit.cpp: Kept the earlier rename of two picture-cache test locals (before to cacheBefore, red to cacheRed) for the Windows build.
- src/desktop/sortingcockpit.h: Stores per-blob crop metadata and the request-failure state for the diagnostic log.
- src/scanner/boxsimilarity.h: Records whether each crop was padded or upscaled and how many foreground pixels it contains. Crop creation itself is unchanged.
- tests/tst_inlineadd.cpp, src/desktop/sortingcockpit.cpp: Added testRoundKBlobFallback for Dylan's 7:44 AM empty-blob pattern, his 6:23 AM uncertain-color pattern, different shapes, and a confident different part. The successful cases check one Undo; the empty case also checks the diagnostic log. Changed n-pair-busy-scaled-bloblow from 1 to 2 after checking that its picture contains two of the same blue 2x4 bricks.
- Checks: Linux tests ran in separate processes. testRoundKBlobFallback (6 passed) and testBoxMultiRealisticImages (34 passed) passed. The other new or related regressions passed, apart from four known failures: testPhoneAddSingleSoundAndStableFocus, testScannerCleanupAndGestures, testScannerAutoAddPolish and testRoundAConfidenceClickAndShutter. testBoxMultiTimeout once missed its popup note while still adding one part; two separate reruns passed.

## [Dylan] Round l persistent scan popup and remembered position (Dec 30, 2026, CT)
- Requested by: Dylan.
- src/desktop/sortingcockpit.cpp: Added a Stay step to the scan popup countdown and made it the default. The countdown only closes the popup; the part is already added when the popup appears, so adding behavior is unchanged. Clicking the countdown now cycles Stay, 1, 1.5, 2 and 3 seconds. Stay is stored under a new setting, Scanner/ScanPopupDurationMs, so users with a previously saved timed duration also get the new default. In Stay mode the popup remains until the next scan replaces it or the user clicks ×. Starting another scan leaves it visible until the result arrives, and the next result reuses the same popup frame. Outside clicks, switching applications and resizing the preview no longer close a Stay popup. The timed choices retain their previous closing behavior.
- src/desktop/sortingcockpit.cpp: After the user drags the scan popup, its position within the application window is saved in settings and reused for later popups and after restarting. The displayed position is clamped to the visible part of the window and screens if the layout changes. Before the user moves it, the previous default placement remains. Auto and the T button keep their existing behavior.
- src/desktop/sortingcockpit.h: Declared the persistent popup test hook.
- tests/tst_inlineadd.cpp, src/desktop/sortingcockpit.cpp: Added testRoundLPersistentScanPopup, covering staying open past 3 seconds, closing with ×, reusing the popup, the countdown cycle, saved position across scans and a settings reload, screen clamping, and resetting to default placement. Updated testScannerPopupDrag for fixed positions. Updated testRoundBScannerPopupsThresholdAndFlyUp to the new countdown cycle: clicking at 3 seconds now goes to Stay, and the next click goes to 1 second.
- Checks: Linux tests ran in separate processes. The new persistent popup test, the popup drag test, the updated round B popup test and the other related regressions passed. Four known failures remained: testPhoneAddSingleSoundAndStableFocus, testScannerCleanupAndGestures, testScannerAutoAddPolish and testRoundAConfidenceClickAndShutter. testBoxMultiTimeout failed intermittently, as it did in round k, with the same missing popup note while still adding one part; another run in the default Stay mode passed.

## [Dylan] Round m brush adds trust the whole box (Dec 30, 2026, CT)
- Requested by: Dylan.
- src/desktop/sortingcockpit.cpp: Green-box brush adds now trust a confident whole-box result. A blob recognized as a different part blocks the multi-add only when that blob's own score is at or above the auto-add threshold. The whole-box fallback now also runs when a weak blob named another part, accepts blobs of any score, including 0, and treats a blob as a confident contradiction only at or above the auto-add threshold. Added boxColorsClearlyDiffer and boxSamplesClearlyDiffer: colors block only when the catalog colors are more than 25 apart in Lab, or both samples have chroma C* of at least 15 and their hues differ by 15 degrees or more. Near shades add N and are marked color-uncertain. Black and white still split, and a confident different part still splits. The box_count log line now ends with guard=shape|color|different_part|ok. Popup note text is unchanged. The lag fix is not part of this change.
- tests/tst_inlineadd.cpp, src/desktop/sortingcockpit.cpp: Added testRoundMWholeBoxTrust with rows [83,61] same part adds 2, [84,58] with a 4519 blob adds 2 flagged, a different part at 0.95 adds 1, black+white adds 1, and Dark Bluish Gray + Dark Gray adds 2 flagged. Each row also checks the logged guard.
- tests/tst_inlineadd.cpp: testBoxMultiRoundFReplay row roundf-3 (whole 72, blobs 85984 and 3069 at 73, threshold 85) still adds 1, but the decision is now single_whole_low_confidence instead of single_different_parts, because the differing blob is below the auto threshold and the whole box is below it too.
- Checks: Linux build succeeded. testRoundMWholeBoxTrust, testRoundLPersistentScanPopup, testRoundKBlobFallback, testRoundJBrushColorGroup, testRoundJPopupPictureCache and all testBoxMulti* tests passed, each in its own process. Not installed on Dylan's PC.

## [Chris] Webcam quit crash, scan timeout and camera frame fixes on top of round m (Dec 30, 2026, CT)
- Requested by: Chris (via Claude).
- src/desktop/sortingcockpit.cpp: Quitting with the webcam on no longer crashes: the camera signals are disconnected before the camera is stopped, and updateWebcamControls does nothing while the inspector is being deleted.
- src/scanner/core.cpp: Recognition requests give up after 20 seconds without any network activity, with a clear message. Before, they had no limit.
- src/desktop/sortingcockpit.cpp: Each camera frame is converted at most once, and only when the preview, the shutter button, auto-snap or a scan needs it. The shutter button now shows the same rotation and mirroring as the preview. The horizontal mirror keeps round j's mirrored(true, false), so it still builds on Qt 6.8.
- src/desktop/sortingcockpit.cpp: Removed a duplicate supportedFeaturesChanged connection.
- src/desktop/sortingcockpit.h, src/desktop/sortingcockpit.cpp: Declared and added the testWebcamTeardown test hook.
- tests/tst_inlineadd.cpp: Added testRecognitionTimeout (uses a local proxy that never answers, so nothing is sent out) and testWebcamTeardownOnQuit.

## Requested by: Dylan — [Dylan] Round n scan popup repainting and performance counters (Dec 30, 2026, CT)
- src/desktop/sortingcockpit.cpp: The scan popup, its catalog-name label and its caption are now separate tool windows owned by the main window, so repainting or dragging them over the parts table no longer repaints the table. Positions are still stored relative to the main window. All three follow the main window when it moves, hide when it is hidden or minimized, and return when it is shown or restored. Test screenshots now draw these separate windows on top of the main window.
- src/utility/addperf.h: The performance window now closes 1200 ms after an add, including in Stay mode. Previously the timer used Qt::UniqueConnection with a free function, which Qt rejects, so release builds kept counting until the next scan. Each add_perf line now includes sync_top, auto_timer, camera_frames, data_changed, viewport_updates, viewport_paints and window_ms.
- src/common/documentmodel.cpp, src/desktop/view.cpp, src/desktop/documentdelegate.cpp, src/desktop/picturewidget.cpp, src/desktop/sortingcockpit.cpp: Added the lightweight counters for those sources. Temporary debug logging was removed.
- tests/tst_inlineadd.cpp, src/desktop/sortingcockpit.cpp: Added testRoundNPaintBudget: 10 brush adds in Stay mode, with the popup dragged once. It checks bounded, non-growing counts, automatic closing of the performance window, table repaints caused by the popup, following the main window, and screenshots. Updated the persistent popup and catalog-name tests for window-relative coordinates.
- Checks: Linux build succeeded. All 20 requested regression test functions and the catalog-name test passed, each in its own process.

## Requested by: Dylan — [Dylan] Round n Windows build fix (Dec 30, 2026, CT)
- src/desktop/sortingcockpit.cpp: Renamed a local variable in the round n test hook that hid an earlier declaration under MSVC.

## Requested by: Chris — [Chris] Round o counting order and shape guard (Dec 30, 2026, CT)
- src/desktop/sortingcockpit.cpp: Cherry-picked round n onto the merged PR #2 (6473e6a7). The scan popup, catalog-name label and caption stay separate tool windows, and the performance window still closes after 1200 ms.
- src/desktop/sortingcockpit.cpp: Brush multi-add no longer depends on blob order. Every blob is compared with one reference part: the whole-box part when the whole box is at or above the auto threshold, otherwise the part named by the most confident blob. A blob that names another part blocks the multi-add only when that blob's own score is at or above the auto threshold. A 90 blob of the right part and a 58 blob of another part now add 2 in either order. If the blobs disagree about the part and the add still goes through, the whole-box part is added and marked uncertain.
- src/desktop/sortingcockpit.cpp: When the whole box is confident and the blobs name different parts below the auto threshold, a shape or size guard now blocks the multi-add (add 1, guard=shape). When that add still goes through because the shape guard allows it, the result is marked uncertain. guard= reports shape when the shape or size guard is what blocked the add.
- tests/tst_inlineadd.cpp, src/desktop/sortingcockpit.cpp: Added testRoundOCountingOrder with both blob orders of 90 and 58, the 80/78 shape case in both orders, the 80/78 case with the shape guard allowed, and the existing round m rows.
- Checks: Linux build succeeded. testRoundOCountingOrder, testRoundNPaintBudget, testRoundMWholeBoxTrust, testRoundLPersistentScanPopup, testRoundKBlobFallback, testRoundJ*, all testBoxMulti* except testBoxMultiTimeout, testScannerPopupDrag, testRecognitionTimeout and testWebcamTeardownOnQuit passed, each in its own process. testBoxMultiTimeout failed with the known missing multi-part note, and it fails the same way on the round n base before these counting changes. Not pushed.

## [Chris] 3D library crash on quit (Dec 30, 2026, CT)
- Requested by: Chris (via Claude).
- src/ldraw/library.cpp: Quitting or reloading the 3D parts library while 3D pictures are waiting no longer crashes. Cancelling a waiting printed part immediately asks for the plain part, which changed the queue while it was being walked. Waiting parts are now taken off the queue one at a time until it is empty. Before, such requests could also be lost, so their pictures never finished loading.
- tests/tst_inlineadd.cpp: Added testPrintedPartsQueuedWhile3DLibraryStops.

## [Chris] Color picker crash after deleting a lot (Dec 30, 2026, CT)
- Requested by: Chris (via Claude).
- src/desktop/view.cpp: The color picker no longer crashes when it refreshes after its lot was deleted, for example when switching Known/All in one picker while the Colors panel still remembers a deleted lot. It now checks that the lot still exists before each use.
- tests/tst_inlineadd.cpp: Added testColorPickerForgetsDeletedLot.

## [Chris] Scan popup fixes (Dec 30, 2026, CT)
- Requested by: Chris (via Claude).
- src/desktop/sortingcockpit.cpp: With the countdown on ∞ (Stay), the scan popup now really stays open. Picking a part in a "Not sure" popup used to close it; the same popup now shows the part that was added. The 1, 1.5, 2 and 3 second settings still close it.
- src/desktop/sortingcockpit.cpp: Added a +1 button on the picture in the added-part popup. It adds one more of that part, and the title shows the total (for example ×2). Ctrl/Cmd+Z undoes one click; right-click on the popup undoes the whole scan, including the extra ones.
- src/desktop/sortingcockpit.cpp: The color swatches now fit the card instead of making the popup wider. They are 22 to 32 px depending on the space, the last ones are left out if needed (never the selected one), and "More colors…" becomes a short "+N" button when there is no room for the text.
- src/desktop/sortingcockpit.cpp: The open scan popup no longer takes the keys 1-9 and Esc from a field with text in it, a cell being edited, a menu or a dialog. Before, typing a quantity while a "Not sure" popup was open could add a part. The keys still work in an empty search field.
- src/desktop/sortingcockpit.cpp: After a scan error, timeout or camera error, a popup that stays open now says "Scan failed" in amber and dims the old picture. Before, the old "Added" title stayed and looked like a new add. After "Not recognized", an added-part popup on ∞ stays open and says "No match" instead of closing.
- src/desktop/sortingcockpit.cpp: The popup no longer gets wider when the Auto button appears after dragging it.
- src/desktop/sortingcockpit.cpp, tests/tst_inlineadd.cpp: Extended testScannerPersistentPopup and testWebcamChoiceClick to cover these.
