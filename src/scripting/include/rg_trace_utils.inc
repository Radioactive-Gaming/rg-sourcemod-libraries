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
 * @file        src/scripting/include/rg_trace_utils.inc
 * @brief       Reusable eye-ray surface trace helpers for SourceMod 1.12 /
 *              SourcePawn 1.12 plugins.
 *
 * @copyright   Radioactive Gaming
 * License:     GPL-3.0-or-later
 */

#if defined _rg_trace_utils_included
    #endinput
#endif
#define _rg_trace_utils_included /**< Include guard for rg_trace_utils.inc. */

#pragma semicolon 1
#pragma newdecls required

#include <sdktools>
#include <sourcemod>

/**
 * Trace filter callback that excludes all player entity slots (1..MaxClients)
 * so raycasts resolve against world geometry and non-player brush entities.
 *
 * @param entity        Entity index hit by the trace ray.
 * @param contentsMask  Contents mask flags used for the trace.
 * @return              True if the entity is a non-player entity, false otherwise.
 */
public bool RG_TraceEntityFilterWorld(int entity, int contentsMask)
{
    return entity > MaxClients;
}

/**
 * Performs an infinite raycast from an in-game client's eye position along their
 * view angles to find the world surface position under their crosshair.
 *
 * @param client  Connected, in-game client index.
 * @param vecPos  Output 3D world coordinates of the trace hit (unmodified on miss).
 * @param mask    Trace contents mask (defaults to MASK_SHOT).
 * @return        True if the raycast hit a valid surface, false otherwise.
 */
stock bool RG_GetClientAimPosition(int client, float vecPos[3], int mask = MASK_SHOT)
{
    if (client <= 0 || client > MaxClients || !IsClientInGame(client))
    {
        return false;
    }

    float vecOrigin[3];
    float vecAngles[3];
    GetClientEyePosition(client, vecOrigin);
    GetClientEyeAngles(client, vecAngles);

    Handle trace = TR_TraceRayFilterEx(vecOrigin, vecAngles, mask, RayType_Infinite, RG_TraceEntityFilterWorld);
    if (trace != null && TR_DidHit(trace))
    {
        TR_GetEndPosition(vecPos, trace);
        delete trace;
        return true;
    }

    delete trace;
    return false;
}
