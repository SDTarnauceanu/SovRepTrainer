# Soviet Republic Trainer v5

**For Workers & Resources: Soviet Republic 1.2.0.9, Steam build 26953348, Windows x64 only.** Other executable builds are refused. See [COMPATIBILITY.md](COMPATIBILITY.md) for the exact fingerprint.

## Download

**[Open the published v5.0.0-beta.1 release](https://github.com/SDTarnauceanu/SovRepTrainer/releases/tag/v5.0.0-beta.1)**

- **[Download CustomsTrainer-v5.exe](https://github.com/SDTarnauceanu/SovRepTrainer/releases/download/v5.0.0-beta.1/CustomsTrainer-v5.exe)**
- [Download SHA256SUMS.txt](https://github.com/SDTarnauceanu/SovRepTrainer/releases/download/v5.0.0-beta.1/SHA256SUMS.txt)

This is a published **beta release**. Native self-tests passed; some v5 controls still need testing in a loaded game map. It supports Steam game version **1.2.0.9, build 26953348 only**.

The standalone executable includes its C++ runtime. Source and build steps are below.

Run it from a folder you can write to. It creates a local log beside itself. To use `--verify-game`, put that folder directly inside the game directory so `SOVIET64.exe` is one directory above the trainer. Normal attachment locates the running game's executable automatically and works from any folder.

Use these keys while the game is the active window:

| Hotkey | Action |
| --- | --- |
| F6 | Finish all research projects currently assigned to a university |
| Ctrl+F6 | Toggle export/selling prices between normal and x5 |
| F7 | Add 1,000,000 rubles to the republic's balance |
| Ctrl+F7 | Add 1,000,000 USD to the republic's balance |
| F8 | Add 500 normal foreign workers at each customs house |
| Ctrl+F8 | Add 500 university-educated foreign workers at each customs house |
| Alt+F8 | Add 500 tourists at each customs house |
| Shift+F8 | Toggle automatic worker refill at every customs house |
| F10 | Move the calendar forward one month |
| Ctrl+F10 | Move the calendar back one month |

## Start

1. Close the old trainer, then open `CustomsTrainer-v5.exe` and keep its window open. If the old trainer was ended through Task Manager rather than closed normally, restart the game before attaching v5.
2. Launch the game normally through Steam, or click **Launch game** in the trainer.
3. Load your map and let the simulation run briefly. The trainer should show **Ready** and a customs-house count.
4. Return to the game and use the key for the action you want. Hold Ctrl or Alt before pressing the function key. If the game is paused, resume it so queued actions can apply.

The added people wait for pickup at customs; they are not permanent residents. Normal game rules still apply, including people leaving customs. Normal generation continues. Each action has its own queue, so requests do not overwrite one another. Holding a function key does not repeat it, and changing modifiers while holding a function key does not trigger another action. Shift+F8 toggles worker refill. Other Shift-modified keys and Ctrl+Alt combinations are ignored; Alt+F6, Alt+F7, and Alt+F10 are also ignored.

## Calendar and worker refill

**F10** changes the calendar to the same day of the next month. **Ctrl+F10** changes it to the same day of the previous month. November 15 becomes December 15 or October 15. Year boundaries work in both directions. If the target month is shorter, it uses its last valid day: January 31 becomes February 28. This follows the game's fixed 365-day calendar; February has 28 days even in leap years. Supported year range: 1800-2999.

These keys change the calendar date only. They do not run a month's simulation or undo buildings, spending, population changes, research, or other events. Time of day and elapsed simulation time are left alone. Date-based game systems will see the changed date on their next normal update. Queued presses retain their order, including while paused. For example, January 31 -> February 28 -> January 28. Resume the simulation to apply queued changes.

**Shift+F8** turns automatic worker refill on or off. The **Worker refill** checkbox does the same thing. It starts **off**. While enabled, each customs update checks its waiting workers separately:

- Fewer than 100 normal workers: add another 500 normal workers.
- Fewer than 100 university-educated workers: add another 500 educated workers.
- Exactly 100 or more in a group: leave that group alone.

For example, 99 normal workers become 599. Educated workers are checked independently. Tourists, workers without basic education, and people whose waiting location is elsewhere are excluded. The trainer uses the game's foreign-worker creation path and sets the new workers to basic or university education as needed. Existing people stay unchanged. Refill does not prevent departures or pickup; it adds replacement batches on later customs updates. It stops while the game is paused and resumes with the simulation. Turning it off or closing the trainer stops new refill batches. It does not remove people already added.

## Research and export prices

**F6** finishes every unfinished project that currently has an assigned university, regardless of research category. It includes projects selected at 0% progress. It leaves idle projects and partially researched projects without an assigned university unchanged. One press applies once for the republic, rather than once at each customs house. It invokes the game's completion notification, updates progress and assignment, then refreshes research unlocks and the interface. There is also a **Finish active research** button in the trainer.

**Ctrl+F6** toggles export/selling prices between normal and **x5**. The **Export prices x5** checkbox does the same thing. This option starts **off** when you open the trainer. Positive and negative prices keep their sign: 5 becomes 25, and -5 becomes -25. This applies to both currencies and includes negative selling/disposal prices. **Buying/import prices stay unchanged.**

Repeated game updates do not multiply an already adjusted price again. When the economy publishes fresh selling quotes, the trainer scales the new values once. Turning the option off, or closing the trainer normally, restores the most recent normal quotes. Close the trainer normally before replacing it. Queued actions and price changes wait for a game update if the simulation is paused; closing the trainer can also restore prices while the game is paused.

Each money press adds exactly 1,000,000 to the selected currency's existing balance. This happens once for the whole republic, regardless of the number of customs houses. The other currency stays unchanged. Negative balances and fractional amounts are preserved when adding the million. The trainer displays the two balances and successful million-credit counts separately. Like the people actions, money actions wait for a customs update when the simulation is paused.

Educated batches set the university education level only on the new foreign workers created by that batch. Existing normal workers remain unchanged. Tourists use the game's own tourist-creation path. The trainer shows separate creation totals for all three groups and an education-error count, which should remain zero.

Close the trainer to stop new additions. Workers already added remain subject to the game's normal rules. For a different save/map, close and reopen the trainer after loading and let the simulation run briefly again, so its house list starts fresh.

## Supported game

- Windows x64, `SOVIET64.exe`.
- Steam game version **1.2.0.9**, build **26953348**.
- Executable SHA-256: `3eb4649c01c6a4e01f86ace3bd8135d6359ec3774cf93e17ab69c0f1b65e6d28`.

No TesmioLoader, Republic Mod Loader, Cheat Engine, DLL installation, or extra runtime is required. The trainer attaches to the running game and changes memory only. It does not edit the game executable or save files on disk. Saving your game after using F8 can preserve the resulting game state.

An unsupported executable or already-modified target function is refused before attaching. A future game update may require updating this trainer. The source is included so it can be maintained without depending on a third-party loader.

## Validation

The public release was rebuilt from the included source on December 12, 2026. Its native self-test passed, including the 730 calendar transitions and the worker-refill, research, export-price and money checks. The fresh executable's verification mode accepted a copy of the supported game executable and rejected a copy with one byte changed. These checks do not attach to or change a live game.

The installed executable fingerprint was verified. An earlier trainer version attached to the supported game successfully. V5 calendar and worker-refill behavior has been tested with native mocks, not yet in a loaded game map.

The v5 native self-test covers the previous people, education, tourist, money, input, and restoration cases. New cases check completion of three active research projects (including 0%) without finishing an idle project, no repeat across four customs houses, proper notification/unlock/UI callback arguments, no-active-project behavior, and a newly selected project requiring a new press. Price tests check positive/negative/zero quotes in both currencies, unchanged import quotes, repeated updates without compounding, new economy quotes, resource-vector relocation, an added resource, restoring normal prices on toggle-off, and restoring prices when closing while paused. The tests execute the actual x64 hook through a mock game function and mimic the game's record/vector layouts.

V5 also checks every day of a 365-day year in both directions (730 transitions), month-end clamping, forward/backward year rollover, bounds, invalid date commands, request acknowledgment, ordered opposite-direction requests, and unchanged time/funds. Worker-refill cases check a newly discovered customs house, exactly 100 workers, a fall to 99, independent education groups, repeated updates without extra batches, excluded passenger types, and disabling the toggle. The new hotkey paths are checked too.

A further stress test changes the export switch 10,000 times while native game-update hooks run, then checks restoration after the switch is turned off. Each price pass snapshots the requested switch state so a mid-update toggle cannot leave part of that pass using the opposite setting.

Normal-worker creation was confirmed with the original F8 trainer. The new research and export-price controls have not yet been checked in a loaded game map.

## Rebuild

With Visual Studio C++ desktop tools and a Windows SDK installed, run `source/build.ps1` in PowerShell. The output is a standalone `CustomsTrainer-v5.exe` with a static C++ runtime.

Run `CustomsTrainer-v5.exe --self-test` to repeat the native checks. It writes the result to `CustomsTrainer.log` and exits with code 0 on success. `--verify-game` checks the game executable one directory above the trainer folder.

The public package excludes local logs, game files, save files, object files and debug symbols. See [PRIVACY.md](PRIVACY.md) for the packaging scope.

## Implementation notes

For this verified build, the customs tick is at RVA `0x19E190`; the citizen creation function is at RVA `0x864B80`. The dispatcher at RVA `0x156C49` calls that tick only for descriptor type `0x14` (customs house). The game's own foreign-worker call supplies arguments `(game, customs, false, false, false, true)`; the tourist call supplies `(game, customs, false, false, false, false)`.

The creation function appends the new citizen pointer to the vector at customs `+0xBC0`, with its end pointer at `+0xBC8`. For educated batches, the trainer checks that this vector grew by exactly one pointer and that the new citizen's foreign-worker field at `+0x748` is nonzero, then sets its education float at `+0xA8` to `2.0`. It does not rely on the creation function returning a citizen pointer. A failed check increments the education-error count instead of changing an existing citizen.

Money uses the two adjacent double-precision game balances at `game+0x5A8` (USD) and `game+0x5B0` (rubles). Currency identity was confirmed against the English game text: string `0xEA80` is "Add USD" and its button adds the `1,000,000.0` constant at RVA `0x35B1CE`; string `0xEA81` is "Add RUB" and its button adds that constant at RVA `0x35B264`. The trainer maps F7 to the ruble field and Ctrl+F7 to the USD field. V3 runs the addition under the existing game-thread lock, with independent global request/done counters so it is not repeated at each customs house. Non-finite balances are left unchanged and counted as money errors.

The trainer checks the executable's full hash, PE stamp, image size, and both function prologues. It installs a guarded 15-byte entry detour and invokes worker creation on the thread already updating that customs house. Thread instruction pointers are checked while installing/restoring the detour. Runtime allocations are deliberately retained until the game exits on detach, so outstanding game calls cannot return into freed code. The fixed registry holds up to 1,024 customs-house pointers per attachment.

### Research implementation

The game research vector is at `game+0x11818`, with end at `+0x11820` and stride `0x138`. Progress is the normalized float at record `+0x120`; the owning university pointer is at `+0x128`. The native university tick completes research at RVA `0x1972DB`: it calls the notification routine at `0x4F0310`, sets progress to 1, clears the university pointer, invokes unlock refresh at `0x315120`, and refreshes UI event 4 through `0x53860` using `game+0xD450`. V4 follows that path for the active unfinished records and validates the called routines' prologues before attaching.

### Export implementation

The resource vector is at `game+0xC350`, end at `+0xC358`, stride `0x380`. Native price calculation at RVAs `0x2C6285` through `0x2C6330` creates cached selling quotes at resource `+0x60/+0x64` and buying quotes at `+0x58/+0x5C`. V4 changes only the cached selling pair after calculation. It does not change the buying pair, production-price inputs, or market coefficients, and therefore does not feed the x5 values through the game's sell/buy ordering step.

Per-resource snapshots retain the original and last adjusted selling quotes, keyed by vector slot and resource name. A quote equal to the trainer's last write is not multiplied again. A fresh quote is captured and scaled once. Names are checked across vector relocation or replacement, and restoration writes only to matching live records whose current quote still equals the trainer's last write. Limits of 1,024 resources and research records, vector-length checks, and finite-number checks guard the additional memory walks. Normal detach disables requests, waits for the hook lock, restores matching live export quotes with game threads paused, and restores the original customs function.

### Calendar and refill implementation

The calendar fields are the adjacent 32-bit integers at `game+0x5B8` (zero-based day of year) and `game+0x5BC` (year). The native daily update at RVA `0x353955` increments the day, rolls over at 365 and then increments the year; native calendar conversion at `0x353FA0`/`0x354050` uses month lengths 31,28,31,30,31,30,31,31,30,31,30,31. V5 changes only the two calendar fields, on the existing game-thread hook, preserving the neighboring simulation counters and day-progress float. A one-command mailbox plus a host queue preserves press order and consumes each request once for the republic.

Worker refill scans the customs waiting-pointer vector. Each candidate must have a nonzero foreign-worker flag at `+0x748`, no tourist flag at `+0x71C`, and a current waiting-location pointer at `+0x58` matching that customs house. Finite education values at `+0xA8` from 1 up to 2 count as normal workers; 2 or higher count as university workers. The vector must be aligned, ordered, and contain no more than 100,000 pointers. Each eligible low group receives one batch of 500 per customs update. New basic workers have education set to 1; new university workers to 2. The same append/foreign-flag checks guard both writes. Existing manual hotkeys retain their behavior.
