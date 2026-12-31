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
 * @file rg_deferred_errors.inc
 * @brief Bounded re-entrancy-safe error queue for SourceMod forwards (such as OnLogAction)
 *        where immediate LogError() calls could trigger recursive callbacks.
 *
 * Copyright (C) Radioactive Gaming
 * License: GPL-3.0-or-later
 */

#if defined _rg_deferred_errors_included
 #endinput
#endif
#define _rg_deferred_errors_included /**< Include guard for rg_deferred_errors.inc. */

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>

#if !defined RG_MAX_DEFERRED_ERRORS
 #define RG_MAX_DEFERRED_ERRORS     8       /**< Default maximum queued deferred errors. */
#endif

#if !defined RG_MAX_DEFERRED_ERROR_LEN
 #define RG_MAX_DEFERRED_ERROR_LEN  256     /**< Default maximum byte length of a deferred error message. */
#endif

/**
 * @brief Encapsulates a bounded ArrayList queue for deferred LogError() emission.
 */
enum struct RG_DeferredErrorQueue
{
    ArrayList entries;  /**< Underlying ArrayList storing formatted error strings. */
    int maxEntries;     /**< Maximum number of errors retained before dropping new items. */

    /**
     * @brief Allocates the internal ArrayList storage for deferred error strings.
     *
     * @param maxCount Maximum queued error entries (default RG_MAX_DEFERRED_ERRORS).
     * @param maxLen   Maximum byte buffer size per error string (default RG_MAX_DEFERRED_ERROR_LEN).
     */
    void Init(int maxCount = RG_MAX_DEFERRED_ERRORS, int maxLen = RG_MAX_DEFERRED_ERROR_LEN)
    {
        this.maxEntries = (maxCount > 0) ? maxCount : RG_MAX_DEFERRED_ERRORS;
        int cellLen = (maxLen > 0) ? maxLen : RG_MAX_DEFERRED_ERROR_LEN;
        this.entries = new ArrayList(ByteCountToCells(cellLen));
    }

    /**
     * @brief Frees the internal ArrayList handle and resets queue fields.
     */
    void Reset()
    {
        delete this.entries;

        RG_DeferredErrorQueue def;
        this = def;
    }

    /**
     * @brief Appends a pre-formatted error string to the queue if capacity permits.
     *
     * @param message Pre-formatted error text.
     */
    void Push(const char[] message)
    {
        if (this.entries != null && this.entries.Length < this.maxEntries)
        {
            this.entries.PushString(message);
        }
    }

    /**
     * @brief Emits all queued error strings via LogError() when recursionDepth is zero.
     *
     * @param recursionDepth Current re-entrancy depth (flushes only when <= 0).
     */
    void Flush(int recursionDepth = 0)
    {
        if (recursionDepth > 0 || this.entries == null || this.entries.Length == 0)
        {
            return;
        }

        char errorMsg[RG_MAX_DEFERRED_ERROR_LEN];
        int count = this.entries.Length;

        for (int i = 0; i < count; i++)
        {
            this.entries.GetString(i, errorMsg, sizeof(errorMsg));
            LogError("%s", errorMsg);
        }

        this.entries.Clear();
    }
}
