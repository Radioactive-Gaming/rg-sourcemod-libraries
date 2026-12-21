#!/usr/bin/env bash
# GNU/Linux build and verification script for RG SourceMod Libraries (SourceMod 1.12 64-bit).
# Validates Unix LF line endings, smoke-compiles all src/scripting/include/*.inc headers with
# spcomp64 (--require-semicolons -O2 -E), and builds Doxygen HTML documentation.

set -euo pipefail

SPCOMP64_PATH="${SPCOMP64:-}"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --spcomp64)
            if [[ $# -lt 2 || -z "$2" ]]; then
                echo "Error: --spcomp64 requires a path argument." >&2
                exit 1
            fi
            SPCOMP64_PATH="$2"
            shift 2
            ;;
        -h|--help)
            echo "Usage: $0 [--spcomp64 /path/to/sourcemod/scripting/spcomp64]"
            exit 0
            ;;
        *)
            echo "Error: Unknown argument '$1'." >&2
            exit 1
            ;;
    esac
done

# 1. Verify strict Unix LF line endings across tracked project files.
if grep -rnI $'\r' src/ scripts/ .github/ Doxyfile .editorconfig .gitattributes .gitignore 2>/dev/null; then
    echo "Error: Windows CRLF line endings detected. Convert all files to Unix LF." >&2
    exit 1
fi

# Audit SourcePawn 1.12 compliance, Doxygen comments, and enum struct isolation.
if [[ -f "scripts/lint_sourcepawn.py" ]]; then
    python3 scripts/lint_sourcepawn.py src/scripting
fi

if [[ -d "src/translations" ]] && [[ -f "scripts/validate_translations.py" ]]; then
    python3 scripts/validate_translations.py src/translations
fi

# 2. Locate spcomp64 compiler and SourceMod 1.12 include directory.
if [[ -z "${SPCOMP64_PATH}" ]]; then
    if command -v spcomp64 >/dev/null 2>&1; then
        SPCOMP64_PATH="$(command -v spcomp64)"
    elif [[ -x "/opt/sourcemod/scripting/spcomp64" ]]; then
        SPCOMP64_PATH="/opt/sourcemod/scripting/spcomp64"
    elif [[ -x ".cache/sourcemod/addons/sourcemod/scripting/spcomp64" ]]; then
        SPCOMP64_PATH=".cache/sourcemod/addons/sourcemod/scripting/spcomp64"
    else
        echo "Error: spcomp64 not found. Pass --spcomp64 /path/to/spcomp64 or set SPCOMP64." >&2
        exit 1
    fi
fi

if [[ ! -x "${SPCOMP64_PATH}" ]]; then
    echo "Error: spcomp64 at '${SPCOMP64_PATH}' is not executable." >&2
    exit 1
fi

SM_SCRIPTING_DIR="$(cd "$(dirname "${SPCOMP64_PATH}")" && pwd)"
SM_INC_DIR="${SM_SCRIPTING_DIR}/include"

if [[ ! -d "${SM_INC_DIR}" ]]; then
    echo "Error: SourceMod include directory not found at '${SM_INC_DIR}'." >&2
    exit 1
fi

# 3. Generate a temporary smoke-test .sp harness including every header in src/scripting/include/.
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "${TMP_DIR}"' EXIT

mkdir -p "${TMP_DIR}/include"

# Provide a self-contained ripext.inc signature stub if ripext is not installed in SM_INC_DIR.
if [[ ! -f "${SM_INC_DIR}/ripext.inc" ]]; then
    cat << 'RIPEXT_EOF' > "${TMP_DIR}/include/ripext.inc"
#if defined _ripext_included
 #endinput
#endif
#define _ripext_included

enum HTTPStatus
{
    HTTPStatus_OK = 200
};

methodmap JSONArray < Handle
{
    public native JSONArray();
    public native void Push(Handle value);
    public native void PushString(const char[] value);
}

methodmap JSONObject < Handle
{
    public native JSONObject();
    public native void Set(const char[] key, Handle value);
    public native void SetString(const char[] key, const char[] value);
    public native void SetInt(const char[] key, int value);
    public native void SetBool(const char[] key, bool value);
}

methodmap HTTPResponse < Handle
{
    property HTTPStatus Status {
        public native get();
    }
}

typeset HTTPRequestCallback
{
    function void (HTTPResponse response, any value);
    function void (HTTPResponse response, any value, const char[] error);
};

methodmap HTTPRequest < Handle
{
    public native HTTPRequest(const char[] url);
    public native void Post(Handle data, HTTPRequestCallback callback, any value = 0);
    public native void Patch(Handle data, HTTPRequestCallback callback, any value = 0);
}
RIPEXT_EOF
fi

TEST_SP="${TMP_DIR}/verify_libraries.sp"
cat << 'SP_HEADER' > "${TEST_SP}"
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
SP_HEADER

INC_COUNT=0
while IFS= read -r -d '' inc_file; do
    rel_inc="${inc_file#src/scripting/include/}"
    echo "#include <${rel_inc%.inc}>" >> "${TEST_SP}"
    INC_COUNT=$((INC_COUNT + 1))
done < <(find src/scripting/include -type f -name '*.inc' -print0 | sort -z)

if [[ "${INC_COUNT}" -eq 0 ]]; then
    echo "Error: No .inc files found in src/scripting/include." >&2
    exit 1
fi

cat << 'SP_FOOTER' >> "${TEST_SP}"

public void OnPluginStart()
{
}
SP_FOOTER

mkdir -p build
OUT_SMX="build/verify_libraries.smx"

echo "Compiling ${INC_COUNT} shared library header(s) with spcomp64..."
"${SPCOMP64_PATH}" \
    "${TEST_SP}" \
    "-isrc/scripting/include" \
    "-i${TMP_DIR}/include" \
    "-i${SM_INC_DIR}" \
    --require-semicolons \
    -O2 \
    -E \
    -o"${OUT_SMX}"

if [[ ! -s "${OUT_SMX}" ]] || [[ "$(od -An -tx1 -N4 "${OUT_SMX}" | tr -d ' \n')" != "46465053" ]]; then
    echo "Error: Invalid or empty SMX binary produced at ${OUT_SMX}." >&2
    exit 1
fi

# 4. Verify Doxygen documentation builds cleanly if doxygen is installed.
if command -v doxygen >/dev/null 2>&1; then
    echo "Generating Doxygen HTML documentation..."
    doxygen Doxyfile
    if [[ ! -s "build/docs/html/index.html" ]]; then
        echo "Error: Doxygen failed to generate build/docs/html/index.html." >&2
        exit 1
    fi
else
    echo "Warning: doxygen not installed; skipping documentation build check."
fi

echo "Verification succeeded for ${INC_COUNT} library header(s)."
