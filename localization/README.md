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

The generator also writes the Windows installer, uninstaller and service
repair text. Installer and uninstaller strings are registered under
`installer` and the standalone repair script's strings under `repair`; both
refer to entries in `strings`. The generated `installer_languages.nsh` and
`repair_languages.cmd.in` in `apps/desktop/scripts/windows/` are committed,
so packaging does not need Python. Adding a language also means updating the
NSIS language mapping in `windows_resources` in `generate.py`.

## Language selection

- Desktop defaults to Persian and can be switched in Settings.
- Mobile apps follow the system language and fall back to English.
- Persian switches the desktop UI to right-to-left (see
  `apps/desktop/src/gui/ui/ui_direction.slint`).
- The Windows installer, uninstaller and service repair tool do not read the
  client's language setting. Setup offers Persian or English (Persian by
  default) and the uninstaller reuses that choice; the standalone repair
  script follows the Windows display language and falls back to English.
