# Security Policy

## Supported Versions

Only the `main` branch and latest tagged release of `rg-sourcemod-libraries` receive security patches.

| Branch / Release | Supported |
| :--- | :--- |
| `main` (v1.0.x) | Yes |
| Legacy `addons/` layout | No |

## Reporting a Vulnerability

Please do not disclose security vulnerabilities in public GitHub issues or pull requests.

Report security issues privately via GitHub Private Vulnerability Reporting on the Security tab of `Radioactive-Gaming/rg-sourcemod-libraries`, or contact the maintainers directly before public disclosure.

### Include in Your Report
- Affected `.inc` file(s) and SourceMod 1.12 compiler/server version.
- Description of the vulnerability (such as log injection, path traversal, SSRF, URL/Snowflake validation bypass, or UTF-8 truncation) and its impact.
- Reproduction steps or proof-of-concept input.

## Trust Boundaries & Assumptions
- **Untrusted Inputs:** Player names, chat/command payloads, and raw ConVar strings passed into `daily_logger.inc` or `discord_webhook.inc` are treated as untrusted.
- **Filesystem Confinement:** `daily_logger.inc` restricts all directory creation, log writes, and expired file sweeps strictly to `LYYYYMMDD.log` files inside subdirectories of `addons/sourcemod/logs/`.
- **Webhook Lockdown:** `discord_webhook.inc` enforces `https://` URLs, clamps Discord API field bounds on valid UTF-8 boundaries, escapes Markdown metacharacters, and locks `allowed_mentions` to a single validated numeric role Snowflake ID.
