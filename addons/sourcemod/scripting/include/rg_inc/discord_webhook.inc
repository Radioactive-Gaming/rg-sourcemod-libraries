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
 * @file discord_webhook.inc
 * @brief Reusable Discord Webhook embed builder and HTTP dispatcher for SourceMod 1.12+.
 *
 * Wraps REST in Pawn (ripext) JSON payload construction with strict allowed_mentions
 * lockdown, ISO-8601 timestamps, Markdown escaping, ?wait=true POST support, and
 * in-place message PATCH updates.
 */

#if defined _discord_webhook_included
#endinput
#endif
#define _discord_webhook_included

#include <ripext>
#include <sourcemod>

#if !defined DISCORD_MAX_URL_LENGTH
    #define DISCORD_MAX_URL_LENGTH     512     /**< Maximum buffer size for Discord webhook URLs. */
#endif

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
    strcopy(output, maxlen, input);
    ReplaceString(output, maxlen, "\\", "\\\\");
    ReplaceString(output, maxlen, "[", "(");
    ReplaceString(output, maxlen, "]", ")");
    ReplaceString(output, maxlen, "*", "\\*");
    ReplaceString(output, maxlen, "_", "\\_");
    ReplaceString(output, maxlen, "~", "\\~");
    ReplaceString(output, maxlen, "|", "\\|");
    ReplaceString(output, maxlen, "`", "'");
}

/**
 * @brief Appends a single field object to a Discord embed fields JSONArray.
 *
 * @param fields Destination JSONArray.
 * @param name   Field header name.
 * @param value  Field body text.
 * @param inline True to render the field inline with adjacent fields.
 */
stock void Discord_AddEmbedField(JSONArray fields, const char[] name, const char[] value, bool inline)
{
    JSONObject field = new JSONObject();
    field.SetString("name", name);
    field.SetString("value", value);
    field.SetBool("inline", inline);
    fields.Push(field);
    delete field;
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

    if (content[0] != '\0')
    {
        jPayload.SetString("content", content);
    }

    JSONObject jAllowed = new JSONObject();
    JSONArray jParse = new JSONArray();
    jAllowed.Set("parse", jParse);

    if (pingRoleId[0] != '\0')
    {
        JSONArray jRoles = new JSONArray();
        jRoles.PushString(pingRoleId);
        jAllowed.Set("roles", jRoles);
        delete jRoles;
    }

    jPayload.Set("allowed_mentions", jAllowed);
    delete jParse;
    delete jAllowed;

    JSONObject jEmbed = new JSONObject();
    jEmbed.SetString("title", title);
    jEmbed.SetInt("color", color);

    char isoTime[32];
    FormatTime(isoTime, sizeof(isoTime), "%Y-%m-%dT%H:%M:%SZ", GetTime());
    jEmbed.SetString("timestamp", isoTime);

    if (footerText[0] != '\0')
    {
        JSONObject jFooter = new JSONObject();
        jFooter.SetString("text", footerText);
        jEmbed.Set("footer", jFooter);
        delete jFooter;
    }

    if (thumbnailUrl[0] != '\0')
    {
        JSONObject jThumb = new JSONObject();
        jThumb.SetString("url", thumbnailUrl);
        jEmbed.Set("thumbnail", jThumb);
        delete jThumb;
    }

    if (description[0] != '\0')
    {
        jEmbed.SetString("description", description);
    }

    if (fields != null)
    {
        jEmbed.Set("fields", fields);
        delete fields;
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
    if (strncmp(webhookUrl, "https://", 8) != 0)
    {
        delete payload;

        return;
    }

    char targetUrl[DISCORD_MAX_URL_LENGTH + 16];
    if (wait)
    {
        if (FindCharInString(webhookUrl, '?') != -1)
        {
            FormatEx(targetUrl, sizeof(targetUrl), "%s&wait=true", webhookUrl);
        }
        else
        {
            FormatEx(targetUrl, sizeof(targetUrl), "%s?wait=true", webhookUrl);
        }
    }
    else
    {
        strcopy(targetUrl, sizeof(targetUrl), webhookUrl);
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
    if (strncmp(webhookUrl, "https://", 8) != 0 || !Discord_IsSnowflakeId(messageId))
    {
        delete payload;

        return;
    }

    char baseUrl[DISCORD_MAX_URL_LENGTH];
    strcopy(baseUrl, sizeof(baseUrl), webhookUrl);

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

/**
 * @brief Checks whether a string consists solely of ASCII digits (Discord snowflake ID).
 */
stock bool Discord_IsSnowflakeId(const char[] str)
{
    if (str[0] == '\0')
    {
        return false;
    }

    for (int i = 0; str[i] != '\0'; i++)
    {
        if (!IsCharNumeric(str[i]))
        {
            return false;
        }
    }

    return true;
}
