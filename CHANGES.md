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
