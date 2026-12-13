# The Sims 1 mods

Get the [downloads and installation instructions](https://thesimsmods.garyperrigo.com/).

- [Manage Households](#manage-households) moves a family into an occupied home from the map.
- [Servo Auto-Clean](ServoAutoClean/) adds Auto Mode and Clean Once to Servo's dock.

## Manage Households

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
