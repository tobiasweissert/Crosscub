# Approved app reconciliation candidate

## Authorized 2.0.10 release preparation

The owner authorized end-to-end release of the inspected combined candidate
`2678de8f90da5cc80cb2eb929116d6fd08944ff9`. Fresh admission confirmed owner main
and latest stable still at `93569aa1` / 2.0.9, and Store still at `3212c6c8`.
Only the two production INI version fields advance to 2.0.10; no pipeline changes.
Local release gates passed: 27 OTA tooling tests with pinned Core 6.1.19,
two existing artifact/release tests, nine docs policy tests, focused Store Wi-Fi,
release shell syntax and actionlint 1.7.7. Hosted standard Sticky compilation,
publication and anonymous public image/manifest verification are required before
calling this release published. Final receipts are retained in the task evidence
root, separately from this pre-publication source commit.

## Composition and delivery

Base: owner `main` / stable `crosscub-v2.0.9`,
`93569aa153147b06018c7813baf62c736fc14a5b`.
The automatic Store Wi-Fi entry fix is cherry-picked from
`c025c91e282dac90f599315241702564a3c69a93` (candidate commit `00b8164d`).
No firmware version, main, remote ref, tag or release is changed by this work.

The dirty canonical checkout was checkpointed before reconciliation. Its old
HEAD-to-dirty delta was inspected, not its misleading old-tree-to-current-main
diff. Newer Notes 0.1.8, dictation/download, native keyboard snapshot/selection,
reader statistics, Update all apps, Wi-Fi ownership and the SDK pin are retained.
Old duplicate keyboard appearance/keycap/mailbox prototypes are not overlaid on
the newer native implementation. Browser/Flashcards/Habits/Pomodoro retain the
already released native snapshot implementation; Weather retains its released
native modal editor. This is not a regression to the old Lua-only keyboards.

The live Store already delivers every listed feature. Its verified branch is
`integration/sticky-test-all`, SHA
`3212c6c8e73553e3c5e0c1cd36f85c66793d924a`. All 14 selected catalog records and
all their package members match that ref byte-for-byte. Thirty-one ordinary raw
manifest/main/font URLs also matched the candidate. Consequently **do not bump
these app versions or republish unchanged packages** merely because the main
source tree lagged the distribution branch.

| App ID | Candidate/live version | Delivered behavior |
| --- | --- | --- |
| browser | 0.3.6 | Native keyboard snapshot; existing Browser code retained |
| flashcards | 0.1.3 | Native keyboard snapshot |
| habits | 0.1.3 | Native keyboard snapshot |
| pomodoro | 0.1.2 | Native keyboard snapshot |
| weather | 0.1.3 | Forecast layout/icons/large numeric assets; native entry |
| watertracker | 1.0.4 | Glass progress, quick add, persistent undo |
| cp-calculator | 0.1.5 | Shared native key family, original/compact paths |
| sudoku | 1.1.2 | Shared native digit-pad family |
| wordle | 1.2.2 | Shared native keys; feedback/disabled semantics retained |
| solitaire | 1.1.2 | Complete action labels |
| cp-seasalt | 0.1.5 | Complete action labels |
| cp-yahtzee | 0.1.5 | Complete joker prompts |
| snake | 0.1.2 | Complete existing live app/fonts/icon and callback tests |
| stacked-clock | 0.1.0 | Complete existing live Clock/fonts/icon and lifecycle tests |

The source catalog now has 43 entries. Every unrelated source catalog record,
including Notes 0.1.8, is unchanged. Do not copy this source catalog wholesale to
the distribution branch: unrelated live versions legitimately differ.

## Firmware/API vs SD vs Store

Stable 2.0.9 is the exact base SHA, and already supplies the native text-entry,
keyboard paint/snapshot, reader keypad and Lua bitmap/runtime APIs these packages
need. This candidate adds the Store offline-entry fix and simulator maintenance,
not a new app ABI. No model is required by these 14 apps. Notes' independent
optional speech model provisioning is unchanged.

First use from an unchanged writable SD card: open Apps → App Store; the new
firmware connects on entry if offline. Install missing apps or use Update all apps
for installed differing versions. Package members include every referenced Lua
module, font, icon and required license. Weather requires network access to fetch
forecasts; host tests use synthetic CSV and do not verify its provider/TLS.
Clock requires a valid device clock. Preserve existing app save namespaces.

The package check creates 14 versioned SD overlay ZIPs, reads each back, checks
imports/icons/manifests/version identity, and rejects omitted-entry and stale-version
negative controls. It inventories source-only Markdown separately. The unused
Weather `keyboard.lua` present in distribution source but absent from its actual
package was deliberately not imported. The supported Store route remains primary;
manual extraction is copy-only overlay into `.crosssmudge/applications/`, never
format/delete the card or application directories. The existing in-place installer
is not transactional: a failed or cancelled executable replacement needs retry.

## Measured verification

Evidence root in this task: `/home/hermes/github/crosscub-finish-evidence`.

- Weather: four production-renderer/font and int32/float32 VM runs, portrait and
  landscape at 225280/2097152 bytes; all passed. Tight-cap peaks 223966/224605;
  larger-cap peaks 234324/234963. All VM allocations released.
- Water: four behavior runs passed; peak 213706 bytes, zero retained VM allocations.
  These use explicit text-metric adapters. Separate synthetic-data previews use
  the complete production renderer and shipped fonts.
- Snake: 16/16 runs passed, including exact production onTap/onTouch/onSwipe and
  touch dispatch, both orientations/budgets. Repeated against extracted versioned
  ZIP bytes: 16/16 passed. Peak 215464 bytes; zero retained VM allocations.
- Clock: extracted overlay, fonts/provenance, minute/midnight/clock correction,
  cleanup and corruption checks; four runs passed. Peaks 177055/144789 bytes.
- Action labels: six packed-font production-method runs passed (three apps ×
  two orientations), complete labels and inset bounds.
- Native text-entry: existing mailbox/binding/modal/Notes flow passed normally
  and under ASan/UBSan. An initial 240-second sanitizer command timed out;
  unchanged source passed with a 600-second allowance.
- Native Notes keyboard: complete production Activity render/loop and real
  fonts passed both orientations, including UTF-8/RTL/caret/history/journals.
- Store: normal, ASan/UBSan and owner/PSRAM variants each reported zero failures;
  automatic Wi-Fi focused production regression also passed.
- Docs policy: nine tests passed. Package closure: 14/14 packages passed.
- Simulator overlay applied to the exact pinned dependency and replayed
  idempotently; guarded OpenSSL entropy self-check and shell syntax passed.
- Default raster builder and optional complete-renderer/network-library branches
  built from current source. No cached old firmware objects were substituted.
- The complete staged whitespace check reports only frozen license whitespace
  (`OFL-Inter.txt` in Snake/Clock and Weather's OFL notice) and required blank
  context lines in `simulator.patch`. These bytes are intentionally preserved;
  this is not a claim of an entirely clean `git diff --check`.

Retained initial failures were harness boundaries, not hidden product fixes:
Snake touch fixtures rejected the plain raster runner, then passed the correct
production-callback runner. The initial package audit caught unused Weather
`keyboard.lua`, which was excluded. An incorrect Store test filename failed
before the actual `run_tests.sh` passed. The first simulator random invocation
omitted its mandatory SIMULATOR define and existing OpenSSL headers; the correctly
configured self-check passed. Do not report these original attempts as green.

## Visual and release boundary

Inspected current production-method previews: Weather overview/details and large
numeric/icons, Water portrait/landscape, Snake ready screen and Clock stacked
numerals. They showed complete labels and no clipping/overlap in these fixtures.
The contact sheet is `previews/contact.png` under the evidence root. These are
host previews with synthetic data, not physical screenshots or a complete latest
SDL firmware execution. Button label captures are independently bounds-tested.

The simulator support has not had a complete latest-source SDL build. The old
machine-specific service-manager build helper was replaced by a foreground,
checkout-relative helper; compatibility changes never affect the target profile.
The full legacy visual-reference parity suite and unavailable cache-dependent
keyboard routine were not claimed. Firmware target compilation, OTA image
validation, release version selection and device/physical acceptance remain with
the parent release coordinator. Use only the standard pinned Sticky workflow.

Before publication, refresh owner main and Store refs, integrate this candidate
without overwriting concurrent approved work, choose one coordinated numeric
firmware version, run the standard Sticky build and release qualification, then
publish/read back the exact owner OTA artifact. Store publication is a verified
no-op unless the distribution branch changed or further app behavior changes.
