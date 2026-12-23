# Notes: stock v1.6.5.3 local port

## New notes (0.1.6, Sticky)

Library → NEW NOTE → KEYBOARD or OFFLINE DICTATION → explicit review → SAVE NEW
NOTE / DISCARD. Keyboard uses the firmware's native text-entry modal, not a Lua
keyboard. It works in standard Sticky and Whistle builds containing that API;
older hosts report unavailable. Dictation additionally requires Whistle + its
verified SD model. Speech uses the same English/German four-second capture.

Creation reserves the first truly absent card out of eight: an existing import
(even empty/invalid) or either journal (even corrupt) prevents reuse. A full
library reports full and writes nothing. Cancel before Save leaves no entry or
journal. Empty/whitespace, NUL, >3072-byte or >97-line drafts are refused. The
existing two-slot checked journal is used on explicit Save; failure stays in
review for retry. After an uncertain SD write, keep the app open and retry rather
than assuming no bytes reached storage. No arbitrary-library migration, deletion,
renaming, phone sync or sleep-note integration is introduced.

New coverage: `test/whistle/run.py` (also `--sanitize`) includes native mailbox /
binding / modal tests, actual Notes → native request/complete/poll → review →
journal → reload, and creation/cancel/full/overflow/failure/import-preservation
flows. `test/whistle/capture.py` executes actual Notes callbacks, bundled fonts,
and production raster methods in portrait/landscape; transcript/input/storage
are labeled fixtures, not physical microphone results. Native keyboard-widget
captures use the real FreeInkUI widget and production GfxRenderer/fonts; they
are a headless component preview, not a full SDL/modal or device capture.
Firmware compilation and physical device qualification remain separate gates.

## Optional offline dictation (introduced in 0.1.5)

On Sticky, OPTIONS → Offline dictation offers English/German recording through
the native asynchronous Whistle firmware variation. Standard/older firmware
keeps all existing note functions and reports dictation unavailable. The separate
14.5 MB SD model and an opt-in firmware update are required; app files alone do
not add a speech engine. Record up to four seconds, STOP, review every paged
transcript, then APPEND or DISCARD. Only explicit APPEND changes the existing
card, retaining its prior text and rejecting combined overflow above 3072 bytes /
97 lines. The existing save/journal path is unchanged. No audio upload or cloud
fallback exists. Compact/non-Sticky frontends remain unchanged. See
`docs/development/whistle-offline.md` in the firmware source for preparation,
provenance, native API, safety bounds and verification limits. Speech quality,
physical microphone/SD speed and full-device memory headroom are not established
by portable tests. Historical stock-port validation below is not new hardware
acceptance for this variation.


Status: installable local implementation, **not a claim of full CrossPlay feature parity**.

Target firmware source: `bae8322b7933fc46007682d2b2d13db7c157f729`.
Original rules: `CrossPlay/src/apps_local/notes/NotesCore.h and NotesCore.cpp`. Original code is MIT; notices are included.

Supported: Read local text cards; strict Markdown checkbox recognition; one-byte toggle; remove checked lines; list/page conversion; card selection, vertical paging and horizontal text scrolling; checked app-local save/resume.

Gaps and changes: Stock has no phone-transfer server or sleep-screen note hook. This port has eight fixed imports (note1.md through note8.md), max 3072 bytes and 97 lines per card, not the original arbitrary library. Original blank/empty-marker row filtering is not reproduced. A terminal CR is preserved intentionally where original conversion removes it. UTF-8 bytes are preserved and display slices avoid splitting code points; stock font glyph coverage still applies. On updated Sticky firmware, New note uses the native keyboard; compact and older hosts retain the import-only frontend.

Controls: Choose a card; Up/Down chooses a row; Confirm toggles a checkbox. Left/Right scrolls long text. Back opens the card menu. Bulk clear and re-import require confirmation. A labeled Menu touch target is near the top right in both orientations. Physical Back also opens the menu. Page buttons are mapped to Up/Down where the firmware sends those names.

Persistence: fixed app-relative two-slot text journals with sequence number, bounded read, checksum, semantic validation and write/readback check. Saves occur on menu/exit paths, including stock activity exit before deep sleep. No claim of surviving power removal before a save. A failed save is shown; menu exit stays available for retry. Corrupted newest saves fall back to the older valid slot. Original apps, books and imports are never written. Journal files are not part of the package.

Validation: vendored **stock Lua 5.4 with int32/float32**, all 71 stock API keys represented, real compilation and logic under a hard 76,800-byte Lua allocation cap, plus 2 MiB runs; native adapter input/draw-call/file tests in 480x800 and 800x480; repeated VM launch/close checks. Drawing is instrumented, **not the production renderer**. Neither a physical Sticky test nor a simulator/HAL run was possible here: PlatformIO is absent and the pinned SDK submodule is uninitialized. Lua allocation peaks exclude native renderer/HAL/system memory.

Install: extract the per-app ZIP into SD `/.crosssmudge/applications/`, producing `cp-notes/manifest.json` and `main.lua`, or upload that individual ZIP in stock Web Transfer /applications. If that app ID already exists, stop and back it up; do not overwrite its journals. Do not upload the combined collection ZIP to the one-app web uploader.

Hardware check: on the Sticky running the delivered v1.6.5.3 firmware, launch CP Notes; test both touch and buttons, Menu/Cancel/New as applicable, rotate using firmware settings and relaunch, save/exit/reopen, then sleep/wake and reopen. Expect the same saved state, no Application Error, and no changes to other app saves. No EPUB cache reset is required. Physical e-ink redraw latency, long AI turns and heap/PSRAM availability still need observation.

## Original-screen presentation on PSRAM hosts

At 512 KiB or more, the frontend ports the original Jersey masks, black header, paged deck with square text/list badges, true completion bars, progress strip, 40px outlined/filled checkbox marks, strikes, variable-height wrapped rows, menu sheet, confirmation and footer buttons. Original core/storage modules are unchanged. ASCII uses the original masks; imported Unicode falls back to host text so stored text and code points remain intact. Compact hosts retain the prior controller.

Differences: eight fixed note cards, original blank-row filtering and phone/sleep integration remain the limitations above. No inert ADD/rename/phone/sleep controls are drawn: OPTIONS, NEW NOTE / IMPORT HELP and the existing import/conversion actions occupy the applicable footer/sheet controls. Library names remain Note 1–8 because the current core has no editable title metadata. A selected row has a narrow focus bar for physical buttons. Very long paragraphs continue over pages; swipes/Page buttons turn them, while Up/Down select logical rows and Left/Right retain horizontal scrolling. Glyph rounding and host Unicode metrics can change wrapping compared with FreeInkUI. This does not establish pixel-identical firmware rendering.

Run `python3 test/utility_ui/run.py` for import/toggle/confirmation/read-only-source/full-capacity checks under both memory limits and `python3 test/utility_ui/capture.py` for native bitmap previews. Provenance is in `art/sources.json`, with the original OFL notice. On hardware, import UTF-8 and long cards, page via touch/buttons, tick/clear/cancel/re-import, convert both ways, then exit/reopen and verify the original `.md` file remains unchanged.