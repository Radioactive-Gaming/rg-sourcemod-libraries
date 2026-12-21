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
 * @file daily_logger.inc
 * @brief Reusable daily rotating file logger with path confinement, retention cleanup,
 *        mid-line timestamp anti-spoofing, and buffered disk I/O for SourceMod 1.12+.
 */

#if defined _daily_logger_included
 #endinput
#endif
#define _daily_logger_included /**< Include guard for daily_logger.inc. */

#include <sourcemod>

#if !defined DAILY_LOG_MAX_LINE_LENGTH
 #define DAILY_LOG_MAX_LINE_LENGTH  512     /**< Maximum buffer size for a formatted log payload. */
#endif

#if !defined DAILY_LOG_MAX_PREV_DIRS
 #define DAILY_LOG_MAX_PREV_DIRS    8       /**< Maximum tracked historical log directories for cleanup. */
#endif

/**
 * @brief Manages daily rotating 'LYYYYMMDD.log' files, directory sanitization, and buffered disk I/O.
 */
enum struct DailyLogger
{
    bool flushDegraded;                         /**< True when the most recent disk flush failed, forcing fallback logging. */
    bool logDirty;                              /**< True when buffered writes are pending disk flush. */
    char defaultDir[PLATFORM_MAX_PATH];         /**< Fallback relative directory inside 'logs/' (e.g., "logs/calladmin"). */
    char logFilePath[PLATFORM_MAX_PATH];        /**< Full resolved path to the active daily log file. */
    char currentDate[16];                       /**< Active calendar date formatted as YYYYMMDD. */
    char logDir[PLATFORM_MAX_PATH];             /**< Sanitized log directory relative to addons/sourcemod/. */
    ArrayList prevLogDirs;                      /**< History of previous log directories for retention cleanup. */
    File logFile;                               /**< Persistent file handle for the active daily log. */
    Handle flushTimer;                          /**< Repeating timer handle that flushes buffered log writes. */
    int maxLogDays;                             /**< Maximum retention age in days before daily logs are purged (0 = disabled). */
    int nextMidnight;                           /**< Unix timestamp of the next scheduled date rollover check. */
    int nextOpenRetry;                          /**< Unix timestamp before which failed OpenFile/WriteLine retries are suppressed. */
    int smRootLen;                              /**< Character length of the resolved addons/sourcemod/ root path. */

    /**
     * @brief Initializes logger root paths, retention days, and target directory.
     *
     * @param logDirConVar ConVar handle containing the requested relative log directory.
     * @param fallbackDir  Fallback directory inside 'logs/' if the ConVar is invalid (e.g., "logs/calladmin").
     * @param maxDays      Initial retention age in days (0 = disable purging).
     */
    void Init(const ConVar logDirConVar, const char[] fallbackDir, int maxDays)
    {
        char smRoot[PLATFORM_MAX_PATH];
        this.smRootLen   = BuildPath(Path_SM, smRoot, sizeof(smRoot), "");
        this.maxLogDays  = maxDays;
        this.prevLogDirs = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));

        /* Ensure fallbackDir is confined inside a logs/ subdirectory before storing */
        char cleanFallback[PLATFORM_MAX_PATH];
        DailyLog_NormalizeRelativePath(fallbackDir, cleanFallback, sizeof(cleanFallback));
        if (cleanFallback[0] == '\0' || DailyLog_IsProtectedRootDir(cleanFallback))
        {
            strcopy(cleanFallback, sizeof(cleanFallback), "logs/plugin");
        }
        strcopy(this.defaultDir, sizeof(this.defaultDir), cleanFallback);

        this.UpdateLogDirectory(logDirConVar);
        this.UpdateDateAndPaths(false);
    }


    /**
     * @brief Closes and frees all active handles and resets logger state fields.
     */
    void Reset()
    {
        /* Flush any dirty buffered log lines to disk before closing handles */
        this.CloseLogFile();
        delete this.flushTimer;
        delete this.prevLogDirs;

        DailyLogger def;
        this = def;
    }

    /**
     * @brief Starts the periodic 5-second disk flush timer if not already running.
     *
     * @param callback Repeating timer callback function.
     */
    void StartFlushTimer(Timer callback)
    {
        if (this.flushTimer == null)
        {
            this.flushTimer = CreateTimer(5.0, callback, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
        }
    }

    /**
     * @brief Clears the cached flush timer handle on map end.
     *
     * SourceMod automatically frees TIMER_FLAG_NO_MAPCHANGE handles when a map ends;
     * call this in OnMapEnd() so StartFlushTimer() can recreate the timer on the next map.
     */
    void StopFlushTimer()
    {
        this.flushTimer = null;
    }

    /**
     * @brief Flushes buffered writes to disk immediately.
     *
     * @return True if no dirty writes existed or the flush succeeded, false on disk I/O error.
     */
    bool FlushBuffer()
    {
        if (this.logFile == null || !this.logDirty)
        {
            return true;
        }

        if (this.logFile.Flush())
        {
            this.logDirty = false;
            this.flushDegraded = false;

            return true;
        }

        delete this.logFile;
        this.logDirty = false;
        this.flushDegraded = true;
        this.nextOpenRetry = GetTime() + 5;

        return false;
    }

    /**
     * @brief Recursively creates a directory path relative to addons/sourcemod/.
     *
     * Uses restrictive 0700 (448) permissions to prevent group symlink injection.
     *
     * @param relDir Directory path relative to addons/sourcemod/.
     * @return True if the directory exists or was created successfully, false otherwise.
     */
    bool EnsureLogDirectory(const char[] relDir)
    {
        char fullPath[PLATFORM_MAX_PATH];
        BuildPath(Path_SM, fullPath, sizeof(fullPath), "%s", relDir);

        if (DirExists(fullPath))
        {
            return true;
        }

        int startIdx = this.smRootLen;

        if (fullPath[startIdx] == '/' || fullPath[startIdx] == '\\')
        {
            startIdx++;
        }

        for (int i = startIdx; fullPath[i] != '\0'; i++)
        {
            if (fullPath[i] == '/' || fullPath[i] == '\\')
            {
                char origSep = fullPath[i];
                fullPath[i] = '\0';

                if (!DirExists(fullPath) && !CreateDirectory(fullPath, 448))
                {
                    return false;
                }

                fullPath[i] = origSep;
            }
        }

        if (!DirExists(fullPath) && !CreateDirectory(fullPath, 448))
        {
            return false;
        }

        return DirExists(fullPath);
    }

    /**
     * @brief Flushes and closes the active daily log file handle if currently open.
     */
    void CloseLogFile()
    {
        if (this.logFile != null)
        {
            if (this.logDirty)
            {
                if (this.logFile.Flush())
                {
                    this.flushDegraded = false;
                }

                this.logDirty = false;
            }

            delete this.logFile;
        }
    }

    /**
     * @brief Closes any active log file handle, resets retry cooldowns, and rebuilds the active daily log path.
     */
    void RebuildLogPath()
    {
        this.CloseLogFile();
        this.nextOpenRetry = 0;

        if (this.logDir[0] == '\0' || DailyLog_IsProtectedRootDir(this.logDir))
        {
            this.logFilePath[0] = '\0';
            this.flushDegraded = true;

            return;
        }

        BuildPath(
            Path_SM,
            this.logFilePath,
            sizeof(this.logFilePath),
            "%s/L%s.log",
            this.logDir,
            this.currentDate
        );
    }

    /**
     * @brief Records a prior log directory in a bounded ring buffer for ongoing retention sweeps.
     *
     * @param dir             Previous relative log directory path.
     * @param configsExecuted True if server configs have finished executing.
     */
    void TrackPreviousLogDir(const char[] dir, bool configsExecuted)
    {
        if (this.prevLogDirs == null || DailyLog_IsProtectedRootDir(dir))
        {
            return;
        }

        char cleanDir[PLATFORM_MAX_PATH];
        DailyLog_NormalizeRelativePath(dir, cleanDir, sizeof(cleanDir));

        if (DailyLog_IsProtectedRootDir(cleanDir) || StrEqual(cleanDir, this.logDir, false))
        {
            return;
        }

        if (this.prevLogDirs.FindString(cleanDir, false) != -1)
        {
            return;
        }

        if (this.prevLogDirs.Length >= DAILY_LOG_MAX_PREV_DIRS)
        {
            char oldestDir[PLATFORM_MAX_PATH];
            this.prevLogDirs.GetString(0, oldestDir, sizeof(oldestDir));

            if (configsExecuted)
            {
                this.CleanOldLogsInDir(oldestDir, GetTime());
            }

            this.prevLogDirs.Erase(0);
        }

        this.prevLogDirs.PushString(cleanDir);
    }

    /**
     * @brief Deletes expired 'LYYYYMMDD.log' files older than maxLogDays inside a relative directory.
     *
     * Protects the currently active log file and refuses to operate on the root SourceMod 'logs' folder.
     *
     * @param relDir Directory path relative to addons/sourcemod/.
     * @param now    Current Unix timestamp.
     * @return Number of expired log files deleted.
     */
    int CleanOldLogsInDir(const char[] relDir, int now)
    {
        if (this.maxLogDays <= 0 || DailyLog_IsProtectedRootDir(relDir))
        {
            return 0;
        }

        char cleanRelDir[PLATFORM_MAX_PATH];
        DailyLog_NormalizeRelativePath(relDir, cleanRelDir, sizeof(cleanRelDir));

        if (DailyLog_IsProtectedRootDir(cleanRelDir))
        {
            return 0;
        }

        char filepath[PLATFORM_MAX_PATH];
        int dirLen = BuildPath(Path_SM, filepath, sizeof(filepath), "%s/", cleanRelDir);

        DirectoryListing dir = OpenDirectory(filepath);
        if (dir == null)
        {
            return 0;
        }

        int deletedCount = 0;
        int cutoffTime = now - (this.maxLogDays * 86400);

        char todayStamp[16];
        FormatTime(todayStamp, sizeof(todayStamp), "L%Y%m%d.log", now);
        int todayEpochDays = DailyLog_ParseFilenameEpochDays(todayStamp);

        char filename[PLATFORM_MAX_PATH];
        FileType type;

        while (dir.GetNext(filename, sizeof(filename), type))
        {
            if (type != FileType_File)
            {
                continue;
            }

            int len = strlen(filename);

            if (len == 13 && filename[0] == 'L' && StrEqual(filename[9], ".log"))
            {
                bool isDateDigits = true;

                for (int i = 1; i <= 8; i++)
                {
                    if (!IsCharNumeric(filename[i]))
                    {
                        isDateDigits = false;
                        break;
                    }
                }

                if (!isDateDigits)
                {
                    continue;
                }

                strcopy(filepath[dirLen], sizeof(filepath) - dirLen, filename);

                if (StrEqual(filepath, this.logFilePath, false))
                {
                    continue;
                }

                bool isExpired = false;
                int fileEpochDays = DailyLog_ParseFilenameEpochDays(filename);

                /* Use authoritative filename calendar date when valid; only fall back to
                 * filesystem ctime when calendar parsing fails so ctime skew never deletes active logs. */
                if (todayEpochDays > 0 && fileEpochDays > 0)
                {
                    isExpired = ((todayEpochDays - fileEpochDays) > this.maxLogDays);
                }
                else
                {
                    int lastModified = GetFileTime(filepath, FileTime_LastChange);

                    if (lastModified != -1 && lastModified < cutoffTime)
                    {
                        isExpired = true;
                    }
                }

                if (isExpired && DeleteFile(filepath))
                {
                    deletedCount++;
                }
            }
        }

        delete dir;

        return deletedCount;
    }

    /**
     * @brief Runs retention cleanup across the active log directory and all tracked historical directories.
     *
     * @param now Current Unix timestamp.
     * @return Total number of expired log files deleted across all tracked directories.
     */
    int CleanAllTrackedLogDirs(int now)
    {
        int deleted = this.CleanOldLogsInDir(this.logDir, now);

        if (this.prevLogDirs == null)
        {
            return deleted;
        }

        char prevDir[PLATFORM_MAX_PATH];
        int count = this.prevLogDirs.Length;

        for (int i = 0; i < count; i++)
        {
            this.prevLogDirs.GetString(i, prevDir, sizeof(prevDir));

            if (!DailyLog_IsProtectedRootDir(prevDir) && !StrEqual(prevDir, this.logDir, false))
            {
                deleted += this.CleanOldLogsInDir(prevDir, now);
            }
        }

        return deleted;
    }

    /**
     * @brief Sanitizes a log directory ConVar, confines paths strictly inside 'logs/', and creates the directory.
     *
     * @param logDir ConVar handle containing the requested relative log directory.
     */
    void UpdateLogDirectory(const ConVar logDir)
    {
        char oldDir[PLATFORM_MAX_PATH];
        strcopy(oldDir, sizeof(oldDir), this.logDir);

        char rawDir[PLATFORM_MAX_PATH];
        if (logDir != null)
        {
            logDir.GetString(rawDir, sizeof(rawDir));
        }
        TrimString(rawDir);
        ReplaceString(rawDir, sizeof(rawDir), "\\", "/");
        char cleanDir[PLATFORM_MAX_PATH];
        char segment[PLATFORM_MAX_PATH];
        int outLen = 0;
        int pos = 0;
        int rawLen = strlen(rawDir);
        bool invalidPath = false;

        while (pos <= rawLen)
        {
            int nextSlash = FindCharInString(rawDir[pos], '/');
            int segLen = (nextSlash == -1) ? (rawLen - pos) : nextSlash;

            if (segLen >= sizeof(segment))
            {
                invalidPath = true;

                break;
            }

            strcopy(segment, segLen + 1, rawDir[pos]);
            TrimString(segment);

            if (segment[0] != '\0' && !StrEqual(segment, "."))
            {
                if (StrEqual(segment, "..") || DailyLog_HasInvalidFolderChars(segment))
                {
                    invalidPath = true;

                    break;
                }

                int trimmedLen = strlen(segment);

                while (trimmedLen > 0 && (segment[trimmedLen - 1] == '.' || segment[trimmedLen - 1] == ' '))
                {
                    segment[--trimmedLen] = '\0';
                }

                if (trimmedLen == 0 || StrEqual(segment, "..") || DailyLog_IsWindowsReservedName(segment))
                {
                    invalidPath = true;

                    break;
                }

                int needed = ((outLen > 0) ? 1 : 0) + trimmedLen;

                if (outLen + needed >= sizeof(cleanDir))
                {
                    invalidPath = true;

                    break;
                }

                if (outLen > 0)
                {
                    cleanDir[outLen++] = '/';
                }

                outLen += strcopy(cleanDir[outLen], sizeof(cleanDir) - outLen, segment);
            }

            if (nextSlash == -1)
            {
                break;
            }

            pos += nextSlash + 1;
        }

        if (invalidPath)
        {
            cleanDir[0] = '\0';
        }

        /* Require a dedicated subdirectory under logs/ (reject bare 'logs' root directory) */
        if (cleanDir[0] == '\0' || DailyLog_IsProtectedRootDir(cleanDir))
        {
            char fallback[PLATFORM_MAX_PATH];
            strcopy(fallback, sizeof(fallback), (this.defaultDir[0] != '\0') ? this.defaultDir : "logs/plugin");

            if (rawDir[0] != '\0')
            {
                LogError("Invalid log directory '%s' (must be a valid path inside 'logs/'). Falling back to '%s'.", rawDir, fallback);
            }

            strcopy(this.logDir, sizeof(this.logDir), fallback);
        }

        else
        {
            strcopy(this.logDir, sizeof(this.logDir), cleanDir);
        }

        if (!this.EnsureLogDirectory(this.logDir))
        {
            LogError("Failed to create or verify isolated log directory '%s' (check OS write permissions).", this.logDir);
            this.logDir[0] = '\0';
            this.logFilePath[0] = '\0';
            this.flushDegraded = true;
        }
        else if (this.currentDate[0] != '\0')
        {
            if (oldDir[0] != '\0' && !StrEqual(oldDir, this.logDir, false))
            {
                this.TrackPreviousLogDir(oldDir, false);
            }
            this.RebuildLogPath();
        }
    }

    /**
     * @brief Updates the active calendar date, schedules the next midnight rollover check, and rotates logs on date change.
     *
     * @param configsExecuted True if server configs have finished executing.
     */
    void UpdateDateAndPaths(bool configsExecuted)
    {
        int now = GetTime();
        char stamp[24];
        /* FormatTime returns void in SourceMod; check strlen(stamp) after formatting */
        FormatTime(stamp, sizeof(stamp), "%Y%m%d %H:%M:%S", now);
        if (strlen(stamp) < 17)
        {
            this.nextMidnight = now + 60;
            return;
        }

        stamp[8] = '\0';
        bool dateChanged = !StrEqual(this.currentDate, stamp);
        strcopy(this.currentDate, sizeof(this.currentDate), stamp);
        int hours = StringToInt(stamp[9]);
        int mins  = StringToInt(stamp[12]);
        int secs  = StringToInt(stamp[15]);
        int secsUntilMidnight = 86400 - (hours * 3600 + mins * 60 + secs);
        this.nextMidnight = now + (secsUntilMidnight > 3600 ? 3600 : secsUntilMidnight);

        if (dateChanged && this.logDir[0] != '\0')
        {
            if (!this.EnsureLogDirectory(this.logDir))
            {
                LogError("Failed to create or verify isolated log directory '%s' (check OS write permissions).", this.logDir);
                this.logDir[0] = '\0';
                this.logFilePath[0] = '\0';
                this.flushDegraded = true;
            }
            else
            {
                this.RebuildLogPath();

                if (configsExecuted)
                {
                    this.CleanAllTrackedLogDirs(now);
                }
            }
        }
    }

    /**
     * @brief Formats and writes a sanitized timestamped line to the active daily log file.
     *
     * Strips ASCII control characters and neutralizes forged mid-line SourceMod timestamps.
     *
     * @param message Formatted log payload without leading timestamp.
     * @return True if the line was written to disk, false if fallback logging is required.
     */
    bool WriteLine(const char[] message)
    {
        if (this.logFilePath[0] == '\0')
        {
            return false;
        }

        char line[DAILY_LOG_MAX_LINE_LENGTH + 32];
        FormatTime(line, sizeof(line), "L %m/%d/%Y - %H:%M:%S: ");
        int lineLen = 24 + strcopy(line[24], sizeof(line) - 24, message);
        if (lineLen >= sizeof(line) - 1)
        {
            DailyLog_TrimIncompleteUtf8(line, 24, sizeof(line) - 1);
            lineLen = strlen(line);
        }

        for (int i = 24; i < lineLen; i++)
        {
            int byteVal = view_as<int>(line[i]) & 0xFF;

            if ((byteVal > 0x00 && byteVal < 0x20) || byteVal == 0x7F)
            {
                line[i] = ' ';
            }
            /* Neutralize UTF-8 C1 control characters (U+0080..U+009F, e.g. NEL U+0085)
             * so SIEM log collectors cannot treat them as record/line delimiters. */
            else if (byteVal == 0xC2 && i + 1 < lineLen)
            {
                int nextByte = view_as<int>(line[i + 1]) & 0xFF;
                if (nextByte >= 0x80 && nextByte <= 0x9F)
                {
                    line[i] = ' ';
                    line[i + 1] = ' ';
                    i++;
                }
            }
            /* Neutralize UTF-8 Line/Paragraph Separators (U+2028..U+2029) and Bidi Overrides (U+202A..U+202E) */
            else if (byteVal == 0xE2 && i + 2 < lineLen)
            {
                int b2 = view_as<int>(line[i + 1]) & 0xFF;
                int b3 = view_as<int>(line[i + 2]) & 0xFF;
                if (b2 == 0x80 && (b3 >= 0xA8 && b3 <= 0xAE))
                {
                    line[i] = ' ';
                    line[i + 1] = ' ';
                    line[i + 2] = ' ';
                    i += 2;
                }
                /* Neutralize UTF-8 Directional Isolates (U+2066..U+2069) to prevent log spoofing */
                else if (b2 == 0x81 && (b3 >= 0xA6 && b3 <= 0xA9))
                {
                    line[i] = ' ';
                    line[i + 1] = ' ';
                    line[i + 2] = ' ';
                    i += 2;
                }
            }
            else if ((byteVal == 'L' || byteVal == 'l') && i + 23 < lineLen && line[i + 1] == ' ')
            {
                /* Use inline ASCII digit checks instead of IsCharNumeric() native calls in hot loop */
                if (('0' <= line[i + 2] && line[i + 2] <= '9') && ('0' <= line[i + 3] && line[i + 3] <= '9')
                    && line[i + 4] == '/'
                    && ('0' <= line[i + 5] && line[i + 5] <= '9') && ('0' <= line[i + 6] && line[i + 6] <= '9')
                    && line[i + 7] == '/'
                    && ('0' <= line[i + 8] && line[i + 8] <= '9') && ('0' <= line[i + 9] && line[i + 9] <= '9')
                    && ('0' <= line[i + 10] && line[i + 10] <= '9') && ('0' <= line[i + 11] && line[i + 11] <= '9')
                    && line[i + 12] == ' ' && line[i + 13] == '-' && line[i + 14] == ' '
                    && ('0' <= line[i + 15] && line[i + 15] <= '9') && ('0' <= line[i + 16] && line[i + 16] <= '9')
                    && line[i + 17] == ':'
                    && ('0' <= line[i + 18] && line[i + 18] <= '9') && ('0' <= line[i + 19] && line[i + 19] <= '9')
                    && line[i + 20] == ':'
                    && ('0' <= line[i + 21] && line[i + 21] <= '9') && ('0' <= line[i + 22] && line[i + 22] <= '9')
                    && line[i + 23] == ':')
                {
                    line[i + 23] = '_';
                    i += 23;
                }
            }
        }

        if (this.logFile == null)
        {
            int now = GetTime();

            if (now < this.nextOpenRetry)
            {
                return false;
            }

            char fullLogDir[PLATFORM_MAX_PATH];
            BuildPath(Path_SM, fullLogDir, sizeof(fullLogDir), "%s", this.logDir);

            if (!DirExists(fullLogDir))
            {
                this.nextOpenRetry = now + 5;
                LogError("Log directory '%s' is missing; refusing to open daily log file.", fullLogDir);

                return false;
            }

            this.logFile = OpenFile(this.logFilePath, "a");

            if (this.logFile == null)
            {
                this.nextOpenRetry = now + 5;
                LogError("Failed to open daily log file '%s' for writing.", this.logFilePath);

                return false;
            }

            this.nextOpenRetry = 0;
        }

        if (this.logFile.WriteLine("%s", line))
        {
            this.logDirty = true;

            return true;
        }

        delete this.logFile;
        this.logDirty = false;
        this.flushDegraded = true;
        this.nextOpenRetry = GetTime() + 5;
        LogError("Failed to write to daily log file '%s'.", this.logFilePath);

        return false;
    }
}

/* ============================================================================
 * Path & Calendar Utility Stocks
 * ============================================================================ */

/**
 * @brief Trims a trailing incomplete multi-byte UTF-8 sequence at endIdx.
 *
 * @param buffer   Null-terminated UTF-8 string buffer.
 * @param startIdx Minimum index to inspect.
 * @param endIdx   Index of the null terminator.
 */
stock void DailyLog_TrimIncompleteUtf8(char[] buffer, int startIdx, int endIdx)
{
    if (endIdx <= startIdx)
    {
        return;
    }

    int i = endIdx - 1;
    while (i > startIdx && (view_as<int>(buffer[i]) & 0xC0) == 0x80)
    {
        i--;
    }

    int lead = view_as<int>(buffer[i]) & 0xFF;
    if ((lead & 0x80) == 0)
    {
        return;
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
    }
}

/**
 * @brief Normalizes slashes and dot segments in a relative filesystem path.
 * @param rawPath Input path string.
 * @param outPath Output buffer for normalized relative path.
 * @param maxlen  Maximum length of outPath.
 */
stock void DailyLog_NormalizeRelativePath(const char[] rawPath, char[] outPath, int maxlen)
{
    strcopy(outPath, maxlen, rawPath);
    TrimString(outPath);
    ReplaceString(outPath, maxlen, "\\", "/");

    while (ReplaceString(outPath, maxlen, "//", "/") > 0) {}

    while (ReplaceString(outPath, maxlen, "/./", "/") > 0) {}

    while (outPath[0] == '/' || (outPath[0] == '.' && outPath[1] == '/'))
    {
        if (outPath[0] == '/')
        {
            strcopy(outPath, maxlen, outPath[1]);
        }
        else
        {
            strcopy(outPath, maxlen, outPath[2]);
        }
    }

    int len = strlen(outPath);
    while (len > 0)
    {
        if (outPath[len - 1] == '/')
        {
            outPath[--len] = '\0';
        }
        else if (len >= 2 && outPath[len - 2] == '/' && outPath[len - 1] == '.')
        {
            len -= 2;
            outPath[len] = '\0';
        }
        else
        {
            break;
        }
    }
}

/**
 * @brief Checks whether a relative directory resolves to the root SourceMod 'logs' folder
 * or lies outside 'logs/'.
 *
 * @param relDir Relative directory path to evaluate.
 * @return True if the path is protected or invalid, false if it is a valid subdirectory of 'logs/'.
 */
stock bool DailyLog_IsProtectedRootDir(const char[] relDir)
{
    if (relDir[0] == '\0')
    {
        return true;
    }

    char norm[PLATFORM_MAX_PATH];
    DailyLog_NormalizeRelativePath(relDir, norm, sizeof(norm));

    if (norm[0] == '\0' || StrEqual(norm, ".") || StrEqual(norm, "logs", false))
    {
        return true;
    }

    /* Reject dot-segment traversal (..) anywhere in normalized relative path (CWE-22) */
    if (StrEqual(norm, "..") || strncmp(norm, "../", 3) == 0 || StrContains(norm, "/..") != -1)
    {
        return true;
    }

    return (strncmp(norm, "logs/", 5, false) != 0);
}

/**
 * @brief Checks whether a path segment contains cross-platform illegal filename characters.
 * @param segment Single directory name segment.
 * @return True if illegal characters are present, false otherwise.
 */
 stock bool DailyLog_HasInvalidFolderChars(const char[] segment)
    {
    for (int i = 0; segment[i] != '\0'; i++)
    {
        switch (segment[i])
        {
            case ':', '*', '?', '"', '<', '>', '|':
            {
                return true;
            }
        }
    }

    return false;
}

/**
 * @brief Checks whether a path segment matches a Windows reserved DOS device name.
 * @param segment Single directory name segment.
 * @return True if the segment matches CON, PRN, AUX, NUL, COM1-9, or LPT1-9.
 */
stock bool DailyLog_IsWindowsReservedName(const char[] segment)
{
    char base[16];
    int baseLen = 0;

    for (int i = 0; segment[i] != '\0' && segment[i] != '.'; i++)
    {
        if (baseLen >= sizeof(base) - 1)
        {
            return false;
        }

        base[baseLen++] = CharToUpper(segment[i]);
    }

    base[baseLen] = '\0';

    if (baseLen == 3)
    {
        return (StrEqual(base, "CON")
            || StrEqual(base, "PRN")
            || StrEqual(base, "AUX")
            || StrEqual(base, "NUL")
        );
    }

    if (baseLen == 4 && base[3] >= '1' && base[3] <= '9')
    {
        return (strncmp(base, "COM", 3) == 0 || strncmp(base, "LPT", 3) == 0);
    }

    return false;
}
/**
 * @brief Converts a proleptic Gregorian civil date to days since the Unix epoch (1970-01-01).
 * @param year  Four-digit year (>= 1970).
 * @param month Month number (1 to 12).
 * @param day   Day of month (1 to 31).
 * @return Days since 1970-01-01, or -1 if the calendar date is invalid.
 */
stock int DailyLog_CivilDateToEpochDays(int year, int month, int day)
{
    if (year < 1970 || month < 1 || month > 12 || day < 1 || day > 31)
    {
        return -1;
    }

    static const int daysInMonth[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int maxDay = daysInMonth[month - 1];

    if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0)))
    {
        maxDay = 29;
    }

    if (day > maxDay)
    {
        return -1;
    }

    int y = year - (month <= 2 ? 1 : 0);
    int era = y / 400;
    int yoe = y - era * 400;
    int doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;

    return era * 146097 + doe - 719468;
}
/**
 * @brief Parses an 'LYYYYMMDD.log' filename into Unix epoch days.
 * @param filename Log filename formatted as 'LYYYYMMDD.log'.
 * @return Days since 1970-01-01, or -1 if invalid.
 */
stock int DailyLog_ParseFilenameEpochDays(const char[] filename)
{
    /* Guard direct stock callers against short or non-numeric filenames */
    if (strlen(filename) < 9)
    {
        return -1;
    }

    for (int i = 1; i <= 8; i++)
    {
        if (!IsCharNumeric(filename[i]))
        {
            return -1;
        }
    }

    int year  = (filename[1] - '0') * 1000
    + (filename[2] - '0') * 100
    + (filename[3] - '0') * 10
    + (filename[4] - '0');
    int month = (filename[5] - '0') * 10 + (filename[6] - '0');
    int day   = (filename[7] - '0') * 10 + (filename[8] - '0');

    return DailyLog_CivilDateToEpochDays(year, month, day);
}
