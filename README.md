# Frostworn Highlight

An optional **ring under your character** and **character outline** for the World of Warcraft 3.3.5a (build 12340) client.
It also works on **mounts**, including flying ones.

- **Outline:** a colored outline around your character (and mount) that stays visible behind other players, spell effects and scenery.
- **Ring:** four styles (arrow, plain, double, double arrow), color, size and thickness. On a mount it follows the mount's body (foot bones) and has its own size slider.
- Both effects are **off by default** and are configured in the game: *Esc > Video > Highlight*, or `/hl`.
- Only you see your own ring and outline. It changes nothing for other players or for gameplay.

## How it works

| Part | Folder | What it does |
|---|---|---|
| Client DLL | `dll/` | Loads as `version.dll` next to `Wow.exe` (a proxy that forwards the real `version.dll` calls). Hooks Direct3D 9 and a few engine functions. Draws the outline (silhouette mask + edge pass at the world/UI boundary) and the ring (a pixel shader on a flat quad). Settings are read from `FWHL_*` Lua globals. |
| Addon | `addon/FrostwornHighlight/` | The settings page (Esc > Video > Highlight and `/hl`); it sets the `FWHL_*` globals and asks the server to show the ring. |
| Effect data | `assets/mpq/` | `FW_RING.blp` (a transparent marker texture) and a script that builds `Data/patch-V.MPQ`. The marker rides on the visual effect of a hidden, borrowed spell. |
| Server (optional) | `server/frostworn_selfhl.lua` | An [ALE/Eluna](https://github.com/azerothcore/mod-ale) script for AzerothCore. `!hl ring` / `!hl off` sends a client-only fake aura to the player who asked, so the client draws the ring. The server applies no real aura. |

## Build

Client DLL (32-bit MinGW-w64):

```sh
cd dll && ./build.sh        # needs i686-w64-mingw32-g++ (Debian/Ubuntu: g++-mingw-w64-i686)
```

Install: copy `version.dll` next to `Wow.exe`, the `addon/FrostwornHighlight` folder into `Interface/AddOns/`, and the MPQ into `Data/`.
On Linux/Wine you need `WINEDLLOVERRIDES="version=n,b"` so Wine loads the DLL.

MPQ: `assets/mpq/build_mpq.py` builds it from **your own** client files (DBCs and two model files). No Blizzard data is included in this repository.

## Notes and limits

- Only the 3.3.5a (12340) `Wow.exe` is supported: the client addresses are hard-coded for that build (some hooks verify the bytes they patch and skip themselves if they do not match).
- The ring borrows the visual effect of an existing spell, so other spells that share that effect model look slightly different while the patch is installed. A dedicated effect in the client `Spell.dbc` would avoid that.
- Modifying a client is on you: work on a copy, keep a backup, and only use this with a client and server you are allowed to modify.

## Credits and license

The technique and client addresses follow **[WarcraftXL](https://github.com/iThorgrim/WarcraftXL)** and its **wxl-unit-outline** module (GPL-3.0, thanks to iThorgrim and the WarcraftXL contributors).
This project is therefore released under the **GNU General Public License v3.0** - see [LICENSE](LICENSE).

World of Warcraft and Wrath of the Lich King are trademarks of Blizzard Entertainment. This project is not affiliated with or endorsed by Blizzard.
