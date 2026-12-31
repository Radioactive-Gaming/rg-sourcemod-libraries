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
 * @file rg_client_cache.inc
 * @brief Reusable per-slot SteamID64, bot status, and display name cache plus fail-closed
 *        admin flag parsing for SourceMod 1.12+ plugins.
 *
 * Copyright (C) Radioactive Gaming
 * License: GPL-3.0-or-later
 */

#if defined _rg_client_cache_included
 #endinput
#endif
#define _rg_client_cache_included /**< Include guard for rg_client_cache.inc. */

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>

#if !defined RG_MAX_STEAMID64_LENGTH
 #define RG_MAX_STEAMID64_LENGTH    18      /**< Buffer size for 64-bit SteamID strings. */
#endif

/**
 * @brief Caches SteamID64, Steam validation state, bot status, and display name per client slot.
 */
enum struct RG_ClientCache
{
    int index;                              /**< Client slot index (1 to MaxClients). */
    bool isBot;                             /**< True when the slot is occupied by a fake client (bot). */
    bool authValidated;                     /**< True when cached SteamID64 is Steam-validated. */
    char auth64[RG_MAX_STEAMID64_LENGTH];   /**< Cached 64-bit SteamID string per client slot. */
    char name[MAX_NAME_LENGTH];             /**< Cached display name per client slot. */

    /**
     * @brief Resets all cached SteamID, validation, bot, and name fields while preserving slot index.
     */
    void Reset()
    {
        int savedIndex = this.index;

        RG_ClientCache def;
        this = def;
        this.index = savedIndex;
    }

    /**
     * @brief Caches the client's SteamID64 and display name safely.
     *
     * Guards IsFakeClient() with IsClientConnected() and uses temporary buffers so a
     * transient false return from GetClientAuthId(..., true) never overwrites a previously
     * validated SteamID64.
     *
     * @return True if a valid SteamID64 is cached, false otherwise.
     */
    bool CacheAuth()
    {
        if (!IsClientConnected(this.index) || IsFakeClient(this.index))
        {
            return false;
        }

        if (this.name[0] == '\0')
        {
            char name[MAX_NAME_LENGTH];
            if (GetClientName(this.index, name, sizeof(name)) && name[0] != '\0' && !StrEqual(name, "unconnected"))
            {
                strcopy(this.name, sizeof(this.name), name);
            }
        }

        char auth64[RG_MAX_STEAMID64_LENGTH];
        bool validated = GetClientAuthId(this.index, AuthId_SteamID64, auth64, sizeof(auth64), true);

        if (!validated)
        {
            if (this.authValidated && this.auth64[0] != '\0')
            {
                return true;
            }

            if (!GetClientAuthId(this.index, AuthId_SteamID64, auth64, sizeof(auth64), false))
            {
                return false;
            }
        }

        strcopy(this.auth64, sizeof(this.auth64), auth64);
        this.authValidated = validated;

        return true;
    }

    /**
     * @brief Checks whether the client satisfies the required admin flag bitmask.
     *
     * @param minFlags Required admin flag bitmask (0 = any admin entry or any flag).
     * @return True if the client qualifies for admin action logging.
     */
    bool IsLoggableAdmin(int minFlags)
    {
        if (!IsClientConnected(this.index))
        {
            return false;
        }

        int flags = GetUserFlagBits(this.index);

        if (minFlags != 0)
        {
            return ((flags & ADMFLAG_ROOT) != 0 || (flags & minFlags) != 0);
        }

        return (GetUserAdmin(this.index) != INVALID_ADMIN_ID || flags != 0);
    }

    /**
     * @brief Formats the client's SteamID64 attribution tag.
     *
     * Prefixes unvalidated ticket IDs with "UNVALIDATED:" so they cannot masquerade
     * as Steam-verified IDs.
     *
     * @param buffer Output buffer.
     * @param maxlen Maximum length of output buffer.
     */
    void FormatAuthTag(char[] buffer, int maxlen)
    {
        if (this.auth64[0] == '\0')
        {
            strcopy(buffer, maxlen, "UNKNOWN");
        }
        else if (!this.authValidated)
        {
            FormatEx(buffer, maxlen, "UNVALIDATED:%s", this.auth64);
        }
        else
        {
            strcopy(buffer, maxlen, this.auth64);
        }
    }
}

/**
 * @brief Parses an admin flag letter string into a SourceMod admin flag bitmask.
 *
 * Fails closed to ADMFLAG_ROOT if any invalid flag character is encountered so
 * configuration typos never silently weaken security thresholds.
 *
 * @param flagStr     String of admin flag letters (e.g. "b" or "bc"; empty = 0).
 * @param cvarLabel   ConVar name included in validation error messages.
 * @param errorQueue  Optional ArrayList to receive formatted validation errors.
 * @param maxErrors   Maximum entries allowed in errorQueue.
 * @param maxErrorLen Maximum byte length of each formatted error string.
 * @return Parsed admin flag bitmask, 0 if empty, or ADMFLAG_ROOT on invalid flag char.
 */
stock int RG_ParseAdminFlags(
    const char[] flagStr,
    const char[] cvarLabel = "min_flags",
    ArrayList errorQueue = null,
    int maxErrors = 8,
    int maxErrorLen = 256
)
{
    char trimmed[32];
    strcopy(trimmed, sizeof(trimmed), flagStr);
    TrimString(trimmed);

    if (trimmed[0] == '\0')
    {
        return 0;
    }

    int parsedFlags = 0;
    for (int i = 0; trimmed[i] != '\0'; i++)
    {
        AdminFlag flag;
        if (!FindFlagByChar(trimmed[i], flag))
        {
            if (errorQueue != null && errorQueue.Length < maxErrors)
            {
                char err[256];
                int effLen = (maxErrorLen > 0 && maxErrorLen < sizeof(err)) ? maxErrorLen : sizeof(err);
                FormatEx(
                    err,
                    effLen,
                    "Invalid admin flag character '%c' in %s ('%s'). Failing closed to requiring root ('z') flag.",
                    trimmed[i],
                    cvarLabel,
                    trimmed
                );
                errorQueue.PushString(err);
            }

            return ADMFLAG_ROOT;
        }

        parsedFlags |= FlagToBit(flag);
    }

    return parsedFlags;
}
