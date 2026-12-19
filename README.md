# Vampire Party Expanded 1.1.1

This unofficial Windows x64 mod adds parties of **2–8 players**, up to seven CPUs, adjustable teams and larger arenas. The tested game is **Vampire Party 1.0.6**, Steam build **27518159**. Use the same game and mod versions on all PCs, even for four players.

[Installation](#install-from-the-zip) · [How to play](#play) · [Screenshots](#screenshots)

### Game updates

The mod tries to start on any game version. A newer installed Steam build or game version triggers a warning at launch. Dismiss it with **OK**. The notice reports whether the mod started. Missing version information does not prevent startup.

The mod changes game code in memory at specific addresses. It checks the required patch locations before applying any changes. If those instructions have moved or changed, the mod can remain inactive. Even if it loads, a game update can introduce unexpected behavior or crashes. Check `PartyExpanded.log` next to the executable for details.

## Screenshots

These local matches featured one human player and seven CPUs. Select any screenshot to view it at full size.

[![Eight fighters on the expanded Green Acres arena with all eight HUD panels visible](docs/screenshots/green-acres.jpg)](docs/screenshots/green-acres.jpg)

| Free-for-all | 4v4 |
|---|---|
| [![Fighter selection with eight color-coded slots](docs/screenshots/fighter-select.jpg)](docs/screenshots/fighter-select.jpg) | [![Fighter selection with four slots each for Team Red and Team Blue](docs/screenshots/4v4-fighter-select.jpg)](docs/screenshots/4v4-fighter-select.jpg) |
| [![Eight fighters on both levels of Inlaid Library](docs/screenshots/inlaid-library.jpg)](docs/screenshots/inlaid-library.jpg) | [![Team Blue wins 153–83 with all eight individual scores shown](docs/screenshots/4v4-results.jpg)](docs/screenshots/4v4-results.jpg) |

## Install from the ZIP

Close the game. Use Steam's **Manage → Browse local files** for Vampire Party. Put the runtime files directly beside **VampireParty.exe**.

| File | Purpose |
|---|---|
| `PartyExpanded.asi` | Required mod plugin |
| `version.dll` | ASI loader for a fresh install |
| `PartyExpanded-Haru.wav` | Optional music for the Easter egg |

**Upgrading from 1.1.0** requires replacing only `PartyExpanded.asi`. Keep the loader, settings and optional audio. A ZIP ending in `-plugin.zip` requires an existing ASI loader. For a fresh install with a plugin-only archive, use the x64 build of [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/tag/v10.1.3). Copy its x64 `dinput8.dll` beside the executable as `version.dll`. Preserve any existing loader until compatibility is confirmed.

## Play

1. Before hosting, open **Settings → Gameplay → Max Players**. Use the arrows to choose **2–8**. The first launch defaults to **4**. Changes are saved in `PartyExpanded.ini` beside the game.
2. Start a local game or open **Online**. The Host button shows the limit, for example **HOST (8P)**. A guest adopts the host's limit until leaving the room. Leave the current room before accepting another invitation.
3. Use **Player Set Up** to join, adjust CPUs or remove unused seats. Each human or CPU takes one seat. At eight seats you can play solo with seven CPUs. The room panel lists occupied seats and connected members separately. One member can bring multiple local players.
4. On **Player Set Up**, use the team shortcut (**E** on keyboard) to switch between free-for-all and two teams. Teams fill empty seats with CPUs. Choose fighters and an arena as usual.

### Team sizes

Choose **Max Players** first. Then use **Team Split** in Gameplay to choose the red and blue team sizes. **Auto** balances the sides and puts any extra fighter on red. Changing Max Players resets Team Split to Auto. Use **E** on the setup screen to turn teams on. The split setting alone leaves free-for-all available.

| Max Players | Auto | Available splits |
|---|---|---|
| 2 | 1v1 | 1v1 |
| 3 | 2v1 | 1v2, 2v1 |
| 4 | 2v2 | 1v3, 2v2, 3v1 |
| 5 | 3v2 | 1v4 through 4v1 |
| 6 | 3v3 | 1v5 through 5v1 |
| 7 | 4v3 | 1v6 through 6v1 |
| 8 | 4v4 | 1v7 through 7v1 |

The first group of fighters plays on red, the rest on blue. Each side scores the sum of its fighters' points, including for uneven teams. Normal 2v2 keeps the podium. Other team formats show both totals and rank the winning team first. Survival keeps its original rules.

### Secret celebration

In local play or as the Steam host, press **↑ ↑ ↓ ↓ ← → ← → B A** on the keyboard, one key at a time. Leave less than 2.5 seconds between presses. The celebration lasts about 17 seconds and moves to the lower right after its entrance. A source build includes a trophy animation by default.

Steam guests receive a lobby signal and play their local copy. A player joining later skips previous celebrations. Network timing can vary. The effect uses a click-through overlay for windowed or borderless play. Keep Vampire Party in focus. Switching away closes the effect and stops the music. The music uses the Windows audio output separately from the game's music slider. Omitting the WAV silences it without disabling the animation.

### Arena size

| Active fighters, including CPUs | Width and depth |
|---|---|
| 2–4 | Original |
| 5 | 125% |
| 6–8 | 150% |

An eight-seat room with three seats switched off uses 125%. Characters, jumps and platform heights keep their usual size. The Bazaar keeps its original distances to preserve shop interactions. Additional spawn positions cover all 12 battle arenas and the Bazaar.

The mod adapts collision, navigation, camera framing, props and stage-specific hazards. It uses two rows of setup cards for larger parties. Players 5–8 get distinct colors and static HUD portraits. The results list replaces the four-place podium above four fighters. Placement points run from first to last as follows.

| Fighters | Points by place |
|---|---|
| 5 | 12, 8, 6, 4, 2 |
| 6 | 12, 9, 7, 5, 3, 2 |
| 7 | 12, 9, 7, 5, 4, 3, 2 |
| 8 | 12, 9, 7, 6, 5, 4, 3, 2 |

### Steam

The host sets the [Steam lobby member limit](https://partner.steamgames.com/doc/api/ISteamMatchmaking#CreateLobby) at creation and checks it on entry. The mod also sends `vp_max_players` in lobby data and [Rich Presence](https://partner.steamgames.com/doc/api/ISteamFriends#SetRichPresence). The status text includes the capacity, for example **In a room (8 seats)**. Display of these fields depends on the Steam client. The standard `steam_player_group_size` tracks actual connected members. CPUs and extra controllers share the same eight in-game seats without inflating the Steam member count.

This release uses network version **111** to transmit the host's split. Everyone must upgrade, including players who used 1.0.0. The host checks both connected members and local seat reservations. Settings are locked inside an online room. To change them, leave the room and host again.

## Troubleshooting and removal

Start the game through Steam. Check `PartyExpanded.log` beside the game for the activation result, room limit and arena scale. If settings revert after restarting, check write access to the game directory.

To uninstall, close the game and remove **PartyExpanded.asi** and **PartyExpanded-Haru.wav**. Remove the supplied **version.dll** if no other mod uses it. You can also remove `PartyExpanded.ini` and `PartyExpanded.log`. The mod leaves the original game binaries and assets in place.

## Verification and limits

The test build ran local matches with 2–8 fighters on Green Acres and eight on Inlaid Library. It checked the five-player threshold with three unused seats. Full local 3v3 and 4v4 matches reached the results screen with correct team totals. A 1v7 test checked uneven sides. Automated tests cover every two-team split. The game's loopback transport synchronized room snapshots at all seven limits and rejected the next connection each time.

The network protocol and celebration signal were tested locally with simulated peers and Steam calls. Cross-PC matches, invitations, simultaneous playback, eight physical controllers, survival and the remaining arenas still need playtesting. The original replay format does not store a custom split. Set the same Team Split before reviewing such a match. New labels are in English.

## Build from source

Use Visual Studio 2022 C++ x64 Build Tools and the Windows SDK. Run the following in PowerShell from the project directory.

```powershell
.\build.cmd
.\tools\package.ps1
```

The build runs unit tests and writes `build\PartyExpanded.asi`. The packaging script verifies the files in the release ZIP under `dist`. No game installation is required to compile. To also check the installed binary without starting the game, pass its directory to `build.cmd` as the first argument or set `VAMPIRE_PARTY_DIR`.

The optional second argument `playtest` builds an automated test plugin that drives the game, suppresses saves and disables achievement submission. Keep `Playtest.asi` out of the normal game installation.

### Optional local files

- To include the loader in the ZIP, put the x64 NoPDB DLL from [Ultimate ASI Loader v10.1.3](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/tag/v10.1.3) at `third_party/ual/version.dll` before packaging. The script verifies this dependency before bundling it.
- To customize the celebration, provide a transparent PNG at `assets/Haru_Urara_Umamusume.png` before building. The layout fits a portrait around 240 × 400 pixels. Add a short PCM WAV at `assets/PartyExpanded-Haru.wav` before packaging for music.

The plugin links [MinHook v1.3.4](https://github.com/TsudaKageyu/minhook/tree/v1.3.4). See the license notices under `third_party` for MinHook and the optional loader. Only include media suitable for redistribution in a public release.
