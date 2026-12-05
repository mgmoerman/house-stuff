# Matter SDK build notes

The local build used ESP-IDF v5.5.5 and the ESP-Matter commit listed in the
wall-panel guide. Its SDK checkouts had the two patches in this directory.
Start with unmodified SDK checkouts and use these patches if you encounter
the corresponding build problem.

- `esp-idf-toolchain-symlink.patch` resolves the toolchain symlink before
  checking its directory. Apply it in the ESP-IDF checkout if CMake rejects
  a symlinked toolchain path.
- `connectedhomeip-compiler-warnings.patch` keeps compiler warnings visible
  without promoting them to errors during the Matter GN build. Apply it in
  the ESP-Matter checkout's `connectedhomeip/connectedhomeip` directory if
  the pinned compiler produces warnings treated as errors.

Use `git apply --check /path/to/patch` before applying either patch. Keep the
SDK directories outside the application repository.
