# Change Log

## v1.0.0 - 2026-12-21

### Added
- **`daily_logger.inc`:** Reusable `DailyLogger` `enum struct` for daily `LYYYYMMDD.log` rotation, buffered disk writes, `0700` directory creation confined under `addons/sourcemod/logs/`, retention cleanup across active and historical directories, UTF-8 boundary preservation, and ASCII/Unicode newline plus mid-line timestamp anti-spoofing.
- **`discord_webhook.inc`:** Reusable Discord webhook JSON payload builder and async HTTP `POST`/`PATCH` helpers (`ripext`) with Markdown escaping, UTF-8 boundary clamping to Discord API limits, `allowed_mentions` lockdown, numeric Snowflake validation, and strict `https://` URL enforcement.
- **CI, Documentation & Tooling:** Standardized header layout under `src/scripting/include/`, added `./scripts/build.sh`, GitHub Actions `spcomp64` verification, Doxygen enforcement (`Doxyfile`), and repository templates.
