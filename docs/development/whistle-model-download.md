# Explicit Whistle model installation (candidate 2.0.8 / Notes 0.1.7)

No publication is authorized by this implementation. Owner must approve the rendered
previews and source before a new standard OTA / Notes package is released.

The cp-notes-only native API exposes check, download, cancel and poll, with no URL
or path arguments. Check performs only SD validation/recovery. Only Download permits
network access and honors the existing HalLuaHttp opt-out without declaring generic
Lua networking or moving Notes' journals to a network save namespace.

The fixed raw asset URL is:
`https://github.com/tobiasweissert/Crosscub/releases/download/crosscub-v2.0.8/whistle_d4.cact`.
It is PENDING publication and actual GitHub redirect/provider qualification. The
current 2.0.7 ZIP is not this endpoint. Never substitute the upstream full model.
Expected 14,515,887 bytes, SHA-256
`e2ccbe2d342a8438ec9a7610809ad095acdbcc359b959202fe18dc4fef66dbb1`.
Keep model licensing/provenance in whistle-offline.md and the existing model ZIP;
owner must retain it when publishing the raw asset. No weights enter Git or flash.

The asynchronous owned worker uses existing HttpDownloader::downloadToFile (4096-byte
buffer, exact upper byte bound, 10-minute absolute cancellation deadline and the
helper's existing 30-second idle / bounded connect-read policy). TLS bundle,
hostname checks, HTTPS-only redirects and origin-bound authentication are unchanged.
No credentials are supplied. Connect/header operations may take up to their existing
60-second bounded timeout to observe cancellation; Lua never blocks on the transfer.

The final model is authenticated before any download: an already valid model is
not replaced. Owned same-volume names are `.download` (staging) and `.previous`
(recovery), appended to `/.crosscub/models/whistle_d4.cact`. Full staged size and
SHA-256 must pass before rename, then final bytes are verified again. FAT rename
is NOT POSIX atomic replacement: retain recovery names across uncertain publication,
restore a valid backup on next explicit check, never remove the only verified copy.
Hardware removal can still make on-card metadata uncertain; keep recovery files and
reinsert/check the card rather than claiming power-loss atomicity.

An independent model-reader/install lease prevents offline capture and installation
from racing. It does not acquire the microphone or power rail. The checked
microphone lease/quarantine is unchanged. In candidate 2.0.12 the 64 KiB speech
worker stack moves to PSRAM; the 12 KiB model-download stack and task TCBs still
use internal RAM. Home, exit, error and shutdown cancel/drain the owned model
worker. Busy work prevents sleep.
No automatic recording follows ready, and no audio upload/cloud fallback is added.

Qualification: test/whistle/run.py registers model_download.py in normal and ASan
modes. The real production model worker, Lua closure API, and production HTTP TU
run with controlled RTOS/HTTP boundaries and real local filesystem SD fixtures;
OpenSSL implements the host SHA, and the real d4 file is required. These are hardware
mocks, NOT physical SD/TLS/device qualification. Notes controller tests use real Lua,
font metrics and actions. model_capture.py reuses the hash-qualified existing host
raster only after comparing production raster/shape bodies and runtime identity;
progress/error screenshots are controlled snapshots, never actual device downloads.
The legacy generic capture builder currently fails on formatted runner.c; no product
logic was changed to accommodate that unrelated harness mismatch.

Physical SD removal/remount, FAT power-loss, free-space reporting, network timing,
heap/stack high-water, panel progress cadence and live endpoint download remain owner
acceptance items. Standard target build and GCC14 API wiring are separate gates.
