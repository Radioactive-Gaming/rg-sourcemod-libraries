# Contributing to RG SourceMod Libraries

Thank you for contributing to Radioactive Gaming's shared SourceMod 1.12 include libraries. Follow the rules below so
every header stays 64-bit clean, portable across Source Engine titles, and safe for downstream plugins.

## Directory Structure

- `src/scripting/include/` — Shared SourcePawn 1.12 include headers (`*.inc`).
- `scripts/` — Local verification and build scripts (`build.sh`).
- `Doxyfile` — Doxygen configuration enforcing strict docblock validation.
- `.github/` — GitHub Actions CI workflows, issue templates, and pull request templates.

## Engineering Rules

1. **SourceMod & SourcePawn 1.12 (64-Bit) Compliance:**
    - Every header must compile cleanly under `#pragma semicolon 1` and `#pragma newdecls required`.
    - Verify all changes locally with `./scripts/build.sh` (which runs `spcomp64 --require-semicolons -O2 -E` and
      `doxygen Doxyfile`).
    - Do not depend on closed-source Valve Source Engine libraries.
2. **Encapsulation (`enum struct`):**
    - Never reference global variables or global helper functions inside `enum struct` member functions. Pass required
      state explicitly via method arguments or struct fields.
3. **Documentation & Line Endings:**
    - Document every file, `enum struct`, field, and `stock` function with Doxygen (`/** ... */`) docblocks and inline
      comments explaining why safety checks exist.
    - All tracked text files must use Unix `LF` line endings.

## Pull Request Workflow

1. Branch from `main` and keep each commit atomic using Conventional Commits (`feat:`, `fix:`, `docs:`, `refactor:`,
   `ci:`, `chore:`).
2. Update `README.md` and `CHANGELOG.md` whenever public library signatures or behaviors change.
3. Complete all checklist items in `.github/PULL_REQUEST_TEMPLATE.md` before opening a pull request.
