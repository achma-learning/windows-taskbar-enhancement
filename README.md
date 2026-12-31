# Windows Taskbar Enhancement

Small native programs that live next to the clock on the Windows taskbar and
start with Windows. This is the main repo for them; the first two came from
[linux-htmls](https://github.com/achma-learning/linux-htmls), where the Linux
versions remain.

**Install:** download `AchmaTaskbar-Setup.exe` from
[Releases](../../releases/latest) and run it. Tick the icons you want; everything
they need is inside the file, so it also works offline.
It is not code-signed, so SmartScreen may warn: *More info → Run anyway*.

**Change your icons later:** Start menu → Achma Taskbar → **Choose icons** (or
Windows Settings → Apps → Achma Taskbar → Modify). It opens with your current
choices: tick to add, untick to remove. On Windows 11 you also choose which icons
stay visible and which wait under the `^` arrow.

| Icon | What it does | Shortcut |
|---|---|---|
| **Prayer Spine** | Moroccan prayer times, weather, reminders | |
| **AI Hub** | AI assistants, with a Google AI submenu | Ctrl+Alt+A |
| **Google Hub** | 84 links with their own icons, arranged for medical research, study, organising and coding | Ctrl+Alt+G |
| **Keyboard** | Opens and closes [NohBoard](https://github.com/achma-learning/NohBoard-by-achma), which shows the keys you press | |
| **Laptop Jail** | Locks distracting sites for a time you choose | |
| **Faraday Cage** | Blocks incoming, or all, connections | |

On Windows 7 to 10, new icons may start in the `^` overflow: drag them onto the taskbar once.

## Keyboard

Left-click opens NohBoard, and closes it again. The icon is green while it is open.

Right-click → *Always on top* keeps NohBoard above other windows. It is the same setting as in
NohBoard's own menu.

**Always the latest NohBoard.** Once a day the icon looks at the
[NohBoard releases](https://github.com/achma-learning/NohBoard-by-achma/releases/latest). A newer one
is downloaded (about 50 MB), checked against the SHA-256 GitHub publishes, and installed while
NohBoard is closed. Your NohBoard settings stay. To stop this, right-click the icon and untick
*Always use the latest NohBoard*. While Laptop Jail locks GitHub, updates wait.

The installer uses NohBoard's own `Setup.exe`, not the portable version:

| | Setup (used here) | Portable |
|---|---|---|
| Program | `%LOCALAPPDATA%\Programs\NohBoard` | wherever you unzip it |
| Settings | `%APPDATA%\NohBoard` | next to the program |
| Updates | by the icon | by hand |
| Uninstall | Windows Settings | delete the folder |
| Best for | your own PC | a USB stick |

If the same or a newer NohBoard is already installed, it is left alone. To use a
portable copy, right-click the icon → *Use another copy of NohBoard…*. NohBoard
needs 64-bit Windows 10 or 11, and stays when Achma Taskbar is uninstalled.

## Laptop Jail

The phone lock-box with a timer and two keys, for a laptop. Pick a time, from
25 minutes to 8 hours. After that:

- there is **no off button**, and the lock survives a restart;
- it can be made longer, never shorter;
- you have **two emergency keys per month**. After using one, the lock opens in 5 minutes.

Locked by default: social media, YouTube and streaming, GitHub, news and
forums, shopping, games. WhatsApp, Telegram and Messenger are optional. Turn categories on or off
under *What gets locked*, and add or allow single sites with *Add or allow a site…*.
While GitHub is locked, `git push` to it fails too.

**Limits.** It works through the Windows hosts file, so it covers every browser
and app, but not a VPN or proxy, and not a site that is missing from the list.
Pages already open may keep working until reloaded. It is a tool for
self-discipline: an administrator can always remove it.

## Faraday Cage

| Mode | Incoming | Outgoing |
|---|---|---|
| **Recommended** | blocked | works |
| **Full** | blocked | blocked |

Full can also run for a set time. It can be lifted at any moment, and your
previous firewall settings come back. *Recommended* also stops this PC from
sharing files or printers, or receiving casts, while it is on.

It works through Windows Firewall. It does not switch off the Wi-Fi or Bluetooth
radio, and virtual machines (WSL, Hyper-V) may not be covered.

## If something goes wrong

In a terminal opened **as administrator**, this undoes every block at once:

```
"C:\Program Files (x86)\Achma Taskbar\achma-guard.exe" --restore
```

Uninstalling from Windows Settings also restores everything.

## Prayer Spine

Left-click for the day; right-click for city and settings. Times are computed on
the PC with the Moroccan Ministry method (Fajr 19°, Isha 17°, +5 min on Dhuhr
and Maghrib). Weather comes from Open-Meteo every 30 minutes, and from wttr.in
when Open-Meteo does not answer. Those services receive the coordinates of the
city you chose, nothing else.

## Silent install

```
AchmaTaskbar-Setup.exe /S /ICONS=prayer,ai,google,keyboard,jail,cage
```

List only the icons you want; the others are removed. Without `/ICONS`, a new PC
gets all of them and an update keeps the current ones.

## Build

```sh
sudo apt install g++-mingw-w64-i686 nsis
./build.sh installer
```

To add a site to a hub, edit `src/catalog-ai.h` or `src/catalog-google.h`.
Settings are plain text files in `%APPDATA%\AchmaTray`.

The product icons in Google Hub come from [about.google/products](https://about.google/products/) and the
apps' own pages (`src/make-google-icons.py` lists each source). The Google Hub icon is [Google_Favicon_2025.svg](https://commons.wikimedia.org/wiki/File:Google_Favicon_2025.svg)
from Wikimedia Commons. All of these are trademarks of Google; this project is not
affiliated with Google.

The installer contains the NohBoard installer, unchanged. NohBoard is GPL-2.0;
its source is at [NohBoard-by-achma](https://github.com/achma-learning/NohBoard-by-achma).
