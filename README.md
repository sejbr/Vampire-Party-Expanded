# Vampire Party Expanded 1.1.4

This unofficial Windows x64 mod adds parties of **2–8 players**, up to seven CPUs, adjustable teams and larger arenas. Tested with **Vampire Party 1.0.12** (Steam build **27539078**). The mod also passed offline compatibility checks on 1.0.9, 1.0.8 and 1.0.7. Use the same game and mod versions on all PCs, even for four players.

[Installation](#install-from-the-zip) · [How to play](#play) · [Server browser](#server-browser) · [Screenshots](#screenshots)

### Game updates

The mod tries to start on any game version. A newer installed Steam build or game version triggers a warning at launch. Dismiss it with **OK**. The notice reports whether the mod started. Missing version information does not prevent startup.

At launch, the mod locates methods and fields by name in the installed game and checks the instructions it needs inside each method. This handles many address changes automatically. If a target is missing, ambiguous or incompatible, the mod stops before applying the changes. Check `PartyExpanded.log` beside the executable for details. Changes to gameplay, networking or the metadata format may still require an update.

## Screenshots

### Server browser

Open **Online → Browse Rooms** to see how many seats are taken. A room showing **5/8** has three seats left. Compatible rooms have a **Join** button. Selecting an **Unmodded** room keeps you in the browser and explains why you can’t join.

| Browse six- and eight-seat rooms | Select an unmodded room |
|---|---|
| [![Browse Rooms showing an unmodded 2/4 room and joinable 5/8, 4/6 and 7/8 rooms](docs/screenshots/browser-rooms.jpg)](docs/screenshots/browser-rooms.jpg) | [![The browser stays open with the message Incompatible unmodded game](docs/screenshots/browser-incompatible.jpg)](docs/screenshots/browser-incompatible.jpg) |

Captured in Vampire Party 1.0.8 with sample room names, player counts and pings. Select either screenshot to view it at full size.

### Eight-player matches

These local matches featured one human player and seven CPUs.

[![Eight fighters on the expanded Green Acres arena with all eight HUD panels visible](docs/screenshots/green-acres.jpg)](docs/screenshots/green-acres.jpg)

| Free-for-all | 4v4 |
|---|---|
| [![Fighter selection with eight color-coded slots](docs/screenshots/fighter-select.jpg)](docs/screenshots/fighter-select.jpg) | [![Fighter selection with four slots each for Team Red and Team Blue](docs/screenshots/4v4-fighter-select.jpg)](docs/screenshots/4v4-fighter-select.jpg) |
| [![Eight fighters on both levels of Inlaid Library](docs/screenshots/inlaid-library.jpg)](docs/screenshots/inlaid-library.jpg) | [![Team Blue wins 153–83 with all eight individual scores shown](docs/screenshots/4v4-results.jpg)](docs/screenshots/4v4-results.jpg) |

## Install from the ZIP

If you already use the launcher, open it and choose **Update and play**. For a manual install, download `Vampire-Party-Expanded-v1.1.4-win64.zip` from **Releases → Assets**. **The ZIP includes Ultimate ASI Loader as `version.dll`.** No separate loader download is needed.

1. Close Vampire Party.
2. In your Steam library, right-click Vampire Party and choose **Manage → Browse local files**.
3. Copy the files from the ZIP into the folder containing `VampireParty.exe`.
   - **Fresh install** — Copy both `PartyExpanded.asi` and `version.dll`.
   - **Upgrading an existing installation** — Copy only `PartyExpanded.asi`. Keep your existing compatible loader and settings.
   - **Optional update checks** — Copy `PartyExpandedLauncher.exe` to the same folder.
4. Launch the game through Steam.

If another mod already installed `version.dll`, check its compatibility before replacing it.

### Check for mod updates before playing

Open **PartyExpandedLauncher.exe** to check the latest stable GitHub release. **Play now** opens the game with your current mod, even if GitHub is unavailable. When a newer package is available, choose **Release notes** to read about it or **Update and play** to install it first. Normal Steam launches skip the check by default.

To check every time you press **Play** in Steam, select **Use with Steam** in the launcher. Copy the generated line into **Vampire Party → Properties → General → Launch Options**. Keep any existing game arguments after `%command%`. Steam will continue automatically if there is no newer release or the check fails. Remove the launcher line to turn this off.

The launcher checks the ZIP against GitHub’s SHA-256 digest and checks the plugin version before replacing `PartyExpanded.asi`. Your old plugin stays in `PartyExpanded.asi.bak`. To roll back, close the game and copy the backup over `PartyExpanded.asi`. The loader, launcher, settings and local media stay in place. If the launcher itself changes in a future release, copy the new launcher from that release manually. Upgrading from a version before 1.1.2 requires the initial manual install above.

## Play

1. Before hosting, open **Settings → Gameplay → Max Players**. Use the arrows to choose **2–8**. The first launch defaults to **4**. Changes are saved in `PartyExpanded.ini` beside the game.
2. Start a local game or open **Online**. Both **Host** and **Host Public Game** show the player limit. Guests use the host's capacity, team split and map scaling until they leave the room. Leave the current room before accepting another invitation.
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

**Settings → Gameplay → Map Scaling** defaults to **On**. Turn it **Off** to keep every arena at its original size, including stages with multiple platforms. Players 5–8 still get their own spawn positions. The game saves your choice in `PartyExpanded.ini` as `MapScaling=1` or `MapScaling=0`.

With scaling on, the size depends on the number of active fighters.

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

**Browse Rooms** shows compatible expanded rooms and unmodded rooms running the same game version. Check the occupancy on each card, such as **5/8**. On 1.0.12 the browser keeps track of unmodded rooms across all search passes. Selecting a room marked **Unmodded** displays **Incompatible unmodded game** and keeps you in the browser. **Quick Play** searches for compatible modded rooms only.

The host sets the [Steam lobby member limit](https://partner.steamgames.com/doc/api/ISteamMatchmaking#CreateLobby) at creation and checks it on entry. The mod also sends `vp_max_players` in lobby data and [Rich Presence](https://partner.steamgames.com/doc/api/ISteamFriends#SetRichPresence). The status text includes the capacity, for example **In a room (8 seats)**. Display of these fields depends on the Steam client. The standard `steam_player_group_size` tracks actual connected members. CPUs and extra controllers share the same eight in-game seats without inflating the Steam member count.

This release uses network protocol **112**. Everyone in the room must use the same game and mod versions. The host checks both connected members and local seat reservations. To change the settings, leave the room and host again. On 1.0.8 a full public room can reserve an extra Steam slot to stay visible in searches. On 1.0.9 this also applies to open public rooms. This slot never adds a playable seat. The browser respects the game's restrictions on joining matches in progress.

## Troubleshooting and removal

Start the game through Steam. Check `PartyExpanded.log` beside the game for the activation result, room limit and arena scale. If settings revert after restarting, check write access to the game directory.

To uninstall, close the game and undo any launcher entry in Steam Launch Options. Remove `PartyExpanded.asi` and the optional `PartyExpandedLauncher.exe`. Remove the bundled `version.dll` only if you installed it with this mod and no other mod uses it. You can also remove `PartyExpanded.asi.bak`, `PartyExpanded.ini`, `PartyExpanded.log` and any optional local media you added. The mod leaves the original game binaries and assets in place.

## Verification and limits

Local checks covered 3v3 and 4v4, eight fighters on Inlaid Library at both map sizes, and the room browser with simulated listings. The game's local loopback transport synchronized eight peers and refused a ninth. Automated tests cover limits from two to eight, every team split, both map settings, mixed room lists and the selection of unmodded rooms.

Live Steam browsing was tested without joining a room. Matches across separate PCs, automatic matchmaking with another modded host, invitations, simultaneous celebration playback, eight physical controllers, survival and the remaining arenas still need playtesting. Set the same Team Split and Map Scaling before viewing a replay. New labels are in English.

## Build from source

Use Visual Studio 2022 C++ x64 Build Tools, the Windows SDK and .NET Framework 4.8 for the optional launcher. Run the following in PowerShell from the project directory.

```powershell
.\build.cmd
.\tools\package.ps1
```

The build runs offline tests and writes `build\PartyExpanded.asi` and `build\PartyExpandedLauncher.exe`. The packaging script verifies the files in the release ZIP under `dist`. No game installation is required to compile. To also check the installed binary without starting the game, pass its directory to `build.cmd` as the first argument or set `VAMPIRE_PARTY_DIR`.

For a public release, keep the plugin version in `src/version.h` consistent with the release tag `vX.Y.Z`. Attach the release ZIP as `Vampire-Party-Expanded-vX.Y.Z-win64.zip` with `PartyExpanded.asi` at its root. The optional launcher looks for that asset on the stable release. Run `build\LauncherTests.exe --live` for a read-only check.

The optional second argument `playtest` builds an automated test plugin that drives the game, suppresses saves and disables achievement submission. Keep `Playtest.asi` out of the normal game installation.

### Optional local files

- To bundle the loader in a custom build, copy the x64 NoPDB `dinput8.dll` from [Ultimate ASI Loader v10.1.3](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/tag/v10.1.3) to `third_party/ual/version.dll` before packaging. The script verifies the DLL before bundling it.
- To customize the celebration, place a transparent portrait around 240 × 400 pixels at `PartyExpanded-Haru.png` and a short PCM WAV at `PartyExpanded-Haru.wav` beside the game. A local portrait takes precedence over any embedded artwork and stays through updates. A custom build can also embed `assets/Haru_Urara_Umamusume.png`. Packaging includes local media from `assets` when present.

The plugin links [MinHook v1.3.4](https://github.com/TsudaKageyu/minhook/tree/v1.3.4). See the license notices under `third_party` for MinHook and the optional loader. Only include media suitable for redistribution in a public release.
