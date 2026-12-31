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
- `installer/setup.nsi` is for new installs and for changing one; `EachApp` is the one list of icons.
  Do not name an NSIS macro parameter like a define (`run`, `do`): names ignore case.
- Two scenarios to keep working: a new PC (guide, all ticked, folder page) and an existing install
  (current icons ticked, no folder page, `Choose icons` / Modify runs the kept copy of the setup).
  Laptop Jail cannot be removed while a lock runs. Icon visibility is `IsPromoted` in
  `HKCU\Control Panel\NotifyIconSettings` (Windows 11, undocumented).
- CI runs the setup silently, so look at the pages by hand after changing them.
- New icon: source + `.rc`, `make-icons.py`, `build.sh`, `EachApp` + section + description in
  `setup.nsi`, `$all` in `tests/test_setup.ps1`, README table.
- Google product icons: `src/make-google-icons.py` makes `icons/google-apps.png` and `google-icons.h`,
  matched to a catalogue entry by id; both hubs use them. No icon = coloured letter tile.
- `src/keyboard-tray.cpp` changes NohBoard only by running its own setup, never while it is open.
- NohBoard: always the latest release (user's wish). `installer/get-nohboard.sh` packs it at build
  time; `keyboard-tray.cpp` updates it daily. Both check GitHub's SHA-256; never skip that. They rely
  on the asset name `...-Setup.exe`, the tag `vX.Y.Z` and the Inno AppId of NohBoard-by-achma.
- `tests/test_guard.ps1` and `tests/test_setup.ps1` change the real PC. CI only.
- Release: bump versions (`installer/setup.nsi`, `src/*.rc`), then push a `v*` tag.
