using System.IO.Compression;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Companion.Launcher.Core;

/// <summary>
/// The player's two optional files for GBA pictures: their own Breath of Fire II (USA) GBA ROM, or GoodLuckTrying's
/// portrait patch. The game reads them itself at every start (src/bof2_gba.c); here they are only checked, by the same
/// rules, so that a wrong file is refused beside its row instead of quietly doing nothing.
/// </summary>
public static class GbaFiles
{
    public const string RomSha256 = "ea3b2e4c8d0d8bc9ff2f3eff7b62cc94d914764e5de3a3256a93366a5970a821", GameCode = "AB2E";
    public const uint PatchCrc32 = 0xD9872A08, OtherPatchCrc32 = 0xBAB17F44;
    private const int RomSize = 4194304, PatchLimit = 4 << 20;

    public sealed record Result(bool Good, string Message);
    private static readonly object Gate = new();
    private static readonly Dictionary<string, Result> Cache = new();

    public static Result CheckRom(string? path) => Check("rom", path, RomSize, "GBA ROM", Rom);
    public static Result CheckPatch(string? path) => Check("patch", path, PatchLimit, "portrait patch", Patch);

    private static Result Check(string kind, string? path, long most, string what, Func<byte[], Result> judge)
    {
        if (string.IsNullOrWhiteSpace(path)) return new(false, $"No {what} chosen yet.");
        if (path.Contains('#')) return new(false, "The game cannot read a path with # in it. Rename the folder or file.");
        if (!Path.IsPathFullyQualified(path) || !File.Exists(path)) return new(false, $"The {what} was not found: {path}");
        try
        {
            var info = new FileInfo(path);
            var key = $"{kind}|{info.FullName}|{info.Length}|{info.LastWriteTimeUtc.Ticks}";
            lock (Gate) if (Cache.TryGetValue(key, out var known)) return known;
            var result = info.Length > most ? judge(Array.Empty<byte>()) : judge(File.ReadAllBytes(path));
            lock (Gate) Cache[key] = result;
            return result;
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException) { return new(false, $"Cannot read the {what}: {error.Message}"); }
    }

    private static Result Rom(byte[] bytes)
    {
        if (bytes.Length != RomSize || Encoding.ASCII.GetString(bytes, 0xAC, 4) != GameCode)
            return new(false, "This is not the Breath of Fire II (USA) ROM for Game Boy Advance. The European and Japanese ones do not work.");
        return Convert.ToHexString(SHA256.HashData(bytes)).Equals(RomSha256, StringComparison.OrdinalIgnoreCase)
            ? new(true, "GBA ROM verified: Breath of Fire II (USA).")
            : new(false, "This GBA ROM was changed or copied badly. Use a clean, unpatched one.");
    }

    private static uint Crc32(byte[] bytes)
    {
        var crc = ~0u;
        foreach (var b in bytes) { crc ^= b; for (var k = 0; k < 8; k++) crc = crc >> 1 ^ ((crc & 1) != 0 ? 0xEDB88320u : 0); }
        return ~crc;
    }

    private static Result Patch(byte[] bytes)
    {
        var sums = new List<uint> { Crc32(bytes) };
        try
        {
            using var zip = new ZipArchive(new MemoryStream(bytes), ZipArchiveMode.Read);
            sums.AddRange(zip.Entries.Select(entry => entry.Crc32));
        }
        catch (InvalidDataException) { }
        if (sums.Contains(PatchCrc32)) return new(true, "Portrait patch verified: GBA Portraits 1.2 by GoodLuckTrying (USA).");
        return new(false, sums.Contains(OtherPatchCrc32) ? "This patch is for the European or Japanese game. Choose the USA .ips, or the whole zip."
            : "This is not GBA Portraits 1.2 by GoodLuckTrying. Choose its USA .ips file, or the zip it comes in.");
    }
}

public sealed partial class GameAdapter
{
    public IReadOnlyList<LauncherTool> Tools => new[]
    {
        new LauncherTool("gba-check", "Check GBA files", "Says whether the two files above are the right ones.", CheckGbaAsync,
            RequiresCleanDraft: false, Section: NativeConfig.GbaPage) { After = NativeConfig.PatchId },
    };

    private static string Value(IReadOnlyDictionary<string, JsonElement> values, string id) =>
        values.TryGetValue(id, out var v) && v.ValueKind == JsonValueKind.String ? v.GetString()!.Trim().Trim('"') : "";

    /// <summary>Why a change to the GBA rows is refused, or null. Only what changed is judged: a file that went missing later
    /// never keeps the player from saving something else (the game then shows the SNES pictures).</summary>
    internal static string? GbaProblem(IReadOnlyDictionary<string, JsonElement> before, IReadOnlyDictionary<string, JsonElement> after)
    {
        string rom = Value(after, NativeConfig.GbaRomId), patch = Value(after, NativeConfig.PatchId);
        if (rom.Length > 0 && rom != Value(before, NativeConfig.GbaRomId) && GbaFiles.CheckRom(rom) is { Good: false } badRom) return "Your GBA ROM: " + badRom.Message;
        if (patch.Length > 0 && patch != Value(before, NativeConfig.PatchId) && GbaFiles.CheckPatch(patch) is { Good: false } badPatch) return "Portrait patch: " + badPatch.Message;
        if (Value(after, NativeConfig.PortraitsId) == "1" && Value(before, NativeConfig.PortraitsId) != "1" && !GbaFiles.CheckRom(rom).Good && !GbaFiles.CheckPatch(patch).Good)
            return "Portraits: choose your GBA ROM or the portrait patch first.";
        if (Value(after, NativeConfig.BattleUiId) == "1" && Value(before, NativeConfig.BattleUiId) != "1" && !GbaFiles.CheckRom(rom).Good)
            return "Battle screen: choose your GBA ROM first.";
        return null;
    }

    private Task<LauncherToolResult> CheckGbaAsync(LauncherToolContext context)
    {
        string rom = Value(context.Values, NativeConfig.GbaRomId), patch = Value(context.Values, NativeConfig.PatchId);
        var results = new List<GbaFiles.Result>();
        if (rom.Length > 0 || patch.Length == 0) results.Add(GbaFiles.CheckRom(rom));
        if (patch.Length > 0) results.Add(GbaFiles.CheckPatch(patch));
        var text = string.Join(" ", results.Select(r => r.Message));
        return Task.FromResult(results.All(r => r.Good) ? LauncherToolResult.Success(text) : LauncherToolResult.Failure(text));
    }
}
