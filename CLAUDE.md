# Project notes

- Users: Moroccan residents. Windows 7 SP1 to 11, Windows 11 first.
- 32-bit MinGW, static, msvcrt. APIs newer than Windows 7 go through GetProcAddress.
- `src/launcher-tray.cpp` builds AI Hub and Google Hub (`-DGOOGLE_HUB`); data is in `catalog-*.h`.
  Keep `catalog-ai.h` in step with `SERVICES` in `pages/ai-hub.html`. Ids are stored in settings: never rename one.
- `src/guard.cpp` is the only privileged part (service, LocalSystem). Tray icons talk to it through
  `guard-ipc.h`. Everything arriving on the pipe is untrusted. Save the previous firewall state to
  disk before changing it; hosts must be restored byte for byte.
- Registry Run names and window class names are used by the installer: change both or neither.
- `prayTimes()` in `pages/start-dock.html` and `namespace pt` must agree: `sh tests/check_times.sh`.
- `tests/test_guard.ps1` changes the real hosts file and firewall. CI only.
- Release: bump versions (`installer/setup.nsi`, `src/*.rc`), then push a `v*` tag.
