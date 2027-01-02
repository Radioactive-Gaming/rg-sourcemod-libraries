# RG SourceMod Libraries (`rg-sourcemod-libraries`)

Shared, 64-bit compliant SourceMod 1.12 include libraries maintained by Radioactive Gaming. All headers use the `rg_*`
filename prefix to avoid collisions with third-party SourceMod libraries.

## Included Libraries (`src/scripting/include/`)

- **[`rg_daily_logger.inc`](https://raw.githubusercontent.com/Radioactive-Gaming/rg-sourcemod-libraries/refs/heads/main/src/scripting/include/rg_daily_logger.inc):** Daily rotating `LYYYYMMDD.log` file logger (`DailyLogger` `enum struct`) featuring buffered
  I/O, midnight rollover, retention cleanup across active and prior directories, strict `addons/sourcemod/logs/` path
  confinement, and log-injection neutralization.
- **[`rg_discord_webhook.inc`](https://raw.githubusercontent.com/Radioactive-Gaming/rg-sourcemod-libraries/refs/heads/main/src/scripting/include/rg_discord_webhook.inc):** Discord Webhook embed builder and async `POST` / `PATCH` dispatcher built on `ripext`,
  featuring single-pass Markdown escaping, Discord API limit enforcement (`25` fields, `6000`-char combined embed
  budget), `allowed_mentions` lockdown, numeric Snowflake ID validation, and strict `https://` origin pinning
  (`CWE-918`).
- **[`rg_client_cache.inc`](https://raw.githubusercontent.com/Radioactive-Gaming/rg-sourcemod-libraries/refs/heads/main/src/scripting/include/rg_client_cache.inc):** Per-slot `SteamID64`, Steam validation state, bot flag, and display name cache
  (`RG_ClientCache` `enum struct`) plus fail-closed admin flag parsing (`RG_ParseAdminFlags`).
- **[`rg_deferred_errors.inc`](https://raw.githubusercontent.com/Radioactive-Gaming/rg-sourcemod-libraries/refs/heads/main/src/scripting/include/rg_deferred_errors.inc):** Bounded re-entrancy-safe `LogError()` queue (`RG_DeferredErrorQueue` `enum struct`) for
  SourceMod forwards where immediate error logging could trigger recursive callbacks.
- **[`rg_utf8.inc`](https://raw.githubusercontent.com/Radioactive-Gaming/rg-sourcemod-libraries/refs/heads/main/src/scripting/include/rg_utf8.inc):** Shared UTF-8 boundary trimming (`RG_Utf8_TrimIncomplete`), bounded UTF-8 string copying
  (`RG_Utf8_CopyClamped`), and Unicode control/Bidi neutralization (`RG_Utf8_NeutralizeControls`).
- **[`rg_command_utils.inc`](https://raw.githubusercontent.com/Radioactive-Gaming/rg-sourcemod-libraries/refs/heads/main/src/scripting/include/rg_command_utils.inc):** Admin command permission validation (`RG_CanUseAdminCommand`) and ConVar-backed command override synchronization (`RG_SyncCommandOverride`).
- **[`rg_trace_utils.inc`](https://raw.githubusercontent.com/Radioactive-Gaming/rg-sourcemod-libraries/refs/heads/main/src/scripting/include/rg_trace_utils.inc):** Reusable crosshair world-surface raycasting (`RG_GetClientAimPosition`) and non-player entity trace filtering (`RG_TraceEntityFilterWorld`).
- **[`rg_vector_utils.inc`](https://raw.githubusercontent.com/Radioactive-Gaming/rg-sourcemod-libraries/refs/heads/main/src/scripting/include/rg_vector_utils.inc):** Non-mutating `"X Y Z"` string and ConVar 3D vector parsers (`RG_StringToVector`, `RG_ParseVectorConVar`).


## Requirements

- **SourceMod:** 1.12 or newer (`spcomp64` 64-bit compiler)
- **Extensions:** `ripext` (REST in Pawn — required when including `rg_discord_webhook.inc`)

## Usage in Plugins

1. Copy or vendor `src/scripting/include/rg_*.inc` into your plugin's `src/scripting/include/` directory (or pass
   `-i/path/to/rg-sourcemod-libraries/src/scripting/include` to `spcomp64`).
2. Include the desired libraries in your `.sp` file:
   ```sourcepawn
   #pragma semicolon 1
   #pragma newdecls required

   #include <sourcemod>
   #include <rg_client_cache>
   #include <rg_daily_logger>
   #include <rg_deferred_errors>
   #include <rg_discord_webhook>
   #include <rg_utf8>
   ```

## Local Verification

Run `./scripts/build.sh` on a 64-bit GNU/Linux build host to verify Unix `LF` line endings, lint SourcePawn 1.12
compliance, generate Doxygen HTML documentation, and smoke-compile every header with
`spcomp64 --require-semicolons -O2 -E`:

```bash
./scripts/build.sh --spcomp64 /path/to/sourcemod/scripting/spcomp64
```
