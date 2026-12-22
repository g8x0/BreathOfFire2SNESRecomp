using Companion.Launcher.Core;

/// <summary>
/// The ROM this port plays: Breath of Fire II (USA). The numbers mirror rom_identity.txt at the repo root. Only the
/// player's own file is read; nothing is copied or stored.
/// </summary>
public static class RomCheck
{
    public const string FileName = "Breath of Fire II (USA).sfc";
    public const string Sha256 = "fede9d4aec8c35ed11e2868c3c517bce53ee3e6af724085c92500e99e43e63de";
    public const string Sha1 = "1f7707e606b7e9fa8fb3908bbddfcb5dea93d776";
    public const string Md5 = "e1ff1ed4ad5dbdbe86774920dfb5e9d4";
    public const string Crc32 = "67cdacc5";
    public const long Size = 3145728;
    /// <summary>RetroAchievements game 450, the SNES set. (2430 is the Game Boy Advance version.)</summary>
    public const int RetroAchievementsGameId = 450;

    public enum Kind { Missing, Usa, Other, Unreadable }
    public sealed record Result(Kind Kind, string Message, RomIdentityResult? Identity);

    private static readonly object Gate = new();
    private static (string Key, Result Value)? cache;

    /// <summary>Checks a ROM file. The answer is remembered until the file's path, size or time changes.</summary>
    public static Result Check(string path)
    {
        if (string.IsNullOrWhiteSpace(path) || !Path.IsPathFullyQualified(path) || !File.Exists(path))
            return new(Kind.Missing, "Choose your Breath of Fire II (USA) ROM to begin.", null);
        string key;
        long length;
        try { var info = new FileInfo(path); length = info.Length; key = info.FullName + "|" + length + "|" + info.LastWriteTimeUtc.Ticks; }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException) { return new(Kind.Unreadable, "Cannot read the ROM: " + error.Message, null); }
        lock (Gate) if (cache is { } hit && hit.Key == key) return hit.Value;
        Result result;
        try
        {
            // A 512-byte copier header is skipped, as the game does.
            var identity = RomIdentity.Compute(path, CopierHeaderRule.Snes512);
            result = identity.Sha256 == Sha256 ? new(Kind.Usa, "USA ROM verified.", identity) : new(Kind.Other, Refusal(length), identity);
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or InvalidDataException)
        {
            result = new(Kind.Unreadable, "Cannot use this ROM: " + error.Message, null);
        }
        lock (Gate) cache = (key, result);
        return result;
    }

    /// <summary>The ROM's data without a copier header, for checking a translation patch.</summary>
    public static byte[] ReadData(string path)
    {
        var bytes = File.ReadAllBytes(path);
        return bytes.Length == Size + 512 ? bytes[512..] : bytes;
    }

    private static string Refusal(long length) => length is Size or Size + 512
        ? "This file has the right size but is not the original Breath of Fire II (USA) ROM. It may be another region's version or a patched copy. Use a clean, unpatched dump: translations are added on the Language page."
        : $"This is not the Breath of Fire II (USA) ROM: that one is {Size:N0} bytes and this file is {length:N0}. Use a clean, unpatched dump.";
}
