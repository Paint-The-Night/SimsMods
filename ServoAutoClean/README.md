# Servo Auto-Clean v1.2

Servo Auto-Clean adds two options to the existing Servo charging chamber in The Sims 1.

- **Auto Mode** lets Servo come out when something needs cleaning. Servo returns to its chamber when the work is done and wakes up again for the next mess.
- **Clean Once** runs Servo's normal one-off cycle and switches off Auto Mode. Use **Auto Mode** to turn automatic cleaning back on.
- **Turn Off** stops automatic cleaning and recalls Servo if it's out.

New and existing chambers start in Auto Mode unless it was already turned off. During a cleaning cycle Servo can still do its usual chores. The mod checks for a real job before sending Servo out automatically.

## Install

Close the game. Copy both `RobotDock.iff` and `Robot.iff` to the game's `ExpansionPack` folder, next to `ExpansionPack.far`. Replace the previous version's loose files if you have it installed. Requires Livin' Large, included in The Sims Legacy Collection.

To uninstall, remove those two loose files. The original game archive is unchanged.

## Rebuild from your own game files

The included patcher needs Python 3.8 or later. Close the game first.

```text
python servo_autoclean_patcher.py
python servo_autoclean_patcher.py "D:\Games\The Sims"
python servo_autoclean_patcher.py --out build
```
