# Supported game build

This trainer targets exactly this Windows x64 executable of **Workers & Resources: Soviet Republic**:

| Field | Required value |
| --- | --- |
| Game version | **1.2.0.9** |
| Steam app ID | `784150` |
| Steam build ID | **26953348** |
| Executable | `SOVIET64.exe` |
| SHA-256 | `3eb4649c01c6a4e01f86ace3bd8135d6359ec3774cf93e17ab69c0f1b65e6d28` |
| PE timestamp | `0x6B05A574` |
| PE image size | `0xAE9000` |

The supported SHA-256 and PE fields were checked against the installed executable on December 12, 2026. The Steam build ID was read from the installation's app manifest. The game's startup log reports `v1.2.0.9 (64 bit DX11.1)`, matching the version recorded in the existing trainer source and documentation.

Attachment checks the executable's complete SHA-256, PE timestamp, image size, and the target functions' original bytes before installing its hook. An executable with another hash is refused, even if its displayed version is also 1.2.0.9. Other versions, 32-bit executables, and other store builds are unsupported.

This identifies the target build; it does not mean that every feature has been checked in a live map. See the validation section in README.md for the test scope. No game executable, Steam account data, save, or game log is distributed here.

After a game update, do not bypass the hash check. The addresses, layouts and function signatures must be checked again before adding support.
