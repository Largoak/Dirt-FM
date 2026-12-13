# Building Dirt FM

## Build and test

Use Git, Visual Studio 2022 Build Tools with the Desktop C++ workload and a Windows SDK, and 64-bit Python 3.12. From the project root, run these commands in PowerShell. If needed, set `$env:PYTHON` to the full path of python.exe.

```powershell
python -m pip install --target build/test-python --only-binary=:all: -r test-requirements.txt
.\build.cmd
```

A full build checks the pinned v4.0.0 SDK and third-party hashes, compiles with /MT, packages the DLL, runs tests and probes all ten live URLs. It exits unsuccessfully on any failed check. Run `.\build.cmd build` to compile and package without executing tests. Run `.\build.cmd streams` to build and run just the live tester. Updating the ZIP while Dirt Town is running is unsupported.

```powershell
.\build\stream_test.exe mod\stations.toml
```

Install only `dist/cab_radio.zip`. Keep its SHA-256 sidecar outside the game. The source tree and build directory include developer files and test doubles. The nine player ZIP entries are explicitly listed in `tools/package.py`.

## Audit notes

- The ABI comes from [modloader.h at v4.0.0](https://github.com/veilednet/DirtTownModLoader/blob/v4.0.0/sdk/modloader.h). `src/main.cpp` subscribes to **ML_TICK** and **ML_FRAME** through MLBind and exports **MLUnload**. It checks Controlled and MachineName, excludes the loader's walker prefix, polls named settings and keys, then submits a transient MLCard. The title-screen simulation lacks the matching gameplay HUD frame, so it cannot start a stream. Foreground single-key taps supplement the SDK shortcuts. No game addresses or patches are used.
- `src/worker.cpp` owns output setup, playlists, connection changes and retries. The worker polls an atomic request. A stale tick heartbeat stops playback outside a running site. The audio callback drains a bounded FIFO and ramps gain. UI updates use a nonblocking mailbox. No resource is joined under the DLL loader lock.
- [stations.toml](mod/stations.toml) is the sole runtime endpoint list. An optional user file replaces it. `src/network.cpp` uses asynchronous WinHTTP requests from the worker. Only a selected station's configured HTTPS MP3 URLs are used. Redirects, automatic authentication, cookies and proxies are off. No playlist following, metadata links, analytics, service checks, downloads to disk or song uploads. The station sees the listener's ordinary network request. Windows handles DNS and certificate verification.
- MP3 radio is decoded incrementally after ICY stripping. Local files are decoded directly from disk. Both paths produce 48 kHz stereo. The DLL embeds miniaudio 0.11.26, stb_vorbis and toml++ 3.4.0. Pinned upstream sources, licences and hashes are in `tools/deps.py`. The shipped ZIP includes attribution.
- `tests/loader.cpp` compiles the actual upstream v4 package, configuration and manifest sources and exercises the ZIP in a disposable directory. `tests/host.cpp` loads the shipped DLL through a v5 test double. It simulates seating and keys while opening the real output device at zero gain. Its disposable station list gives one primary a closed loopback endpoint to trigger real fallback. `tests/recovery.cpp` injects a dropped stream and an outage without contacting a server. `tests/offline.cpp` tests gain, buffering, formats and ICY parsing. Live probes require HTTP 200 and at least four seconds of non-silent decoded MP3 per URL.
- The device, SDK fixture and public station tests are independent of Steam. Confirm the HUD, actual seat changes, output mix and hotkeys on a supported site after installing the v4 loader.
