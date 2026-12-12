# BanDesk UI localization

BanDesk ships two UI languages on desktop, Android, iOS and HarmonyOS:

| Language | Code | Desktop index |
| --- | --- | --- |
| فارسی (Persian, default) | `fa` | 0 |
| English | `en` | 1 |

Desktop index 2 means "follow system". The persisted `language` setting in
config.ini is 0 (Persian), 1 (English) or 10 (follow system); any older value
falls back to Persian.

## Editing text

`catalog.json` is the single source. Keys are the original (Chinese) source
strings; each entry holds the `fa` and `en` text. After editing run:

    python3 localization/generate.py          # write resources
    python3 localization/generate.py --check  # verify they are current

Format placeholders (`%s`, `{0}`, ...) must match the key exactly.

## Language selection

- Desktop defaults to Persian and can be switched in Settings.
- Mobile apps follow the system language and fall back to English.
- Persian switches the desktop UI to right-to-left (see
  `apps/desktop/src/gui/ui/ui_direction.slint`).
