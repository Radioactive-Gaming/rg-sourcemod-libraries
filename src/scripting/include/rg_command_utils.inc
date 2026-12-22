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
 * @file        src/scripting/include/rg_command_utils.inc
 * @brief       Reusable admin command access and ConVar-backed command override
 *              synchronization helpers for SourceMod 1.12 / SourcePawn 1.12.
 *
 * @copyright   Radioactive Gaming
 * License:     GPL-3.0-or-later
 */

#if defined _rg_command_utils_included
    #endinput
#endif
#define _rg_command_utils_included /**< Include guard for rg_command_utils.inc. */

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>

/**
 * Synchronizes a command's default flag override with a ConVar-configured
 * AdminFlag so RegAdminCmd and sm_help reflect runtime ConVar changes without
 * clobbering explicit entries defined in admin_overrides.cfg.
 *
 * @param command      Command name string (e.g. "sm_banspray").
 * @param defaultFlag  Fallback AdminFlag to apply if no override is registered.
 */
stock void RG_SyncCommandOverride(const char[] command, AdminFlag defaultFlag)
{
    int existingFlags;
    if (!GetCommandOverride(command, Override_Command, existingFlags))
    {
        AddCommandOverride(command, Override_Command, FlagToBit(defaultFlag));
    }
}

/**
 * Validates whether a caller (including server console when client == 0)
 * holds permission to execute an administrative command or menu action,
 * respecting admin_overrides.cfg.
 *
 * @param client       Client index executing the command (0 for server console).
 * @param command      Command name string (e.g. "sm_banspray").
 * @param defaultFlag  Default AdminFlag required if no command override exists.
 * @param replyOnDeny  True to send a denial reply to the caller when unauthorized.
 * @return             True if authorized, false otherwise.
 */
stock bool RG_CanUseAdminCommand(int client, const char[] command, AdminFlag defaultFlag, bool replyOnDeny = true)
{
    if (client == 0)
    {
        return true;
    }

    if (client < 0 || client > MaxClients || !IsClientConnected(client) || IsFakeClient(client))
    {
        return false;
    }

    if (!CheckCommandAccess(client, command, FlagToBit(defaultFlag)))
    {
        if (replyOnDeny)
        {
            ReplyToCommand(client, "You do not have permission to use this command");
        }
        return false;
    }

    return true;
}
