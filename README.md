<img width="1024" height="600" alt="bodysurgery" src="https://github.com/user-attachments/assets/d2096a9c-3f75-4ccd-ac92-a5772020a6a1" />

# BodySurgery 2.0.0

A lightweight body editor running on [VISE](https://github.com/letilav0/VISE).
It covers most of the Body category of the [Modmee Character Editor](https://github.com/Modmee/modmee-character-editor), without a window of its own: everything is in the VISE menu.

## Features

- Sliders for chest, belly, hips, legs, arms, back and neck
- Height, overall and regional fat and muscle, wet skin
- Bone proportions, clothes fit, shoulder width, arm length, breast and butt motion
- Nothing changes on the character until you choose **Apply**
- Separate values for Lucia and Jason
- Never writes to your saves: without the mod, the character is back to normal

## Requirements

- VISE with a menu that supports number rows from plugins (menu extension ABI 1.2)

## Install

1. Close the game and back up your saves.
2. Remove `modmee.asi` from `plugins`, if you have them. BodySurgery pauses while either is loaded.
3. Copy `BodySurgery.asi` from the release zip to the `plugins` folder of VISE.

To uninstall, delete `BodySurgery.asi` and `BodySurgery.ini`.

## Use

Open the VISE menu (F4 or Insert) > **Extensions & Custom Menus** > **BodySurgery**.

| Row | What it does |
| --- | --- |
| Status | Current character, and how many changes are waiting |
| Apply | Puts every section on the body and saves it |
| Discard changes | Back to the last applied values |
| Enabled | Shows or hides the effect and keeps your values |
| Section | Which part of the body is listed below |
| Return to Defaults / Surprise me | This section only, and only after Apply |
| Reset everything | The original body, applied at once |

"All parts together" is **added** to each part. In Modmee, the number shown there is the average of the parts.

## Known limits

- At large heights the knees can stay bent.
- With longer arms, watches and bracelets may not follow the wrist.
- Cutscenes can show the original body, because the game uses a copy of the character there.
- Proportions, clothes fit and motion need the game's pose routine. If another mod already uses it, Status says "except fit and motion" and the rest still works.
- Not included: skin tone and surface, body presets, shape library, anatomy, walking styles.

If something fails, open an issue with the `[BodySurgery]` lines of `vise.log`.

## Build

Needs Python 3 and a POSIX shell (Linux, macOS, WSL or Git Bash with `python3`).

```sh
pip install -r requirements.txt   # the Zig compiler
sh build.sh                       # dist/plugins/BodySurgery.asi
sh package.sh                     # dist/BodySurgery-<version>.zip
sh test/run.sh                    # after build.sh; needs Wine
```

The test loads the real plugin into a simulated game and menu. It does not replace a test in the game.

| File | Contents |
| --- | --- |
| `src/BodySurgery.cpp` | Plugin, menu, settings file, body controls, height and wet skin |
| `src/rows.inc` | Menu rows and the game controls behind them |
| `src/pose.inc` | Proportions, clothes fit and motion |
| `src/bones.inc` | Bone table |
| `sdk/` | VISE headers (MIT) |

Pushing a tag such as `v2.0.0` builds the zip and publishes it as a GitHub release.

## License and credits

[GPL-3.0-or-later](LICENSE). Built on work by **KLVS and Z-ROX**, Modmee, SixNG (holdmysocks) and VISE (letilav0): see [CREDITS.md](CREDITS.md). Forks must keep these credits and [NOTICE-Z-ROX.md](NOTICE-Z-ROX.md).

portwatch-verify-ygxegh1rmbh0
