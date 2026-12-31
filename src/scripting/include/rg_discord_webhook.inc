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
 * @file rg_discord_webhook.inc
 * @brief Reusable Discord Webhook embed builder and HTTP dispatcher for SourceMod 1.12+.
 *
 * Wraps REST in Pawn (ripext) JSON payload construction with strict allowed_mentions
 * lockdown, ISO-8601 timestamps, Markdown escaping, ?wait=true POST support, and
 * in-place message PATCH updates.
 *
 * Copyright (C) Radioactive Gaming
 * License: GPL-3.0-or-later
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://gnu.org>.
 */

#if defined _rg_discord_webhook_included
 #endinput
#endif
#define _rg_discord_webhook_included /**< Include guard for rg_discord_webhook.inc. */

#pragma semicolon 1
#pragma newdecls required

#include <rg_utf8>
#include <sourcemod>

#if !defined RG_DISCORD_REQUIRE_RIPEXT
    #if defined REQUIRE_EXTENSIONS
        #define _RG_DISCORD_RESTORE_REQUIRE_EXT
        #undef REQUIRE_EXTENSIONS
    #endif
#endif

#include <ripext>

#if !defined RG_DISCORD_REQUIRE_RIPEXT
/**
 * @brief Marks ripext natives optional so plugins load cleanly when rip.ext is absent.
 */
public void __ext_rip_SetNTVOptional()
{
    MarkNativeAsOptional("JSONArray.JSONArray");
    MarkNativeAsOptional("JSONArray.Length.get");
    MarkNativeAsOptional("JSONArray.Get");
    MarkNativeAsOptional("JSONArray.Push");
    MarkNativeAsOptional("JSONArray.PushString");
    MarkNativeAsOptional("JSONObject.JSONObject");
    MarkNativeAsOptional("JSONObject.GetString");
    MarkNativeAsOptional("JSONObject.Set");
    MarkNativeAsOptional("JSONObject.SetInt");
    MarkNativeAsOptional("JSONObject.SetBool");
    MarkNativeAsOptional("JSONObject.SetString");
    MarkNativeAsOptional("HTTPRequest.HTTPRequest");
    MarkNativeAsOptional("HTTPRequest.Post");
    MarkNativeAsOptional("HTTPRequest.Patch");
    MarkNativeAsOptional("HTTPResponse.Status.get");
}
#endif

#if defined _RG_DISCORD_RESTORE_REQUIRE_EXT
    #define REQUIRE_EXTENSIONS
    #undef _RG_DISCORD_RESTORE_REQUIRE_EXT
#endif

#if !defined DISCORD_MAX_URL_LENGTH
    #define DISCORD_MAX_URL_LENGTH     512     /**< Maximum buffer size for Discord webhook URLs. */
#endif

#define DISCORD_MAX_CONTENT_LENGTH     2000    /**< Discord message content character limit. */
#define DISCORD_MAX_TITLE_LENGTH       256     /**< Discord embed title character limit. */
#define DISCORD_MAX_DESC_LENGTH        4096    /**< Discord embed description character limit. */
#define DISCORD_MAX_FIELD_NAME_LENGTH  256     /**< Discord embed field name character limit. */
#define DISCORD_MAX_FIELD_VAL_LENGTH   1024    /**< Discord embed field value character limit. */
#define DISCORD_MAX_FOOTER_LENGTH      2048    /**< Discord embed footer text character limit. */
#define DISCORD_MAX_EMBED_FIELDS       25      /**< Discord maximum fields per embed object. */
#define DISCORD_MAX_EMBED_TOTAL        6000    /**< Discord combined embed character limit. */

/**
 * @brief Checks whether the optional REST in Pawn (ripext) extension is loaded and running.
 *
 * @return True if rip.ext is loaded and running, false otherwise.
 */
stock bool Discord_IsExtensionAvailable()
{
    char statusError[64];
    return (GetExtensionFileStatus("rip.ext", statusError, sizeof(statusError)) == 1);
}

/**
 * @brief Validates that a string is a well-formed numeric Discord Snowflake ID (17-20 digits).
 *
 * @param snowflake Candidate Snowflake string.
 * @return True if valid 17-20 digit ASCII number, false otherwise.
 */
stock bool Discord_IsValidSnowflake(const char[] snowflake)
{
    int len = strlen(snowflake);
    if (len < 17 || len > 20)
    {
        return false;
    }

    for (int i = 0; i < len; i++)
    {
        if (snowflake[i] < '0' || snowflake[i] > '9')
        {
            return false;
        }
    }

    return true;
}

/**
 * @brief Validates that an asset URL uses HTTPS, has a valid host, and contains no traversal/credentials (RFC 3986).
 *
 * @param url Candidate HTTPS URL.
 * @return True if the URL starts with https:// and contains no credentials, traversal, or control chars.
 */
stock bool Discord_IsValidHttpsUrl(const char[] url)
{
    if (strncmp(url, "https://", 8, false) != 0 || url[8] == '\0' || url[8] == '/')
    {
        return false;
    }

    /* Reject loopback, link-local, and RFC 1918 private host prefixes (CWE-918) */
    if (strncmp(url[8], "localhost", 9, false) == 0
        && (url[17] == '\0' || url[17] == '/' || url[17] == ':'))
    {
        return false;
    }
    if (strncmp(url[8], "127.", 4) == 0
        || strncmp(url[8], "10.", 3) == 0
        || strncmp(url[8], "192.168.", 8) == 0
        || strncmp(url[8], "169.254.", 8) == 0
        || strncmp(url[8], "0.0.0.0", 7) == 0
        || url[8] == '[')
    {
        return false;
    }

    /* Single-pass scan for control bytes, userinfo (@), and dot-segment traversal (..) */
    for (int i = 8; url[i] != '\0'; i++)
    {
        char ch = url[i];
        if (ch <= '\x20' || ch == '\x7F' || ch == '@')
        {
            return false;
        }
        if (ch == '.' && url[i + 1] == '.')
        {
            return false;
        }
    }

    return true;
}

/**
 * @brief Validates that a URL is an official HTTPS Discord webhook endpoint (CWE-918 SSRF prevention).
 *
 * Pins the exact host to discord.com, ptb.discord.com, canary.discord.com, or discordapp.com
 * under /api/.../webhooks/{id}/{token} with no credentials or path traversal.
 *
 * @param webhookUrl Candidate Discord webhook URL.
 * @return True if the URL is a valid HTTPS Discord webhook endpoint, false otherwise.
 */
stock bool Discord_IsValidWebhookUrl(const char[] webhookUrl)
{
    if (!Discord_IsValidHttpsUrl(webhookUrl))
    {
        return false;
    }

    int pathOffset = 0;
    if (strncmp(webhookUrl, "https://discord.com", 19, false) == 0)
    {
        pathOffset = 19;
    }
    else if (strncmp(webhookUrl, "https://ptb.discord.com", 23, false) == 0)
    {
        pathOffset = 23;
    }
    else if (strncmp(webhookUrl, "https://canary.discord.com", 26, false) == 0)
    {
        pathOffset = 26;
    }
    else if (strncmp(webhookUrl, "https://discordapp.com", 22, false) == 0)
    {
        pathOffset = 22;
    }
    else
    {
        return false;
    }

    /* Anchor path strictly to /api/webhooks/ or /api/v<digits>/webhooks/ */
    if (strncmp(webhookUrl[pathOffset], "/api/", 5, false) != 0)
    {
        return false;
    }

    int apiSubOffset = pathOffset + 5;
    if (webhookUrl[apiSubOffset] == 'v' || webhookUrl[apiSubOffset] == 'V')
    {
        apiSubOffset++;
        if (!IsCharNumeric(webhookUrl[apiSubOffset]))
        {
            return false;
        }
        while (IsCharNumeric(webhookUrl[apiSubOffset]))
        {
            apiSubOffset++;
        }
        if (webhookUrl[apiSubOffset] != '/')
        {
            return false;
        }
        apiSubOffset++;
    }

    if (strncmp(webhookUrl[apiSubOffset], "webhooks/", 9, false) != 0)
    {
        return false;
    }

    /* Require valid numeric Snowflake <webhook_id> followed by non-empty /<webhook_token> */
    int idStart = apiSubOffset + 9;
    int slashPos = FindCharInString(webhookUrl[idStart], '/');
    if (slashPos < 17 || slashPos > 20 || webhookUrl[idStart + slashPos + 1] == '\0')
    {
        return false;
    }

    char webhookId[24];
    strcopy(webhookId, slashPos + 1, webhookUrl[idStart]);
    if (!Discord_IsValidSnowflake(webhookId))
    {
        return false;
    }

    return true;
}

/**
 * @brief Escapes Discord Markdown formatting characters in untrusted player text.
 *
 * Escapes backslashes, brackets, asterisks, underscores, tildes, pipes, and backticks
 * so player names or chat inputs cannot spoof embed links or code blocks.
 *
 * @param input  Raw untrusted string.
 * @param output Destination buffer for the escaped string.
 * @param maxlen Maximum length of the output buffer.
 */
stock void Discord_EscapeMarkdown(const char[] input, char[] output, int maxlen)
{
    if (maxlen <= 0)
    {
        return;
    }

    int outIdx = 0;
    int maxWrite = maxlen - 1;

    /* Single-pass O(N) Markdown escaping avoids 8 redundant full-buffer ReplaceString scans */
    for (int i = 0; input[i] != '\0' && outIdx < maxWrite; i++)
    {
        char ch = input[i];
        switch (ch)
        {
            case '\\', '[', ']', '*', '_', '~', '|':
            {
                if (outIdx + 2 > maxWrite)
                {
                    maxWrite = outIdx;
                    break;
                }
                output[outIdx++] = '\\';
                output[outIdx++] = ch;
            }
            case '`':
            {
                output[outIdx++] = '\'';
            }
            default:
            {
                output[outIdx++] = ch;
            }
        }
    }

    output[outIdx] = '\0';

    /* Preserve valid UTF-8 boundaries if expansion truncated at maxlen - 1 */
    RG_Utf8_TrimIncomplete(output, 0, outIdx);
}

/**
 * @brief Appends a single field object to a Discord embed fields JSONArray.
 *
 * @param fields Destination JSONArray.
 * @param name   Field header name.
 * @param value  Field body text.
 * @param inline True to render the field inline with adjacent fields.
 * @return True if the field was appended, false if fields is null or at the 25-field limit.
 */
stock bool Discord_AddEmbedField(JSONArray fields, const char[] name, const char[] value, bool inline)
{
    /* Guard null handle and enforce Discord's 25-field per-embed limit */
    if (fields == null || fields.Length >= DISCORD_MAX_EMBED_FIELDS)
    {
        return false;
    }

    /* Clamp field name and value to Discord API limits on valid UTF-8 boundaries */
    char safeName[DISCORD_MAX_FIELD_NAME_LENGTH + 1];
    char safeValue[DISCORD_MAX_FIELD_VAL_LENGTH + 1];
    RG_Utf8_CopyClamped(name, safeName, sizeof(safeName));
    RG_Utf8_CopyClamped(value, safeValue, sizeof(safeValue));

    JSONObject field = new JSONObject();
    field.SetString("name", safeName);
    field.SetString("value", safeValue);
    field.SetBool("inline", inline);
    fields.Push(field);
    delete field;

    return true;
}

/**
 * @brief Builds a complete Discord webhook JSON payload with locked-down allowed_mentions.
 *
 * Takes ownership of the provided fields JSONArray and deletes it before returning.
 *
 * @param content      Top-level message content (optional).
 * @param pingRoleId   Single Discord Role ID allowed to be pinged (empty string = ping none).
 * @param title        Embed title string.
 * @param description  Embed description body (optional).
 * @param color        Decimal RGB embed accent color.
 * @param footerText   Footer text string (optional).
 * @param thumbnailUrl Thumbnail image URL (optional).
 * @param fields       Optional JSONArray of embed fields (deleted by this function).
 * @return Newly allocated JSONObject payload (caller must delete after HTTP dispatch).
 */
stock JSONObject Discord_BuildEmbedPayload(
    const char[] content,
    const char[] pingRoleId,
    const char[] title,
    const char[] description,
    int color,
    const char[] footerText = "",
    const char[] thumbnailUrl = "",
    JSONArray fields = null
)
{
    JSONObject jPayload = new JSONObject();

    JSONObject jAllowed = new JSONObject();
    JSONArray jParse = new JSONArray();
    jAllowed.Set("parse", jParse);

    /* Only allow well-formed numeric Discord Snowflake IDs in allowed_mentions.roles */
    bool hasValidPingRole = (pingRoleId[0] != '\0' && Discord_IsValidSnowflake(pingRoleId));
    if (hasValidPingRole)
    {
        JSONArray jRoles = new JSONArray();
        jRoles.PushString(pingRoleId);
        jAllowed.Set("roles", jRoles);
        delete jRoles;
    }

    jPayload.Set("allowed_mentions", jAllowed);
    delete jParse;
    delete jAllowed;

    /* Discord requires <@&ROLE_ID> in content in addition to allowed_mentions.roles to trigger a ping */
    if (hasValidPingRole)
    {
        char mentionTag[32];
        FormatEx(mentionTag, sizeof(mentionTag), "<@&%s>", pingRoleId);

        char combinedContent[DISCORD_MAX_CONTENT_LENGTH + 1];
        if (content[0] == '\0')
        {
            strcopy(combinedContent, sizeof(combinedContent), mentionTag);
        }
        else
        {
            int tagPos = StrContains(content, mentionTag);
            if (tagPos != -1 && (tagPos + strlen(mentionTag)) <= DISCORD_MAX_CONTENT_LENGTH)
            {
                RG_Utf8_CopyClamped(content, combinedContent, sizeof(combinedContent));
            }
            else
            {
                int written = FormatEx(combinedContent, sizeof(combinedContent), "%s %s", mentionTag, content);
                RG_Utf8_TrimIncomplete(combinedContent, 0, written);
            }
        }
        jPayload.SetString("content", combinedContent);
    }
    else if (content[0] != '\0')
    {
        /* Clamp top-level message content to Discord's 2000-byte limit on a valid UTF-8 boundary */
        char safeContent[DISCORD_MAX_CONTENT_LENGTH + 1];
        RG_Utf8_CopyClamped(content, safeContent, sizeof(safeContent));
        jPayload.SetString("content", safeContent);
    }

    char safeTitle[DISCORD_MAX_TITLE_LENGTH + 1];
    int titleLen = RG_Utf8_CopyClamped(title, safeTitle, sizeof(safeTitle));
    int embedCharBudget = DISCORD_MAX_EMBED_TOTAL - titleLen;
    bool hasEmbedContent = false;

    JSONObject jEmbed = new JSONObject();
    if (safeTitle[0] != '\0')
    {
        jEmbed.SetString("title", safeTitle);
        hasEmbedContent = true;
    }
    jEmbed.SetInt("color", color);

    char isoTime[32];
    FormatTime(isoTime, sizeof(isoTime), "%Y-%m-%dT%H:%M:%SZ", GetTime());
    jEmbed.SetString("timestamp", isoTime);

    if (footerText[0] != '\0')
    {
        /* Clamp footer text to Discord's 2048-byte limit on a valid UTF-8 boundary */
        char safeFooter[DISCORD_MAX_FOOTER_LENGTH + 1];
        int footerLen = RG_Utf8_CopyClamped(footerText, safeFooter, sizeof(safeFooter));
        embedCharBudget -= footerLen;
        JSONObject jFooter = new JSONObject();
        jFooter.SetString("text", safeFooter);
        jEmbed.Set("footer", jFooter);
        hasEmbedContent = true;
        delete jFooter;
    }

    /* Only attach thumbnail URLs that pass strict HTTPS URL validation */
    if (thumbnailUrl[0] != '\0' && Discord_IsValidHttpsUrl(thumbnailUrl))
    {
        JSONObject jThumb = new JSONObject();
        jThumb.SetString("url", thumbnailUrl);
        jEmbed.Set("thumbnail", jThumb);
        hasEmbedContent = true;
        delete jThumb;
    }

    if (fields != null)
    {
        /* Account for field name/value character lengths toward Discord's 6000-char embed limit */
        int fieldCount = fields.Length;
        if (fieldCount > DISCORD_MAX_EMBED_FIELDS)
        {
            fieldCount = DISCORD_MAX_EMBED_FIELDS;
        }
        if (fieldCount > 0)
        {
            char tmpName[DISCORD_MAX_FIELD_NAME_LENGTH + 1];
            char tmpVal[DISCORD_MAX_FIELD_VAL_LENGTH + 1];
            for (int i = 0; i < fieldCount; i++)
            {
                JSONObject item = view_as<JSONObject>(fields.Get(i));
                if (item != null)
                {
                    if (item.GetString("name", tmpName, sizeof(tmpName)))
                    {
                        embedCharBudget -= strlen(tmpName);
                    }
                    if (item.GetString("value", tmpVal, sizeof(tmpVal)))
                    {
                        embedCharBudget -= strlen(tmpVal);
                    }
                    delete item;
                }
            }
            jEmbed.Set("fields", fields);
            hasEmbedContent = true;
        }
        delete fields;
    }

    if (description[0] != '\0' && embedCharBudget > 0)
    {
        /* Clamp description to the smaller of 4096 chars and remaining 6000-char embed budget */
        int maxDesc = (embedCharBudget < DISCORD_MAX_DESC_LENGTH) ? embedCharBudget : DISCORD_MAX_DESC_LENGTH;
        char safeDesc[DISCORD_MAX_DESC_LENGTH + 1];
        RG_Utf8_CopyClamped(description, safeDesc, maxDesc + 1);
        jEmbed.SetString("description", safeDesc);
        hasEmbedContent = true;
    }

    if (!hasEmbedContent)
    {
        jEmbed.SetString("title", "Notification");
    }

    JSONArray jEmbeds = new JSONArray();
    jEmbeds.Push(jEmbed);
    jPayload.Set("embeds", jEmbeds);

    delete jEmbed;
    delete jEmbeds;

    return jPayload;
}

/**
 * @brief Sends a JSON payload to a Discord webhook via POST (with optional ?wait=true).
 *
 * @param webhookUrl Base Discord webhook URL.
 * @param payload    JSONObject payload built by Discord_BuildEmbedPayload (deleted by this function).
 * @param callback   HTTPResponse callback function.
 * @param data       Optional user data passed to the callback.
 * @param wait       True to append ?wait=true so Discord returns the created message JSON.
 */
stock void Discord_PostWebhook(
    const char[] webhookUrl,
    JSONObject payload,
    HTTPRequestCallback callback,
    any data = 0,
    bool wait = false
)
{
    if (payload == null)
    {
        return;
    }

    /* Reject empty or non-HTTPS URLs to prevent cleartext token leakage and SSRF */
    if (!Discord_IsValidWebhookUrl(webhookUrl))
    {
        LogError("Discord_PostWebhook rejected invalid or non-HTTPS webhook URL.");
        delete payload;

        return;
    }

    char cleanUrl[DISCORD_MAX_URL_LENGTH];
    strcopy(cleanUrl, sizeof(cleanUrl), webhookUrl);
    int fragmentPos = FindCharInString(cleanUrl, '#');
    if (fragmentPos != -1)
    {
        cleanUrl[fragmentPos] = '\0';
    }

    char targetUrl[DISCORD_MAX_URL_LENGTH + 16];
    if (wait)
    {
        if (FindCharInString(cleanUrl, '?') != -1)
        {
            FormatEx(targetUrl, sizeof(targetUrl), "%s&wait=true", cleanUrl);
        }
        else
        {
            FormatEx(targetUrl, sizeof(targetUrl), "%s?wait=true", cleanUrl);
        }
    }
    else
    {
        strcopy(targetUrl, sizeof(targetUrl), cleanUrl);
    }

    HTTPRequest request = new HTTPRequest(targetUrl);
    request.Post(payload, callback, data);
    delete request;
    delete payload;
}

/**
 * @brief Updates an existing Discord webhook message in-place via HTTP PATCH.
 *
 * Automatically strips any query parameters from webhookUrl before appending /messages/{messageId}.
 *
 * @param webhookUrl Base Discord webhook URL.
 * @param messageId  Snowflake ID of the previously posted Discord message.
 * @param payload    JSONObject payload built by Discord_BuildEmbedPayload (deleted by this function).
 * @param callback   HTTPResponse callback function.
 * @param data       Optional user data passed to the callback.
 */
stock void Discord_PatchWebhookMessage(
    const char[] webhookUrl,
    const char[] messageId,
    JSONObject payload,
    HTTPRequestCallback callback,
    any data = 0
)
{
    if (payload == null)
    {
        return;
    }

    /* Require HTTPS webhook URL and strict numeric Snowflake messageId to prevent path injection */
    if (!Discord_IsValidWebhookUrl(webhookUrl) || !Discord_IsValidSnowflake(messageId))
    {
        LogError("Discord_PatchWebhookMessage rejected invalid webhook URL or message Snowflake ID.");
        delete payload;

        return;
    }

    char baseUrl[DISCORD_MAX_URL_LENGTH];
    strcopy(baseUrl, sizeof(baseUrl), webhookUrl);

    int fragmentPos = FindCharInString(baseUrl, '#');
    if (fragmentPos != -1)
    {
        baseUrl[fragmentPos] = '\0';
    }

    int queryPos = FindCharInString(baseUrl, '?');

    if (queryPos != -1)
    {
        baseUrl[queryPos] = '\0';
    }

    char patchUrl[DISCORD_MAX_URL_LENGTH + 64];
    FormatEx(patchUrl, sizeof(patchUrl), "%s/messages/%s", baseUrl, messageId);

    HTTPRequest request = new HTTPRequest(patchUrl);
    request.Patch(payload, callback, data);
    delete request;
    delete payload;
}
