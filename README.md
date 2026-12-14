# The Sims 1 mods

Get the [downloads and installation instructions](https://thesimsmods.garyperrigo.com/).

- [Manage Households](#manage-households) merges families from the map. The 1.1 preview also lets you move Sims out.
- [Servo Auto-Clean](ServoAutoClean/) adds Auto Mode and Clean Once to Servo's dock.
- [Family Friends](#family-friends) adjusts passive friendship loss during visits and between them.
- [Work Week](#work-week) gives each career and rank its own days off.

## Work Week

Preview for The Sims Legacy Collection on Steam for Windows, version 1.10.7. Open the **Job panel** to see **M T W T F S S**. Turquoise letters show workdays, muted blue letters show days off and a gold triangle marks today. The row sits below the job title or beside the skill bars for longer titles when space allows. Click the **clock** above the speed buttons to see the weekday. For employed Sims it also shows the next day off or next scheduled shift. In the job panel, click the **pay line** to see the weekly schedule and pay per shift. The pay line shows **Off** on rest days.

Each lot follows its saved day counter. Day 1 is Monday. A shift belongs to the day it starts, even when the car arrives the night before. Promotions use the new rank’s schedule. Scheduled days off skip reminders, pickup, boarding and missed-work checks. The game still handles actual absences. Pay per shift stays the same, so fewer shifts mean less weekly income. School, services and other activities keep their usual schedules.

The [schedule table](work_week.h) covers 20 adult careers with ten ranks each. Business, law enforcement, crime, medicine, military, politics, athletics, science, slacker and culinary follow the [Sims 2 career tables](https://snootysims.com/wiki/sims-2/sims-2-careers-list/?p=3881) by rank. The other ten use custom schedules. Digits run from 1 for Monday through 7 for Sunday. For example, 13467 means Monday, Wednesday, Thursday, Saturday and Sunday.

Close the game and back up your neighborhood. Install [SimsModLoader](https://github.com/SimReMods/SimsModLoader/releases/download/1.4.8/mod_options_steam.zip) by placing its `winmm.dll` beside `Sims.exe`. Put `work_week_steam.dll` in `mods` and launch through Steam. To uninstall, close the game and remove only that plugin. The plugin adds no calendar files to your save.

### Build and test Work Week

With Zig 0.15.2 and a checkout of SimsModLoader, run the following in PowerShell.

```powershell
zig c++ -target x86-windows-gnu -O2 -shared -fno-exceptions -fno-rtti -I <SimsModLoader-include-directory> work_week.cpp -o work_week_steam.dll
zig c++ -target x86-windows-gnu -O2 -fno-exceptions -fno-rtti test_work_week.cpp -o "$env:TEMP\test-work-week.exe"
& "$env:TEMP\test-work-week.exe"
```

The calendar test covers every rank and every shift start hour. The preview also passed offline checks against the game’s expression dispatcher with simulated residents and UI controls. In-game testing with the Goth household confirmed the clock and pay dialogs, a Monday carpool, a schedule change after promotion and the switch from Monday to Tuesday at midnight. Other careers have only been tested offline. Other mods that change carpool logic or add holidays may conflict.

## Family Friends

In a household, open **Options → Mod Settings → Family Friends → Friendship duration**. Use the arrows and click **OK** to save the choice for all neighborhoods. **Cancel** discards changes.

| Setting | Loss after six daily deductions | Loss after twelve shared-lot deductions |
| --- | ---: | ---: |
| Normal | 12 | 24 |
| Twice as long (default) | 6 | 12 |
| 3 times as long | 4 | 8 |
| Forever | 0 | 0 |

These examples start at 100 and measure each deduction separately. The game checks both directions of a friendship. For each score at or above the game's friendship threshold, the plugin scales the daily deduction in VisitGenerator and the two-hour short-term deduction in HDLTR when Sims share a lot and the short-term score exceeds the long-term score. Long-term gains continue. With **3 times as long**, the game spreads two points over three checks, so rounding can change the exact day a friendship ends. **Forever** stops both passive deductions. Social interactions can still change the relationship.

### Install Family Friends

Close The Sims Legacy Collection (Windows, Steam 1.10.7). If you need [SimsModLoader 1.4.8](https://github.com/SimReMods/SimsModLoader/releases/download/1.4.8/mod_options_steam.zip), copy only `winmm.dll` from that archive beside Sims.exe. Back up any existing `mods/mod_options_steam.dll` outside the game. Extract the Family Friends ZIP beside Sims.exe. It includes the friendship plugin and a customized build of [SimReMods’ Mod Options](https://github.com/SimReMods/SimsModLoader/tree/d384f1e8584cc912263a75cdcd715d1145e1d074/mods/mod_options) with a larger button and room for longer labels. Narrow panels use a compact button.

To uninstall, close the game and remove `mods/family_friends_steam.dll`. Restore any Mod Options backup you made.

### Build and test Family Friends

Set `$loader` to a checkout of [SimsModLoader](https://github.com/SimReMods/SimsModLoader) at commit `d384f1e8584cc912263a75cdcd715d1145e1d074` and use Zig 0.15.2 in PowerShell. The test runs the plugin's expression handler against a simulated relationship using the loader's real options implementation. Its second run checks the saved choice.

```powershell
python build_mod_settings.py "$loader"
zig c++ -target x86-windows-gnu -O2 -shared -fno-exceptions -fno-rtti -I "$loader\include" family_friends.cpp -o family_friends_steam.dll
$testDir = Join-Path $env:TEMP ([guid]::NewGuid().ToString())
New-Item -ItemType Directory -Path "$testDir\mods" -Force
zig c++ -target x86-windows-gnu -O2 -I "$loader\include" -I "$loader\modloader" test_family_friends.cpp "$loader\modloader\options.cpp" -o "$testDir\test.exe"
Push-Location $testDir
try {
    .\test.exe 1
    if ($LASTEXITCODE) { throw "Default setting test failed" }
    .\test.exe 3
    if ($LASTEXITCODE) { throw "Saved setting test failed" }
} finally {
    Pop-Location
}
```

## Manage Households

### Move out (1.1 preview)

Back up your neighborhood first. With the Family Bin closed, hold **Shift** and click an occupied home on the neighborhood map. Choose **Yes** for each Sim who should leave and **No** for each Sim who should stay. Both groups need a human adult. Children and pets can go with an adult. Finish any vacation first.

Review the names in **Confirm Move Out**. **No** cancels the entire move. **Yes** saves immediately. The original household keeps its home and funds. The departing Sims form a separate household in the Family Bin with the same family name and the game's starting funds. Place them in a new home or merge them into another one.

Offline tests exercised the game’s family creation and membership routines with simulated dialogs and save results. Live map interaction and reloading both households still need verification. The website's 1.0 release only supports moving in.

### Move in

1. Start The Sims with the normal **Play** button in Steam.
2. Create your Sim as a new family and return to the neighborhood map. Select the family in the Family Bin and click the occupied home they should join.
3. Choose **Yes** in **Merge Households**. The game opens the household with the new Sims and saves the lot.

The move transfers everyone from the selected Family Bin family. Create a one-Sim family to move a single Sim. The destination keeps its home and can have up to eight Sims total.

This plugin supports The Sims Legacy Collection for Windows on Steam, build 17905164 (game version 1.10.7).

### Install on another PC

Close The Sims. In Steam use **Manage → Browse local files** to find the folder containing `Sims.exe`.

- If SimsModLoader is already installed, use its existing `winmm.dll`. For a fresh install, copy just `winmm.dll` from the [SimReMods Steam release](https://github.com/SimReMods/SimsModLoader/releases/tag/1.4.8) beside `Sims.exe`. The tested copy is in `eyedropper_steam.zip`.
- Copy `neighborhood_move_in_steam.dll` into the game's `mods` folder. The loader lists the plugin and its status in `mod.log` on startup.
- To uninstall, close the game and remove `mods\neighborhood_move_in_steam.dll`. Keep the loader if you use other SimsModLoader plugins. Existing merged households use the game's own save format.

To rebuild the plugin, use Python with `capstone` and `keystone-engine`, Zig 0.15.2 and a checkout of SimsModLoader. Run `python build_native_move_in.py <SimsModLoader checkout> --zig <path to zig.exe>`.

`Play The Sims with Move-In.cmd` is the earlier launcher for installs without the plugin.

## Earlier Buy Mode prototype

Create your Sim as a new family and leave them in the Family Bin. Open the household they should join, place the **Household Move-In** fern, and choose **Move in [family] → [Sim]** in Live Mode. Let the game run so the Sim can arrive, then save the lot.

## Install

With The Sims closed, copy `HouseholdMoveIn.iff` into the game's `Downloads` directory. On Steam, use **Manage → Browse local files** to find that directory. The fern is in **Buy Mode → Decorative → Plants**.

The menu is designed for unplaced playable Sims in the same neighborhood and allows up to eight household members. It moves one Sim at a time.

Sell any placed copies of the fern and save the lot before removing the IFF from `Downloads`.

## Build and test

This variant uses Inge Jones's [Simlogical Move-in Fern](https://www.simlogical.com/simlogical-classic-sims-1-visitor-control/) as its base, with a separate object ID, a Family Bin filter and household capacity checks. Download the Move-in Fern ZIP from that page and run:

```powershell
python build_move_in.py .\ijmoveplant1.zip
```

The experimental fern is available as a build script. Its menu logic was checked offline. The game tests for Manage Households apply to the map plugin only.
