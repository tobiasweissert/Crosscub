# Notes touch editor (firmware 2.0.8 / Notes 0.1.7 candidate)

## User-visible changes

- New note → Keyboard and existing note → Options → Edit / dictate share the same editor.
- A roomy portrait text viewport, logical LF line / Unicode-codepoint column status, and always-visible Left / Up / Down / Right / Select / Move controls replace the paged cursor toolbar on updated Sticky firmware.
- Undo / Redo retain at most 16 meaningful draft snapshots, including cursor and selection. New edits invalidate Redo. Restoring history cancels the live transcript owner so late provider output cannot overwrite the restoration. History never writes a journal.
- Enter inserts a newline; Save remains explicit. Saved is based on persisted content, not a decorative label. Save callbacks retain the existing journal write + exact readback requirement. Back stops a live session first; an unsaved draft then needs an explicit second Back to discard. A new draft does not reserve a journal until Save, rechecks vacancy before its first attempt, and survives a torn-save retry.
- Dictate / Stop, OpenAI key settings, offline dictation and model setup remain reachable. Existing-note and options-menu layouts reserve the refusal-notice band instead of drawing it across active rows; the same generic admission failure can still occur. This change makes no claim to repair device memory/admission failures before a speech worker accepts a job.

## Native boundary

`smudge.keyboard_snapshot` accepts an optional fourteenth boolean argument for the Notes editor profile. It defaults off; masked calls cannot enable it. The snapshot returns `field_bottom` and `keyboard_top` from the native owner. Notes reserves status/navigation outside that field, uses the same native font / wrap / cursor-follow viewport for drawing and hit testing, and owns its own visible Back target. Other keyboard callers keep their geometry and native header hit behavior. Older firmware without the metadata falls back to the original 144px Notes toolbar reservation rather than crashing or drawing over text.

The Notes profile keeps native key hit targets at least 44px high in both orientations. Landscape deliberately shows one cursor-follow text row to keep all five keyboard rows and navigation usable without clipping. Text storage is still the bounded plain-string / Markdown-checklist model: no rich-text schema or reference-image content is embedded in the app.

Mixed-direction caret, touch, vertical movement and selection use glyph origins from the existing bidi/shaping pipeline. The optional origin output preserves the default renderer's visual bytes, including existing Hebrew and Arabic transformations. Collapsed/zero-width glyphs necessarily share visual boundaries. Origin scratch stays in the existing bounded shared workspace, not the speech worker stack.

## Qualification and previews

Routine `test/notes_realtime/run.py` executes `test/lua_text_entry/keyboard_activity.py --notes-editor` in normal and sanitizer modes. This compiles production Activity render/hit methods, the real Lua binding, production GfxRenderer / fonts / FreeInkUI and the actual Notes draw/touch/action handlers. HAL, scheduler, settings and filesystem/provider inputs are controlled host fixtures, **not physical-device evidence**. `test/notes_realtime/editor_scene.lua` covers both entrypoints, a real text tap followed by a real keyboard-key insertion, LF/UTF-8/wrapped/scrolled drafts, selection replacement/history, discard confirmation, torn saves and older-firmware fallback. MiniBidi's existing routine GTest target includes optional-origin stream-preservation and mixed-run regressions.

Durable local evidence is under `host-data/notes-editor-redesign` outside Git. Final captures are portrait editing, landscape editing and portrait selection, generated from production rendering rather than an HTML/mock drawing or copied reference pixels. Receipts bind source/font inputs and generated adapters. The target GCC14 C++20 syntax probe covers production Activity + Lua keyboard binding with labelled host HAL/renderer declarations; the standard pinned Sticky firmware build is a separate gate.

The original Notes capacity gate keeps its 15-second deadline. ARM ASan capacity60 diagnostics are separately labelled and never turn an original timeout into a pass. The routine now retains an unrelated shared Activity failure while continuing the Notes-specific Lua contracts, then still fails at the end. Original and interrupted logs remain preserved; the shared Activity's wall-clock `maximum < 50` assertion has also been observed to fail on this host and is not reported as fixed.

## Publication boundary

This source is local-only. The parent owns the final standard Sticky build result / strict OTA-image validation, finished screenshots in the originating thread, main integration, stable OTA/tag, actual Notes Store package, pinned raw model asset + licenses and anonymous readback. The owner has authorized completion notification followed by release; do not ask for another preview approval. Do not publish from a child or mistake candidate versions, host fixtures or an old 90453c4e firmware image for the newly built redesign.
