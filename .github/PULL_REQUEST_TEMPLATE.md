## Summary

> Provide a clear, concise summary of what this pull request changes and why.

## Changes

> List key library API, validation, bug-fix, or documentation updates.

## Verification

> Describe how you compiled and tested these changes (SourceMod 1.12, `spcomp64`, consuming plugins).

- [ ] Compiled cleanly with `spcomp64 --require-semicolons -O2 -E` (SourceMod 1.12 / SourcePawn 1.12) with zero warnings
  or errors.
- [ ] Generated documentation cleanly with `doxygen Doxyfile` without warnings.
- [ ] Verified behavior in a consuming plugin on a 64-bit Source dedicated server.

## Compliance Checklist

- [ ] Code is fully compliant with SourceMod 1.12 and SourcePawn 1.12 standards.
- [ ] Code is 64-bit compliant.
- [ ] All modified and added files use **Unix line endings (`LF`)**.
- [ ] All SourcePawn headers and functions are fully **Doxygen commented**.
- [ ] No global variables are referenced inside `enum struct` member functions.
- [ ] `README.md` and `CHANGELOG.md` are updated if public library APIs or behaviors changed.
