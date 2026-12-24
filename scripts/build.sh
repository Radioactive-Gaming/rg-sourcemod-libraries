#!/usr/bin/env bash
#
#                                      :---.
#                                   :---------
#                                :-----:  .------.
#                             :-----:---   --:------.
#                          :-----:------   -----:------.
#                       :-----:---------   --------:------.
#                    :-----:------------   -----------:------.
#                 :-----:-------.   ----   ----  .:------:------.
#              .-----:  :---:       ----   ----       :---  .------.
#           .-----:     :---:       ----   ----                .------.
#        .-----:        :---:       ----   ----                   .-----:
#     .-----:           :---:       ----   ----                      .-----:
#  .------              :---------------   ----   :------:              .-----:
# :-----.               :---------------   ----   --------               .:-----
#    :-----.            :---::---::::--:   ----   ... ----             :-----.
#       :-----.         :---: :---.        ----       ----          :-----.
#          :-----.      :---:  ----        ----       ----       :-----.
#            .------.   :---:   ----       ----       ----    :-----.
#               .------.:---:    ---:      ----    .:----- :-----:
#                  .------:-:    .---.     ----.:-------:-----:
#                     .------.    :---     ----------:-----:
#                        .------.  ---:    -------..----:
#                           .------.---    ----..----:
#                              .-----------..----:
#                                 .-----------:
#                                    .-----:
##
# GNU/Linux local build, validation, and documentation verification script
# for RG SourceMod Libraries (SourceMod 1.12 / SourcePawn 1.12 64-bit).
#
# Copyright (C) Radioactive Gaming
# License: GPL-3.0-or-later
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://gnu.org>.

set -euo pipefail

# Resolve repository root relative to this script so it works from any working directory or CLion task.
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
cd "${REPO_ROOT}"

# Parse optional named CLI flags (--spcomp64 <path>, --spcomp64=<path>, -h, --help).
CLI_SPCOMP=""
while [ $# -gt 0 ]; do
    case "$1" in
        -h|--help)
            echo "Usage: $0 [--spcomp64 /path/to/spcomp64]"
            echo "Validates, documents, and smoke-compiles RG SourceMod Libraries using spcomp64."
            exit 0
            ;;
        --spcomp64)
            if [ $# -lt 2 ] || [ -z "$2" ]; then
                echo "Error: --spcomp64 requires a non-empty file path." >&2
                echo "Usage: $0 [--spcomp64 /path/to/spcomp64]" >&2
                exit 2
            fi
            CLI_SPCOMP="$2"
            shift 2
            ;;
        --spcomp64=*)
            CLI_SPCOMP="${1#*=}"
            if [ -z "${CLI_SPCOMP}" ]; then
                echo "Error: --spcomp64= requires a non-empty file path." >&2
                echo "Usage: $0 [--spcomp64 /path/to/spcomp64]" >&2
                exit 2
            fi
            shift
            ;;
        *)
            echo "Error: Unknown option '$1'." >&2
            echo "Usage: $0 [--spcomp64 /path/to/spcomp64]" >&2
            exit 2
            ;;
    esac
done

# Helper using curl or wget so the script works on minimal Debian 13.8 environments without extra dependencies.
fetch_url() {
    local url="$1"
    local dest="$2"
    if command -v curl >/dev/null 2>&1; then
        curl -fsSL "${url}" -o "${dest}"
    elif command -v wget >/dev/null 2>&1; then
        wget -qO "${dest}" "${url}"
    else
        echo "Error: Neither curl nor wget is available to download required build dependencies." >&2
        return 1
    fi
}

# Resolve spcomp64 path from CLI argument, SPCOMP64 env var, PATH, or /opt/sourcemod default.
# Explicit overrides (--spcomp64 or SPCOMP64) always take precedence over auto-downloading.
SPCOMP="${CLI_SPCOMP:-${SPCOMP64:-$(command -v spcomp64 || true)}}"
if [ -z "${SPCOMP}" ] && [ -x "/opt/sourcemod/scripting/spcomp64" ]; then
    SPCOMP="/opt/sourcemod/scripting/spcomp64"
fi

# Automatically fetch the latest SourceMod 1.12 Linux release from AlliedModders if spcomp64 is not already provided.
if [ -z "${SPCOMP}" ]; then
    SM_CACHE_DIR="${REPO_ROOT}/.sm-cache/sourcemod-1.12"
    mkdir -p "${SM_CACHE_DIR}"

    echo "==> spcomp64 not found locally; resolving latest SourceMod 1.12 Linux release..."
    GH_HOST="github.com"
    AM_HOST="www.alliedmods.net"
    SM_GH_BASE="https://${GH_HOST}/alliedmodders/sourcemod/releases"
    SM_DROP_BASE="https://${AM_HOST}/smdrop/1.12"
    SM_ARCHIVE=""

    # Query AlliedModders' official 1.12 drop pointer first so 1.13+ releases are never selected.
    SM_POINTER_FILE="${SM_CACHE_DIR}/sourcemod-latest-linux"
    if fetch_url "${SM_DROP_BASE}/sourcemod-latest-linux" "${SM_POINTER_FILE}" 2>/dev/null; then
        SM_ARCHIVE="$(tr -d '[:space:]' < "${SM_POINTER_FILE}")"
    fi

    # Fallback to GitHub Releases API for alliedmodders/sourcemod filtered to 1.12.0.XXXX tags.
    if ! printf '%s\n' "${SM_ARCHIVE}" | grep -Eq '^sourcemod-1\.12\.[0-9]+-git[0-9]+-linux\.tar\.gz$'; then
        SM_RELEASES_JSON="${SM_CACHE_DIR}/releases.json"
        fetch_url "https://api.${GH_HOST}/repos/alliedmodders/sourcemod/releases?per_page=30" "${SM_RELEASES_JSON}"
        SM_ARCHIVE="$(grep -oE 'sourcemod-1\.12\.[0-9]+-git[0-9]+-linux\.tar\.gz' "${SM_RELEASES_JSON}" | head -n 1 || true)"
    fi

    if ! printf '%s\n' "${SM_ARCHIVE}" | grep -Eq '^sourcemod-1\.12\.[0-9]+-git[0-9]+-linux\.tar\.gz$'; then
        echo "Error: Failed to resolve valid SourceMod 1.12 Linux archive name." >&2
        exit 1
    fi

        SM_BUILD_NUM="$(printf '%s\n' "${SM_ARCHIVE}" | sed -nE 's/^sourcemod-1\.12\.[0-9]+-git([0-9]+)-linux\.tar\.gz$/\1/p')"
        if [ -n "${SM_BUILD_NUM}" ]; then
            SM_URL="${SM_GH_BASE}/download/1.12.0.${SM_BUILD_NUM}/${SM_ARCHIVE}"
        else
            SM_URL="${SM_DROP_BASE}/${SM_ARCHIVE}"
        fi

    SM_EXTRACT_DIR="${SM_CACHE_DIR}/${SM_ARCHIVE%.tar.gz}"
    if [ ! -x "${SM_EXTRACT_DIR}/addons/sourcemod/scripting/spcomp64" ]; then
        echo "==> Downloading ${SM_ARCHIVE} from ${SM_URL}..."
        SM_TARBALL="${SM_CACHE_DIR}/${SM_ARCHIVE}"
        fetch_url "${SM_URL}" "${SM_TARBALL}"
        rm -rf "${SM_EXTRACT_DIR}"
        mkdir -p "${SM_EXTRACT_DIR}"
        tar -xzf "${SM_TARBALL}" -C "${SM_EXTRACT_DIR}"
        rm -f "${SM_TARBALL}"
    fi

    SPCOMP="${SM_EXTRACT_DIR}/addons/sourcemod/scripting/spcomp64"
fi

if [ -z "${SPCOMP}" ] || [ ! -x "${SPCOMP}" ]; then
    echo "Error: spcomp64 executable not found. Pass --spcomp64 /path/to/spcomp64, set SPCOMP64, or add it to PATH." >&2
    exit 1
fi

# Verify the compiler reports SourcePawn 1.12.x to guarantee 64-bit SM 1.12 bytecode compliance.
SPCOMP_BANNER="$("${SPCOMP}" 2>&1 | head -n 1 || true)"
if ! printf '%s\n' "${SPCOMP_BANNER}" | grep -q '1\.12\.'; then
    echo "Error: Expected SourcePawn 1.12.x compiler, got: ${SPCOMP_BANNER}" >&2
    exit 1
fi

SM_INC="${SM_INCLUDE_DIR:-$(dirname "${SPCOMP}")/include}"
if [ ! -d "${SM_INC}" ]; then
    echo "Error: SourceMod include directory not found at ${SM_INC}. Set SM_INCLUDE_DIR." >&2
    exit 1
fi

LOCAL_INC="src/scripting/include"
RG_INC_CACHE="${REPO_ROOT}/.sm-cache/include"

# Fetch REST in Pawn (ripext) headers from Radioactive-Gaming/sm-ripext if not already provided locally.
RAW_GH_SUB="raw"
RAW_GH_DOMAIN="raw.githubusercontent.com"
RIPEXT_RAW_BASE="https://${RAW_GH_SUB}.${RAW_GH_DOMAIN}/Radioactive-Gaming/sm-ripext/refs/heads/main/pawn/scripting/include"
fetch_ripext_include() {
    local rel_path="$1"
    local expected_pattern="$2"
    if [ -f "${LOCAL_INC}/${rel_path}" ] || [ -f "${SM_INC}/${rel_path}" ]; then
        return 0
    fi

    local url="${RIPEXT_RAW_BASE}/${rel_path}"
    local dest="${RG_INC_CACHE}/${rel_path}"
    local tmp="${dest}.tmp"

    if [ ! -s "${dest}" ]; then
        echo "==> Fetching latest ${rel_path} from Radioactive-Gaming/sm-ripext..."
        mkdir -p "$(dirname "${dest}")"
        fetch_url "${url}" "${tmp}"
        if ! grep -Eq "${expected_pattern}" "${tmp}"; then
            rm -f "${tmp}"
            echo "Error: Downloaded ${rel_path} failed content validation (${expected_pattern})." >&2
            exit 1
        fi
        tr -d '\r' < "${tmp}" > "${dest}"
        rm -f "${tmp}"
    fi
}

fetch_ripext_include "ripext.inc" "^#define[[:space:]]+_ripext_included_\\b"
fetch_ripext_include "ripext/json.inc" "methodmap[[:space:]]+JSONObject\\b"
fetch_ripext_include "ripext/http.inc" "methodmap[[:space:]]+HTTPRequest\\b"

BUILD_DIR="build"
echo "==> Cleaning previous build artifacts in ${BUILD_DIR}/..."
rm -rf "${BUILD_DIR}"
mkdir -p "${BUILD_DIR}"

# 1. Enforce strict Unix LF line endings across all repository text files.
echo "==> Verifying Unix LF line endings..."
if git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    mapfile -d '' REPO_FILES < <(git ls-files -z)
    if [ ${#REPO_FILES[@]} -gt 0 ] && printf '%s\0' "${REPO_FILES[@]}" | xargs -0 grep -nI $'\r'; then
        echo "Error: Windows CRLF line endings detected. Convert all files to Unix LF." >&2
        exit 1
    fi
else
    if grep -rnI $'\r' src/ scripts/ .github/ Doxyfile; then
        echo "Error: Windows CRLF line endings detected. Convert all files to Unix LF." >&2
        exit 1
    fi
fi

# Run shellcheck on scripts/build.sh if installed locally to enforce GNU/Linux shell standards.
if command -v shellcheck >/dev/null 2>&1; then
    echo "==> Auditing shell script compliance with shellcheck..."
    shellcheck scripts/build.sh
fi

# 2. Validate translation key and format-specifier parity if translation files exist.
if [ -d "src/translations" ]; then
    echo "==> Validating SourceMod translation files..."
    python3 scripts/validate_translations.py src/translations
fi

# 3. Audit SourcePawn 1.12 syntax, Doxygen docblocks, and anti-patterns via Python 3.13+ linter.
echo "==> Auditing SourcePawn 1.12 compliance and Doxygen comments..."
python3 scripts/lint_sourcepawn.py src/scripting

# 4. Generate and verify Doxygen HTML documentation if doxygen is installed locally.
if command -v doxygen >/dev/null 2>&1; then
    echo "==> Generating Doxygen HTML documentation..."
    doxygen Doxyfile
    if [ ! -s "${BUILD_DIR}/docs/html/index.html" ]; then
        echo "Error: Doxygen failed to generate ${BUILD_DIR}/docs/html/index.html." >&2
        exit 1
    fi
else
    echo "==> Skipping Doxygen check (doxygen not installed in PATH)."
fi

# 5. Smoke-compile every .inc header in src/scripting/include with spcomp64 -E.
echo "==> Smoke-compiling SourcePawn 1.12 library headers with ${SPCOMP}..."
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "${TMP_DIR}"' EXIT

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
done < <(find "${LOCAL_INC}" -type f -name '*.inc' -print0 | sort -z)

if [ "${INC_COUNT}" -eq 0 ]; then
    echo "Error: No .inc files found in ${LOCAL_INC}." >&2
    exit 1
fi

cat << 'SP_FOOTER' >> "${TEST_SP}"

public void OnPluginStart()
{
}
SP_FOOTER

INC_ARGS=("-i${LOCAL_INC}")
if [ -d "${RG_INC_CACHE}" ]; then
    INC_ARGS+=("-i${RG_INC_CACHE}")
fi
INC_ARGS+=("-i${SM_INC}")

OUT_SMX="${BUILD_DIR}/verify_libraries.smx"
"${SPCOMP}" "${TEST_SP}" "${INC_ARGS[@]}" --require-semicolons -O2 -E -o"${OUT_SMX}"

if [ ! -s "${OUT_SMX}" ]; then
    echo "Error: Compiled binary ${OUT_SMX} is missing or empty." >&2
    exit 1
fi

magic_hex="$(od -An -tx1 -N4 "${OUT_SMX}" | tr -d ' \n')"
if [ "${magic_hex}" != "46465053" ]; then
    echo "Error: Invalid SMX header (${magic_hex}) in ${OUT_SMX}; expected 46465053 (little-endian SPFF)." >&2
    exit 1
fi

smx_ver_hex="$(od -An -tx1 -j4 -N2 "${OUT_SMX}" | tr -d ' \n')"
if [ "${smx_ver_hex}" = "0101" ] || [ -z "${smx_ver_hex}" ]; then
    echo "Error: Legacy or invalid SMX container version (${smx_ver_hex}) in ${OUT_SMX}." >&2
    exit 1
fi

echo "==> Verification complete for ${INC_COUNT} shared library header(s)."
