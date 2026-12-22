using System.IO.Compression;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using Companion.Launcher.Core;

/// <summary>Palette packs (src/bof2_palette.c, docs/PALETTE_PACKS.md): the packs in the game's packs folder, and adding
/// one from its .txt file, from the .zip it came in, or every one in a folder.</summary>
public static partial class PalettePacks
{
    public const string Folder = "packs", Off = "off";
    private const int MaximumBytes = 1 << 20, MaximumPacks = 63, MaximumName = 59;

    /// <summary>The game reads a pack line the same way. A listing written by SAVE PALETTES has only commented lines, so it is no pack.</summary>
    [GeneratedRegex(@"^[ \t]*slot[ \t]+(any|\d|1[0-5])[ \t]+[0-9A-Fa-f]{1,8}([ \t]+([0-7]?[0-9A-Fa-f]{1,3}|-)){16}[ \t]*(#.*)?\r?$", RegexOptions.Multiline)]
    private static partial Regex PaletteLine();
    [GeneratedRegex(@"[^A-Za-z0-9 _.()+-]")] private static partial Regex Unsafe();

    public static bool IsPack(string text) => PaletteLine().IsMatch(text);

    public static string[] Installed(string gameFolder)
    {
        try
        {
            var folder = Path.Combine(gameFolder, Folder);
            return gameFolder.Length == 0 || !Directory.Exists(folder) ? Array.Empty<string>()
                : Directory.EnumerateFiles(folder, "*.txt").Select(Path.GetFileNameWithoutExtension).OfType<string>()
                    .Where(name => !name.StartsWith("palettes-", StringComparison.OrdinalIgnoreCase) && name.Length <= MaximumName)
                    .Order(StringComparer.OrdinalIgnoreCase).Take(MaximumPacks).ToArray();
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or ArgumentException) { return Array.Empty<string>(); }
    }

    public static ChoiceItem Choice(string name) => new(name, name.Replace('_', ' '));

    /// <summary>The packs in a .txt, a .zip or a folder: file name without .txt, and contents. Nothing found is an error in plain words.</summary>
    public static IReadOnlyList<(string Name, byte[] Data)> Read(string path)
    {
        var found = new List<(string, byte[])>();
        void Take(string file, Func<byte[]> read)
        {
            if (!file.EndsWith(".txt", StringComparison.OrdinalIgnoreCase) || found.Count >= MaximumPacks) return;
            var data = read();
            if (!IsPack(Encoding.UTF8.GetString(data))) return;
            var name = Unsafe().Replace(Path.GetFileNameWithoutExtension(file), "").Trim(' ', '.');
            if (name.StartsWith("palettes-", StringComparison.OrdinalIgnoreCase)) name = "pack " + name;
            if (name.Length > MaximumName) name = name[..MaximumName].Trim();
            if (name.Length == 0 || name.Equals(Off, StringComparison.OrdinalIgnoreCase)) name = "pack";
            if (!found.Any(pack => pack.Item1.Equals(name, StringComparison.OrdinalIgnoreCase))) found.Add((name, data));
        }
        if (Directory.Exists(path))
        {
            foreach (var file in Directory.EnumerateFiles(path, "*.txt").Order(StringComparer.OrdinalIgnoreCase))
                if (new FileInfo(file).Length <= MaximumBytes) Take(file, () => File.ReadAllBytes(file));
        }
        else if (path.EndsWith(".zip", StringComparison.OrdinalIgnoreCase))
        {
            using var zip = ZipFile.OpenRead(path);
            foreach (var entry in zip.Entries.Where(e => e.Name.Length > 0 && e.Length <= MaximumBytes))
                Take(entry.Name, () =>
                {
                    using var from = entry.Open();
                    using var to = new MemoryStream();
                    var buffer = new byte[8192];
                    for (int n; (n = from.Read(buffer)) > 0;)
                    {
                        if (to.Length + n > MaximumBytes) throw new InvalidDataException("a file in it is larger than it says.");
                        to.Write(buffer, 0, n);
                    }
                    return to.ToArray();
                });
        }
        else if (new FileInfo(path).Length <= MaximumBytes) Take(path, () => File.ReadAllBytes(path));
        if (found.Count == 0) throw new InvalidDataException("no palette pack found there. A pack is a text file with lines that begin with \"slot\".");
        return found;
    }

    public static void Write(string gameFolder, IEnumerable<(string Name, byte[] Data)> packs)
    {
        var folder = Path.Combine(gameFolder, Folder);
        Directory.CreateDirectory(folder);
        foreach (var (name, data) in packs)
        {
            var temporary = Path.Combine(folder, name + ".adding");
            File.WriteAllBytes(temporary, data);
            File.Move(temporary, Path.Combine(folder, name + ".txt"), overwrite: true);
        }
    }
}

public sealed partial class GameAdapter
{
    /// <summary>Where to take packs from when settings are applied. Never saved: both read back empty.</summary>
    public const string PaletteFileId = "palette.file", PaletteFolderId = "palette.folder";

    private static readonly OptionDefinition[] PaletteSources =
    {
        OptionDefinition.FilePath(PaletteFileId, "Display", "Add a palette pack", "", PathPicker.File("Palette packs", "txt", "zip"),
            "Its .txt file, or the .zip it came in. It is copied and chosen above."),
        OptionDefinition.FolderPath(PaletteFolderId, "Display", "Add a folder of palette packs", "",
            "Copies every pack in a folder. Then choose one above."),
    };

    private static string? Source(IReadOnlyDictionary<string, JsonElement> values, string id) =>
        values.TryGetValue(id, out var value) && value.GetString() is { Length: > 0 } path ? path : null;

    private static IEnumerable<string> PaletteProblems(IReadOnlyDictionary<string, JsonElement> values)
    {
        foreach (var option in PaletteSources)
        {
            if (Source(values, option.Id) is not { } path) continue;
            string? problem = null;
            try { PalettePacks.Read(path); }
            catch (InvalidDataException error) when (error.Message.StartsWith("no palette")) { problem = error.Message; }
            catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException or ArgumentException or NotSupportedException)
            { problem = "that cannot be read."; }
            if (problem is not null) yield return option.Label + ": " + problem;
        }
    }

    /// <summary>Copies the packs. One pack from a file is chosen at once, unless another was picked in the same go.</summary>
    private IReadOnlyDictionary<string, JsonElement> AddPalettes(string folder, IReadOnlyDictionary<string, JsonElement> before, IReadOnlyDictionary<string, JsonElement> values)
    {
        var choices = Definition.Options.First(option => option.Id == NativeConfig.PalettePackId).Choices as List<ChoiceItem>;
        foreach (var option in PaletteSources)
        {
            if (Source(values, option.Id) is not { } path) continue;
            var packs = PalettePacks.Read(path);
            PalettePacks.Write(folder, packs);
            foreach (var (name, _) in packs)
                if (choices is not null && !choices.Any(choice => choice.Value.Equals(name, StringComparison.OrdinalIgnoreCase))) choices.Add(PalettePacks.Choice(name));
            if (option.Id == PaletteFileId && packs.Count == 1 && Same(before[NativeConfig.PalettePackId], values[NativeConfig.PalettePackId]))
                values = new Dictionary<string, JsonElement>(values) { [NativeConfig.PalettePackId] = OptionValue.From(packs[0].Name) };
        }
        return values;
    }
}
