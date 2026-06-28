# Fix Keymap Missing Keys

## Goal

Fix SmartKB base keymap mismatches reported from Keyboard Test Utility so physical keys emit the expected HID keys.

## What I Already Know

* User tested with Keyboard Test Utility and reported keymap problems.
* Top function row appears shifted: F area starts at F2 through F12 and the far-right key is empty.
* Missing or wrong keys reported: Right Shift, Space, Up arrow, Right Win.
* User initially thought there was one extra physical key for screenshot / Print Screen, then confirmed there is no extra physical key.
* Existing keymap lives in `main/app/keymap.h` for a 6 x 17 matrix.
* Existing HID report path uses `keymap_get(row, col)` in `main/app/hid_app.c`.
* Keyboard spec requires keymap edits to keep Fn local behavior non-blocking and `KC_FN` not emitted as a host key.

## Assumptions

* A Print Screen mapping on an unpopulated matrix position is harmless because no physical switch triggers it.
* This task only changes base keymap/key names and does not change scan logic.
* User will compile and validate on hardware.

## Requirements

* F-row physical keys must emit F1 through F12 in the expected order, with no dead final F key.
* Right Shift must emit Right Shift modifier.
* Space must emit Space.
* Up arrow must emit Up.
* Right Win must emit Right GUI modifier.
* No extra physical key is required; any untriggered Print Screen placeholder must not affect normal keys.
* Do not change unrelated Fn actions or translation behavior.

## Acceptance Criteria

* [ ] Keyboard Test Utility shows F1-F12 correctly when pressing top function keys.
* [ ] Keyboard Test Utility responds to Right Shift.
* [ ] Keyboard Test Utility responds to Space.
* [ ] Keyboard Test Utility responds to Up arrow.
* [ ] Keyboard Test Utility responds to Right Win.
* [x] User confirmed all intended keys light in Keyboard Test Utility and no extra key is needed.
* [ ] `git diff --check` passes.

## Out of Scope

* MPU6050 / pose driver fixes.
* HID descriptor changes.
* PC App or WebUI changes.
* Full keyboard layout redesign beyond reported missing/misplaced keys.

## Technical Notes

* Relevant files: `main/app/keymap.h`, possibly `main/app/fn_actions.c` only if Fn coordinate conflicts appear.
* Relevant spec: `.trellis/spec/firmware/keyboard-conventions.md`.
