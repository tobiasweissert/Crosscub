# Pinned simulator maintenance

The simulator environment is a host QA tool, not a supported firmware board or
an OTA artifact. Production remains the pinned `sticky` profile.

`platformio.ini` pins `crossink-simulator` to
`20f52660a99a8a17481360f46d3677fb2d55dacb`. Its pre-build hook applies
`simulator.patch` only when the dependency has that exact HEAD. Patch preimages
are checked; a reverse check makes repeat builds idempotent. The overlay adds
current grayscale/contact HAL declarations and an SDL software-renderer fallback;
unsupported retained/direct grayscale is explicitly rejected.

The compatibility include directory is simulator-only. `esp_random.h` refuses a
non-simulator compilation and retains OpenSSL host entropy with fail-closed
failure handling; it must never replace target hardware entropy. Compile
`random_test.cpp` with `-DSIMULATOR` and the existing OpenSSL headers/library.
`HalHaptics.h` is a host no-op, not haptic device qualification.

After dependencies have been provisioned by PlatformIO, rerun
`python3 test/simulator_compat/apply_overlay.py` to check idempotence.
`build_isolated.sh` now builds this checkout in the foreground using `${PIO:-pio}`;
it does not switch another worktree, invoke systemd, or change global toolchains.
The opt-in `CROSSCUB_SIM_KEYBOARD_CASE` entrypoints do nothing unless explicitly
selected. Use synthetic data and an isolated SD root for captures.

This reconciliation verified overlay application twice, the guarded random shim,
and shell syntax. It did not compile or run the complete latest SDL firmware.
