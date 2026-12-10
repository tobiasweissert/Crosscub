# Water Tracker reference redesign (approval pending)

Run the routine behavior gate:

```sh
python3 test/sticky_app_touch/watertracker/run.py
```

Run behavior plus genuine offline SDL firmware captures:

```sh
python3 test/watertracker_redesign/run.py --output /root/github/.host-data/crosssmudge/watertracker-redesign/NEW_UNIQUE_CAPTURE
```

The runner reuses the pinned production-profile int32/float32 VM read-only at 225280 and 2097152-byte heap caps and both orientations. Text metrics in VM assertions are test adapters; screenshots instead run the actual firmware/Lua renderer and native fonts in the unchanged archived SDL executable via private x86 QEMU on this ARM host. SDL dummy/software framebuffer export needs no X server. Pillow only converts the exported BMP, never draws app content. Tool paths are explicit local prerequisites, not installed by this runner.

Authoritative reference: `img_6c27cc9a8707.png` (corrected rectangular eight-block gauge with external scale). Final reviewed captures: `/root/github/.host-data/crosssmudge/watertracker-redesign/approval-v2/`. Portrait PNGs are 476x796; landscape is 796x476 because SDL exports with its native two-pixel bezel crop. Fixture-only wrappers seed 1250/2000 ml, zero or full, set orientation and visibly label TEST DATA. Production values remain dynamic. `interactions-test-data.log` proves real SDL taps: Cup -> 1400, Bottle -> 1900, Undo -> 1400, Glass -> 1650, Undo -> 1400.

Preserved controls: tap the header or press Confirm for Settings; Back exits/returns; Left/Right and page keys retain configured subtract/add shortcuts. All measurement units, goal/increment changes, reset, history, saved state and civil-day rollover remain. New `water_undo_v1.dat` is a date-and-total-bound sidecar; legacy state/history filenames and formats are unchanged. Undo survives reload and reverses the actual last quick add, not the configured increment; reset and rollover retire the stack. Existing package fonts/licenses are reused without adding runtime members.

The pre-redesign coordinate test body is retained in `test/sticky_app_touch/watertracker/behavior.lua` for historical baseline calls; the standard no-argument entrypoint now invokes the new behavioral regression. Old explicit baseline modes still require their native compiler/headers and original presentation assets.

No commit, push, version bump, publication or release is authorized. Live store is still the separately discovered `integration/sticky-test-all` branch, whose Water Tracker is 1.0.1 with a smaller member list; this candidate is based on canonical `fix/unified-keyboard` with local manifest 1.0.3. Future release must reconcile store members and source separately. Device acceptance and updated-firmware integration are not established by archived simulator captures.
