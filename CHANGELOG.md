# Change Log

## v1.1.0 - 2026-12-21

### Added

- **`rg_command_utils.inc`:** Admin command permission validation (`RG_CanUseAdminCommand`) and ConVar-backed command
  override synchronization (`RG_SyncCommandOverride`) that preserves explicit entries in `admin_overrides.cfg`.
- **`rg_trace_utils.inc`:** Reusable eye-ray world-surface raycasting (`RG_GetClientAimPosition`) and non-player entity
  trace filtering (`RG_TraceEntityFilterWorld`) with deterministic `Handle` cleanup.
- **`rg_vector_utils.inc`:** Non-mutating `"X Y Z"` string and ConVar 3D vector parsers (`RG_StringToVector` and
  `RG_ParseVectorConVar`) with delimiter normalization and exact `StringToFloatEx()` validation.

### Fixed

- **Split-Language Translation Validation:** Updated `scripts/validate_translations.py` to support split-language
  translation subdirectories (`translations/<lang>/<name>.phrases.txt`) in addition to root `.phrases.txt` files.

## v1.0.0 - 2026-12-21

### Added

- **`rg_utf8.inc`:** Shared UTF-8 boundary trimming (`RG_Utf8_TrimIncomplete`), clamped copying (`RG_Utf8_CopyClamped`),
  and ASCII/Unicode C1/line-separator/Bidi control neutralization (`RG_Utf8_NeutralizeControls`).
- **`rg_client_cache.inc`:** Reusable `RG_ClientCache` `enum struct` for per-slot `SteamID64`, bot status, and display
  name caching across mid-disconnect events, plus fail-closed `RG_ParseAdminFlags()`.
- **`rg_deferred_errors.inc`:** Reusable `RG_DeferredErrorQueue` `enum struct` for bounded re-entrancy-safe `LogError()`
  deferral inside SourceMod forwards.
- **`rg_daily_logger.inc`:** Reusable `DailyLogger` `enum struct` for daily `LYYYYMMDD.log` rotation, buffered disk
  writes, `0700` directory creation confined under `addons/sourcemod/logs/`, retention cleanup, and mid-line timestamp
  anti-spoofing.
- **`rg_discord_webhook.inc`:** Reusable Discord webhook JSON payload builder and async HTTP `POST`/`PATCH` helpers
  (`ripext`) with single-pass Markdown escaping, Discord API field/character limits, `<@&role>` mention delivery,
  Snowflake validation, and SSRF origin pinning.
- **CI, Documentation & Tooling:** Standardized header layout under `src/scripting/include/rg_*.inc`, added
  `./scripts/build.sh`, `scripts/lint_sourcepawn.py`, `scripts/validate_translations.py`, GitHub Actions verification,
  Doxygen enforcement (`Doxyfile`), and repository templates.
