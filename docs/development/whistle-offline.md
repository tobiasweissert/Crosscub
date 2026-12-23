# Whistle ESP32 offline Notes variation (experimental)

This is an **opt-in Sticky firmware build**, not a stock-release change or an
SD-only executable plugin. It uses the independent C99 Whistle ESP32 engine,
not the official Cactus runtime. Standard `sticky` remains the default and
returns an unavailable result for dictation. No cloud/network fallback exists.
Nothing here authorizes flashing, publication, partition changes, or erasing
owner data. Back up the SD card and retain the current working firmware.

## Build and model preparation

Use the current pinned setup from [getting-started](getting-started.md):
pioarduino Core **6.1.19**, platform **55.03.311**, FreeInk SDK
`634a3f8c067a3714a6a7c622015138af096ab5d2`. Then:

```sh
pio run -e sticky                 # standard regression build
pio run -e sticky-whistle         # opt-in variation, existing partition table
python -m pip install numpy       # in a separate model-preparation venv
python scripts/prepare_whistle.py /path/to/local-staging
```

The variation uses visible version `2.0.0-whistle-sticky` and a distinct local
alias `.pio/build/sticky-whistle/crosscub-sticky-whistle-experimental.bin`.
It refuses standard release/RC environment overrides and does not emit the
standard `crosscub-sticky.bin` alias. The board tag remains Sticky so recovery
validation is not weakened. This is an application/OTA-slot image, not a factory
or repartitioning image; there is no flashing or publication command here.

The preparation command downloads the exact pinned original quantized model,
checks its SHA256, strips only unneeded ladder layers using the pinned upstream
script, and checks the output size and SHA256. It refuses to replace a different
existing output. `--source /path/to/whistle.cact` avoids another download and
still enforces the original hash. This is model preparation, **not flashing**.

Copy the verified `whistle_d4.cact` to SD:

```
/.crosscub/models/whistle_d4.cact
```

The output must be **14,515,887 bytes**, SHA256:

```
e2ccbe2d342a8438ec9a7610809ad095acdbcc359b959202fe18dc4fef66dbb1
```

Install/update the existing `cp-notes` app with the complete catalog file list,
including `dictation.lua`. Preserve its journals and `note1.md`–`note8.md`; do
not delete or replace the application folder wholesale. Notes version **0.1.6**
retains `min_api: 2` and its normal editing/import/toggle/save paths on standard
firmware. Compact/non-Sticky Notes frontends are unchanged.

## Use

Open a note → OPTIONS → Offline dictation → English or Deutsch. During model
checking the microphone is off. Once **Listening** appears, speak for up to
**4 seconds**; STOP ends capture early. Transcription runs on a native worker.
Review the complete paged transcript, then explicitly **APPEND**, or DISCARD /
Back to leave the existing note unchanged. Nothing silently overwrites a note.
The combined document is rejected above **3072 bytes or 97 lines**, including
the inserted separator. Appending uses the existing journal/save path; exit or
Save and close persists it, subject to the existing write/readback checks.

A missing/corrupt/wrong model, failed microphone, insufficient PSRAM, empty or
unclear speech, cancelled job, or deadline produces no appended text. Standard
firmware or an older firmware without these APIs leaves normal Notes available.
The model can hallucinate and mispunctuate: review every result. This update
also provides NEW NOTE → native KEYBOARD or OFFLINE DICTATION, followed by
review and SAVE NEW NOTE / DISCARD. Only truly absent cards among the eight
fixed slots are reused; existing empty/corrupt imports and journals are reserved.
Keyboard works without Whistle on this updated standard Sticky firmware.
Long native drafts keep the cursor inside a bounded text area above the keys.
Tap visible text to place the cursor; swipe within the text area Down/Up to
reach the previous/next wrapped row, or Left/Right for one Unicode character.
This also works across explicit newlines in the one-row landscape viewport.
These gestures do not save or shorten the draft; OK still returns it for review.
Phone sync and sleep-note integration remain unavailable.

## Storage and memory design

Sticky **N16R8 means 16 MB flash + 8 MB PSRAM**, not 16 MB RAM. The upstream demo
uses almost all flash for the model and leaves no room for Crosscub's normal
A/B OTA slots. **Its partition table and flash commands must not be used.**
This variation leaves `partitions.csv`, reader functionality, owner files and
OTA/recovery layout unchanged.

Weights are genuinely **read from SD**, not pretended to be memory mapped.
The fixed supported model is checked with SHA256 before capture. The native C
adapter independently rechecks the full-model CRC32 before parsing, rejecting
ordinary read corruption between phases. Non-quantized tensors and the tied
output head remain resident (~3.1 MB); synchronous quantized matrix operations
share a **174,080-byte cache**. Large engram tables are fetched as individual
packed rows plus the matching group norms. No 14.5 MB model allocation occurs.
No demo colour-command parser, LED keyword list, command acceptance callback,
or acceptance-triggered language retry is used. Only en/de selection is exposed.

Engine buffers are tracked and capped at **6,000,000 bytes**, with a separate
fixed-size control context; all of these allocations use PSRAM on ESP32. Failed
allocation unwinds the C-only computation and frees every tracked buffer. The
caller additionally reserves up to 256 KB
PCM-as-float memory, a 64 KB internal-RAM worker stack, and the firmware's existing allocations.
The larger stack accommodates nested Xtensa engine frames that exceed 24 KB;
actual device stack high-water and internal heap headroom still need qualification.
This is not a guarantee of free PSRAM on a running device; allocation failure is
visible and non-destructive. Quantized computation is serial; native task yields
keep normal UI scheduling alive. The 120-second whole-operation deadline and
cancellation checks occur at SD chunks/tensor accesses/allocations. A running
kernel or HAL read must return to reach a check; physical worst-case latency is
not qualified. The SD driver retains its own hardware timeout behavior.

The worker owns microphone `begin(16000)`, bounded mono int16 reads and `end()`;
it reuses the pinned FreeInk microphone HAL without pin/calibration changes.
Capture ends independently of Lua updates, including while a child UI covers
Notes. Back/DISCARD, Home, activity exit/destruction and prepare-for-sleep cancel
and drain owned work before releasing storage. Active work prevents auto sleep;
explicit sleep drains it. No audio is written to SD or uploaded. The model file
is read-only. Existing SD removal/read failure never substitutes a transcript.

## Native Lua API

These additive methods are registered on `smudge` and its existing `ink` alias.
They are currently admitted only for app id `cp-notes`:

- `dictation_start('en'|'de')` → `true`, or `nil, reason`. Schedules work; never
  captures or runs inference on the Lua thread. One job per runner.
- `dictation_stop()` → ends recording; does not approve/append a result.
- `dictation_poll()` → `state, text, error`. States: unavailable, idle, loading,
  recording, transcribing, ready, error, cancelling, cancelled. Text is returned
  only for completed non-cancelled work; Lua must separately approve it.
- `dictation_cancel()` → synchronously invalidates publication; the owned worker
  cooperatively releases the microphone/file/memory. New admission waits until
  the previous worker is drained. Cancelling never deletes a note.

## Verification boundary

`python3 test/whistle/run.py` runs actual production engine error boundaries,
actual production Dictation worker lifecycle with controlled hardware/SHA/
inference fixtures, and the production Notes Lua module/menu callbacks under
its int32/float32 VM. The lifecycle fixture is **not speech-recognition proof**.
The same runner is registered as `WhistleOfflineNotes` in routine CTest and
accepts `--sanitize`. Optional `--model MODEL --clip PCM` adds genuine inference
and mid-inference cancellation, using a public 16kHz mono signed16 little-endian
fixture. CMake equivalents: `WHISTLE_TEST_MODEL` and `WHISTLE_TEST_CLIP`.

The public fixture used locally is the first 4 seconds of whisper.cpp's JFK
sample (public speech, not private microphone audio). The SD-backed engine gave
exactly the same transcript as the pinned upstream memory-resident engine:
`"And so, my fellow Americans!" "Ask!` — including the model's extra quotation
marks/punctuation. Actual measured host engine peak was **5,078,349 bytes**,
with **59,568,604 bytes read** for that clip. Device admission additionally
streams one complete model for its SHA256 check. These numbers are host measurements,
not physical Sticky speed, total firmware heap usage or WER. This amount of SD
traffic can be slow; the upstream 6.3-second flash-mapped demo benchmark does
**not** apply to this variation. German quality, microphone acoustics, physical
SD throughput, task stack high-water mark, display responsiveness, cancellation
latency, sleep/wake and full-device memory headroom require hardware acceptance.

See task evidence for exact build/test outputs. Do not call a host pass an
installed-device or physical microphone pass, or publish this experimental
variation as the standard firmware.

## Provenance and licensing

- Engine/tools: [andrisgauracs/whistle-esp32](https://github.com/andrisgauracs/whistle-esp32)
  at `383e0088d7140a89a9111aa985671190a9048aa3`, Apache-2.0.
  Retained license: `lib/Whistle/LICENSE`; local changes: `lib/Whistle/NOTICE`.
- Model: [Cactus-Compute/whistle](https://huggingface.co/Cactus-Compute/whistle)
  at `88cb00eeb8928ddbcd410b491584f938ba030b07`, Apache-2.0. Original SHA256:
  `b6e02f048568ac5d01a2042556c658061e699acbc0aa2a1439f52f3d461dffeb`.
  The script preserves original shipped quantization, not a larger re-export.
- Public speech fixture: whisper.cpp `samples/jfk.wav`, repository revision
  `45acbbae461c975622bdb6093176b6ddabd1b9ff`. Original WAV SHA256:
  `59dfb9a4acb36fe2a2affc14bacbee2920ff435cb13cc314a08c13f66ba7860e`.
  First-4-second raw PCM SHA256:
  `c938465227d05ea0d579939a96f0f65e65c345213bcef25e8b2ef1e0f5be3cbd`.