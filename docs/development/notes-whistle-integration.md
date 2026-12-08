# Notes / Whistle 2.0.7 integration

Foundation: owner `tobiasweissert/Crosscub` main
`377baf3de9f5935f3bd92aa7a5a2f838e4a7d914` (stable 2.0.6).
The owner selected normal OTA; standard `sticky` now includes explicit offline
speech with optional SD weights. No partition, default launcher, background
recording, credential, provider or download-policy change is included.

## Preservation map

| Existing behavior | Integration |
| --- | --- |
| Notes editable OpenAI live transcription and explicit Save | Retain `dictation_editor.lua`, `LuaNotesDictation.h` and `NotesDictation.h` byte-for-byte; register the original API against a separate `liveDictation_` owner. `NotesDictation.cpp` replaces its private hardware lease with the shared fail-closed lease and seals never-started captures before handback. |
| On-device masked API key settings and confirmations | Retain `key_settings.lua` and `NotesKeyStore.h` byte-for-byte; existing option 9 remains OpenAI key. |
| Existing edit option and UTF-8 cursor/selection | Existing option 8 remains Edit / dictate; preserve paint-only native keyboard bridge and selection methods. Offline dictation is additive option 10. |
| White unified keyboard, password/URL layouts and main's bounded newline correction | Preserve the complete newer keyboard source/header, adding only Sticky text-field swipe navigation. Keep `f483e233` bounded newline access and main's snapshot/selection code. |
| Journals, imports, checklist parsing, compact frontends and graphics | Core/storage/compact/graphics bytes unchanged. New creation reserves only absent slots; no empty/corrupt import or journal is reused. |
| Reading Stats through 2.0.6, Store Update all, Browser and security/analyzer repairs | Fresh-main foundation retained; no changes to those product implementations or SDK gitlink. |
| Other source catalog entries | All 40 non-Notes records and catalog root metadata unchanged; Notes alone advances 0.1.5 → 0.1.6 with exact 34-member package closure. |
| Whistle license/provenance | Preserve Apache-2.0 license/NOTICE, pinned model provenance and model hash; weights are a separate optional SD asset. |

Both online and offline workers acquire one atomic hardware lease before admission.
Offline recording reuses the checked Notes PDM HAL at validated 16 kHz; online
retains the default 24 kHz, GPIO 38/19/20 and 10 ms settling. A failed I2S disable
or delete permanently closes both admission paths until reboot, even after the
worker finishes. Closed former owners cannot lower a successor's microphone rail.
Healthy pre-capture failures release admission; cancellation
and lifecycle close still drain pending workers before storage/sleep teardown.

## Focused qualification

- Whistle engine, worker, actual Lua wrappers, review/new-note persistence and
  error/cancel/overflow cases pass in normal and ASan/UBSan modes, including
  real pinned-model inference on public JFK PCM.
- Both production start wrappers are exercised with controlled owner state:
  active online work rejects offline capture, and active offline work rejects
  online capture. No provider or real microphone is called by these probes.
- Complete native keyboard Activity/render/loop over production renderer/fonts
  passes in portrait and landscape, normal and ASan/UBSan. Controlled HAL input
  traverses full 3072-byte and 97-line UTF-8 drafts without truncation; password,
  RTL and URL controls remain covered. These captures are host previews, not
  physical-device screenshots.
- Released Notes host/controller/settings/journal suite passes normally. Its
  ASan/UBSan editor/key/transport/session/activity checks pass, but the inherited
  15-second maximum-card case times out on this ARM host. The unchanged suite
  completes with a diagnostic 60-second allowance only for that case; retain
  original timeout logs separately and do not label the 15-second run green.
- OTA policy/validator fixture suite passes with pinned Core 6.1.19 and a clean
  environment. A custom `PLATFORMIO_CORE_DIR` makes the synthetic cold-home
  fixture reject correctly; remove it for that isolated fixture, not the build.
- The prior developer build's GCC14 CTAD function-type failure is reproduced
  by the actual Xtensa compiler. The typed `lua_CFunction` registration array
  passes that same C++20 syntax probe. Native result polling uses the existing
  protected-Lua-call pattern so OOM cannot skip its C++ string destructor.

No source changes are made to the original dirty feature/canonical worktrees.
All 1,297 members of the original feature source freeze were verified unchanged
before candidate packaging. Private/task evidence and model bytes stay outside
Git. Target compilation and exact image validation are separate release gates.

## Delivery / limitations

Firmware: `crosscub-v2.0.7` / `crosscub-sticky-v2.0.7.bin`, descriptor `2.0.7`,
board `sticky`, project `Crosscub`. Build only standard Sticky, not the retired
experimental alias. The release must also offer the complete Notes 0.1.6 ZIP
and optional model ZIP; firmware OTA alone does not install/update SD apps.

Physical microphone/acoustics, German quality, SD throughput/cancellation
latency, stack high-water, whole-device heap headroom and sleep/wake remain
unmeasured and must be stated in release notes. Inference can hallucinate:
review text before approval. Existing OpenAI live dictation remains the separate
explicit online/provider path; offline capture never uploads audio.
