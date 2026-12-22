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
 * @file        src/scripting/include/rg_vector_utils.inc
 * @brief       Non-mutating 3D vector string and ConVar parsing utilities for
 *              SourceMod 1.12 / SourcePawn 1.12 plugins.
 *
 * @copyright   Radioactive Gaming
 * License:     GPL-3.0-or-later
 */

#if defined _rg_vector_utils_included
    #endinput
#endif
#define _rg_vector_utils_included /**< Include guard for rg_vector_utils.inc. */

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>

/** Maximum buffer length for serialized 3D coordinate strings. */
#define RG_VECTOR_MAX_LENGTH 64

/**
 * Parses a string containing three numeric coordinates into a 3D float vector
 * without mutating the caller's input string or output array on failure.
 * Accepts spaces, commas, or semicolons as coordinate delimiters.
 *
 * @param str     Input string containing three numeric coordinates (e.g. "0.0 128.5 -64.0").
 * @param vector  Output 3D float array (left unmodified if parsing fails).
 * @return        True if three valid numeric coordinates were parsed, false otherwise.
 */
stock bool RG_StringToVector(const char[] str, float vector[3])
{
    char cleanStr[RG_VECTOR_MAX_LENGTH];
    strcopy(cleanStr, sizeof(cleanStr), str);

    // Normalize comma and semicolon delimiters to spaces before collapsing whitespace.
    ReplaceString(cleanStr, sizeof(cleanStr), ",", " ", false);
    ReplaceString(cleanStr, sizeof(cleanStr), ";", " ", false);

    while (ReplaceString(cleanStr, sizeof(cleanStr), "  ", " ", false) > 0)
    {
    }

    TrimString(cleanStr);
    if (cleanStr[0] == '\0')
    {
        return false;
    }

    char tokens[3][RG_VECTOR_MAX_LENGTH];
    int count = ExplodeString(cleanStr, " ", tokens, sizeof(tokens), sizeof(tokens[]));
    if (count != 3)
    {
        return false;
    }

    float parsed[3];
    for (int i = 0; i < 3; i++)
    {
        int tokenLen = strlen(tokens[i]);
        // Require StringToFloatEx to consume the entire token so partial numbers are rejected.
        if (tokenLen == 0 || StringToFloatEx(tokens[i], parsed[i]) != tokenLen)
        {
            return false;
        }
    }

    vector[0] = parsed[0];
    vector[1] = parsed[1];
    vector[2] = parsed[2];
    return true;
}

/**
 * Parses a ConVar string into a 3D float vector. Logs an error and preserves
 * the caller's existing vector if the ConVar is empty or malformed.
 *
 * @param convar  Handle to the ConVar containing an "X Y Z" vector string.
 * @param vector  In/out 3D float array (preserved unchanged on invalid input).
 * @return        True if the ConVar was parsed and applied, false otherwise.
 */
stock bool RG_ParseVectorConVar(ConVar convar, float vector[3])
{
    char buffer[RG_VECTOR_MAX_LENGTH];
    convar.GetString(buffer, sizeof(buffer));

    float parsed[3];
    if (!RG_StringToVector(buffer, parsed))
    {
        char name[64];
        convar.GetName(name, sizeof(name));
        LogError("Invalid vector '%s' for console variable '%s' (expected 'X Y Z'). Keeping previous value.", buffer, name);
        return false;
    }

    vector[0] = parsed[0];
    vector[1] = parsed[1];
    vector[2] = parsed[2];
    return true;
}
