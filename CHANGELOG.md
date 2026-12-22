# Change Log

## v1.1.0 - 2026-12-21

### Added

- **`rg_command_utils.inc`:** Makes checking admin command permissions easy (`RG_CanUseAdminCommand`) and keeps
  ConVar-configured command flags in sync (`RG_SyncCommandOverride`) without overwriting custom server settings in
  `admin_overrides.cfg`.
- **`rg_trace_utils.inc`:** Adds reusable crosshair surface raycasting (`RG_GetClientAimPosition`) and world-only
  entity filtering (`RG_TraceEntityFilterWorld`) that automatically cleans up trace handles.
- **`rg_vector_utils.inc`:** Safely parses `"X Y Z"` coordinate strings and ConVars (`RG_StringToVector` and
  `RG_ParseVectorConVar`) without modifying your existing data if the input is invalid.

### Fixed

- **Multi-Language Translation Validation:** Updated `scripts/validate_translations.py` so translation files organized
  into per-language subfolders (`translations/<lang>/<name>.phrases.txt`) validate cleanly alongside single-file
  translations.

## v1.0.0 - 2026-12-21

### Added

- **`rg_utf8.inc`:** Safely copies and trims multi-byte UTF-8 text without cutting characters in half (`RG_Utf8_CopyClamped`
  and `RG_Utf8_TrimIncomplete`), and strips hidden control or text-reversal characters (`RG_Utf8_NeutralizeControls`).
- **`rg_client_cache.inc`:** Caches each player's `SteamID64`, bot status, and display name (`RG_ClientCache`) so plugins
  still have accurate player details during disconnects, and safely parses admin flag ConVars (`RG_ParseAdminFlags`).
- **`rg_deferred_errors.inc`:** Queues error messages safely (`RG_DeferredErrorQueue`) when a plugin cannot call
  `LogError()` directly inside sensitive SourceMod hooks without causing infinite loops.
- **`rg_daily_logger.inc`:** Handles daily `LYYYYMMDD.log` log rotation (`DailyLogger`), buffered disk writes, automatic
  cleanup of old log files, secure folder creation inside `addons/sourcemod/logs/`, and protection against forged log lines.
- **`rg_discord_webhook.inc`:** Builds and sends Discord webhook embeds asynchronously via `ripext` with automatic
  Markdown escaping, Discord character-limit protection, safe `<@&role>` pings, ID validation, and strict Discord URL checks.
- **Build, Validation & Documentation Tooling:** Standardized include layout under `src/scripting/include/rg_*.inc`,
  one-command local builds (`./scripts/build.sh`), SourcePawn and translation validators, GitHub Actions CI checks,
  Doxygen documentation (`Doxyfile`), and repository templates.
