# RG SourceMod Libraries (`rg-sourcemod-libraries`)

Shared, 64-bit compliant SourceMod 1.12 include libraries maintained by Radioactive Gaming.

## Included Libraries (`src/scripting/include/`)

- **`daily_logger.inc`:** Daily rotating `LYYYYMMDD.log` file logger (`DailyLogger` `enum struct`) featuring buffered I/O, midnight rollover, retention cleanup across active and prior directories, strict `addons/sourcemod/logs/` path confinement, UTF-8 boundary preservation, and log-injection neutralization (ASCII controls, Unicode C1/line separators, and forged mid-line timestamps).
- **`discord_webhook.inc`:** Discord Webhook embed builder and async `POST` / `PATCH` dispatcher built on `ripext`, featuring Markdown escaping, UTF-8 length clamping for all Discord embed fields, `allowed_mentions` lockdown, numeric Snowflake ID validation, and strict `https://` URL checks.

## Requirements

- **SourceMod:** 1.12 or newer (`spcomp64` 64-bit compiler)
- **Extensions:** `ripext` (REST in Pawn — required when including `discord_webhook.inc`)

## Usage in Plugins

1. Copy or vendor `src/scripting/include/*.inc` into your plugin's `src/scripting/include/` directory (or pass `-i/path/to/rg-sourcemod-libraries/src/scripting/include` to `spcomp64`).
2. Include the desired library in your `.sp` file:
   ```sourcepawn
   #pragma semicolon 1
   #pragma newdecls required

   #include <sourcemod>
   #include <daily_logger>
   #include <discord_webhook>
   ```

## Local Verification

Run `./scripts/build.sh` on a 64-bit GNU/Linux build host to verify Unix `LF` line endings, smoke-compile every header with `spcomp64 --require-semicolons -O2 -E`, and generate Doxygen HTML documentation:

```bash
./scripts/build.sh --spcomp64 /path/to/sourcemod/scripting/spcomp64
```
