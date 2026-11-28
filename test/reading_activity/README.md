# Reading activity period statistics

Routine entrypoint (runs heatmap and period suites, each normal and ASan/UBSan):

```sh
export PATH=/root/github/host-data/crosscub-arm64-tools/bin:$PATH
export TMPDIR="$PWD/evidence"
export READING_HEATMAP_ARDUINOJSON=/root/github/Crosscub/.pio/libdeps/sticky-simulator/ArduinoJson/src
export ASAN_OPTIONS=detect_leaks=0
python3 test/crosscub/run_all.py --heatmap-only --output "$PWD/evidence/focused"
```

Use existing dependencies only. The explicit compiler wrapper supplies the already
installed ARM64 libc sysroot; system g++ alone lacks libc development headers on
this host. `detect_leaks=0` disables LeakSanitizer's slow process-attach phase, not
ASan or UBSan. New tests also register in `test/crosscub/CMakeLists.txt`.

## Data contract

- Exactly the last **two** existing, distinct recent paths are shown, in store order.
- A card shows accumulated reading **hours**, and **elapsed civil-calendar days**
  between its persisted/manual start and today. Same day is zero days. Completion
  does not stop this calendar interval. Missing/future start or unavailable RTC
  shows `-- days`, never hours divided by 24. Active preview values replace disk
  values, including resets. Date-editor save/cancel refreshes the snapshot.
- Books year/month count **completed** per-book records by valid finished date,
  excluding future dates. Read-only enumeration covers EPUB/Markdown and XTC cache
  directories, not only Recents, and stops after 4096 directory entries. The active
  completion preview replaces its matching disk record (or is included once if not
  yet persisted). Missing/deleted/corrupt/undated caches are not reconstructed.
- Pages year/month count **accepted forward page turns**, dated at the turn using
  the existing local clock/timezone helper. Backward turns, insufficient dwell and
  unavailable/invalid clocks do not create dated pages; existing lifetime and
  active-session policies remain unchanged. TXT has no stats producer.
- Global format **v4, 1627 bytes**, preserves the 159-byte v3 prefix and appends a
  uint32 LE anchor-day-plus-one and 366 uint32 LE daily page counts (newest first).
  Memory/disk size is bounded. Counts saturate. Old v1/v2/v3 files retain their
  counters/history but have no inferred daily pages. The existing atomic save,
  backup recovery, newer-version overwrite guard and explicit reset are retained.
  Corrupt anchors are rejected before any decoded fields escape.
- Calendar queries include January/month start through today, never future dates.
  Forward RTC jumps can age out retained days; backward corrections can only use
  retained counts. There is no fabricated attribution for undated old pages.
- All four period values have `*` and the on-screen disclosure
  `* Partial: cached books, dated pages`. Even zero means zero **recorded** data,
  not proof of complete historical coverage. Unavailable RTC shows `--` values.
  Global reset clears the dated page ledger; it intentionally does not erase
  per-book caches, so their dated completion counts remain.
- Nearby ESP-NOW protocol v1 remains byte-length-compatible: local v4 files export
  the unchanged 159-byte lifetime/history prefix as v3. Old peers keep working;
  dated page history is **not sent by nearby sync**. File backups retain all v4
  bytes. Existing aggregation can merge v4 files copied by other means.

## Qualification boundaries

`run.py` compiles complete production global persistence/calendar code and executes
unchanged accepted-forward EPUB and full XTC forward-turn bodies. It also exercises
production nearby-sync conversion, global aggregation and backup-read bodies.
`books_probe.py` compiles the complete production bounded cache scanner; codec
loading is an explicit link seam. The heatmap codec suite separately compiles the
real per-book codec and snapshot loader, including active date overrides, legacy
records, recovery preservation and zero writes during views.

The heatmap renderer is executed unchanged with geometry spies in both Sticky
orientations, long titles, missing/corrupt covers, 0–2 books, uint32-max values,
same-day/leap/year calendar spans and missing/future dates. The packed-font mode
links production EpdFont/EpdFontFamily/Utf8 and shipped Inter fonts for actual text
widths and line heights. Only generated-font-header missing-field warnings are
locally suppressed; product/test code otherwise compiles with -Wall -Wextra -Werror.
The HAL, truncation, title fallback selection, and pixel/bitmap operations remain
seams: these are host layout tests, not screenshots or hardware qualification.
No firmware, simulator binary, release, commit or publication is produced.
