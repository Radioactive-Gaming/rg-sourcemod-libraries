/**
 *                                      :---.
 *                                   :---------
 *                                :-----:  .------.
 *                             :-----:---   --:------.
 *                          :-----:------   -----:------.
 *                       :-----:---------   --------:------.
 *                    :-----:------------   -----------:------.
 *                 :-----:-------.   ----   ----  .:------:------.
 *              .-----:  :---:       ----   ----       :---  .------.
 *           .-----:     :---:       ----   ----                .------.
 *        .-----:        :---:       ----   ----                   .-----:
 *     .-----:           :---:       ----   ----                      .-----:
 *  .------              :---------------   ----   :------:              .-----:
 * :-----.               :---------------   ----   --------               .:-----
 *    :-----.            :---::---::::--:   ----   ... ----             :-----.
 *       :-----.         :---: :---.        ----       ----          :-----.
 *          :-----.      :---:  ----        ----       ----       :-----.
 *            .------.   :---:   ----       ----       ----    :-----.
 *               .------.:---:    ---:      ----    .:----- :-----:
 *                  .------:-:    .---.     ----.:-------:-----:
 *                     .------.    :---     ----------:-----:
 *                        .------.  ---:    -------..----:
 *                           .------.---    ----..----:
 *                              .-----------..----:
 *                                 .-----------:
 *                                    .-----:
 *
 *
 * @file rg_utf8.inc
 * @brief Reusable UTF-8 boundary clamping and Unicode control/Bidi sanitization utilities
 *        for Radioactive Gaming SourceMod 1.12+ plugins and libraries.
 *
 * Copyright (C) Radioactive Gaming
 * License: GPL-3.0-or-later
 */

#if defined _rg_utf8_included
 #endinput
#endif
#define _rg_utf8_included /**< Include guard for rg_utf8.inc. */

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>

/**
 * @brief Trims a trailing incomplete multi-byte UTF-8 sequence at endIdx.
 *
 * Preserves valid 1-, 2-, 3-, and 4-byte UTF-8 characters that complete cleanly
 * at endIdx while null-terminating any split lead/continuation sequence (RFC 3629).
 *
 * @param buffer   Null-terminated UTF-8 string buffer.
 * @param startIdx Minimum index to inspect.
 * @param endIdx   Index of the null terminator.
 * @return Final null-terminator index after any incomplete UTF-8 sequence is trimmed.
 */
stock int RG_Utf8_TrimIncomplete(char[] buffer, int startIdx, int endIdx)
{
    if (endIdx <= startIdx)
    {
        return (endIdx > 0) ? endIdx : 0;
    }

    int i = endIdx - 1;
    while (i > startIdx && (view_as<int>(buffer[i]) & 0xC0) == 0x80)
    {
        i--;
    }

    int lead = view_as<int>(buffer[i]) & 0xFF;
    if ((lead & 0x80) == 0)
    {
        return endIdx;
    }

    int expectedLen = 1;
    if ((lead & 0xE0) == 0xC0)
    {
        expectedLen = 2;
    }
    else if ((lead & 0xF0) == 0xE0)
    {
        expectedLen = 3;
    }
    else if ((lead & 0xF8) == 0xF0)
    {
        expectedLen = 4;
    }

    if ((endIdx - i) < expectedLen)
    {
        buffer[i] = '\0';
        return i;
    }

    return endIdx;
}

/**
 * @brief Copies a UTF-8 string into a bounded buffer without splitting multi-byte sequences.
 *
 * @param src    Source UTF-8 string.
 * @param dest   Destination buffer.
 * @param maxlen Maximum destination buffer size including null terminator.
 * @return Final byte length written to dest.
 */
stock int RG_Utf8_CopyClamped(const char[] src, char[] dest, int maxlen)
{
    if (maxlen <= 0)
    {
        return 0;
    }

    int copied = strcopy(dest, maxlen, src);
    if (copied >= maxlen - 1)
    {
        return RG_Utf8_TrimIncomplete(dest, 0, maxlen - 1);
    }

    return copied;
}

/**
 * @brief Neutralizes unsafe ASCII and Unicode control/Bidi characters in-place with spaces.
 *
 * Replaces ASCII controls (0x01..0x1F, 0x7F), UTF-8 C1 controls (U+0080..U+009F,
 * including NEL U+0085), Unicode line/paragraph separators (U+2028..U+2029), Bidi
 * embeddings/overrides (U+202A..U+202E), and Directional Isolates (U+2066..U+2069)
 * to prevent log-injection (CWE-117) and visual text spoofing (CWE-451).
 *
 * @param buffer   Null-terminated UTF-8 string buffer.
 * @param startIdx Starting byte index to sanitize.
 * @param endIdx   Exclusive upper byte index (typically strlen(buffer)).
 */
stock void RG_Utf8_NeutralizeControls(char[] buffer, int startIdx, int endIdx)
{
    for (int i = startIdx; i < endIdx && buffer[i] != '\0'; i++)
    {
        int byteVal = view_as<int>(buffer[i]) & 0xFF;

        if ((byteVal > 0x00 && byteVal < 0x20) || byteVal == 0x7F)
        {
            buffer[i] = ' ';
        }
        /* Neutralize UTF-8 C1 control characters (U+0080..U+009F, e.g. NEL U+0085) */
        else if (byteVal == 0xC2 && i + 1 < endIdx && buffer[i + 1] != '\0')
        {
            int nextByte = view_as<int>(buffer[i + 1]) & 0xFF;
            if (nextByte >= 0x80 && nextByte <= 0x9F)
            {
                buffer[i] = ' ';
                buffer[i + 1] = ' ';
                i++;
            }
        }
        /* Neutralize UTF-8 Line/Paragraph Separators (U+2028..U+2029), Bidi Overrides
         * (U+202A..U+202E), and Directional Isolates (U+2066..U+2069) */
        else if (byteVal == 0xE2 && i + 2 < endIdx && buffer[i + 1] != '\0' && buffer[i + 2] != '\0')
        {
            int b2 = view_as<int>(buffer[i + 1]) & 0xFF;
            int b3 = view_as<int>(buffer[i + 2]) & 0xFF;
            if ((b2 == 0x80 && (b3 >= 0xA8 && b3 <= 0xAE))
                || (b2 == 0x81 && (b3 >= 0xA6 && b3 <= 0xA9)))
            {
                buffer[i] = ' ';
                buffer[i + 1] = ' ';
                buffer[i + 2] = ' ';
                i += 2;
            }
        }
    }
}
