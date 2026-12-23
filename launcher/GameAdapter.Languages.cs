using System.Text.Json;
using Companion.Launcher.Core;
using Companion.Launcher.Languages;

/// <summary>The Language page (src/bof2_lang.c, docs/LANGUAGES.md): which translations are ready, adding a patch file or
/// the .zip it came in, and achievements off outside the original English.</summary>
public sealed partial class GameAdapter : ILanguageGame
{
    /// <summary>A .zip to take a patch from when settings are applied. Never saved: it reads back empty.</summary>
    public const string PatchZipId = "language.zip";

    private static readonly OptionDefinition PatchZip = OptionDefinition.FilePath(PatchZipId, ModsPage, "Add a translation you downloaded (.zip or .7z)", "",
        PathPicker.File("ZIP and 7z archives", "zip", "7z"),
        "Spanish, Portuguese or German, still packed. It is checked and added; then choose it on the Language page.");

    public string LanguageOptionId => NativeConfig.LanguageId;
    public string? PatchDirectory(ProfileDescriptor profile) => Path.Combine(CurrentFolder(profile), Translations.Folder);

    public IReadOnlyList<LanguageInfo> Languages(ProfileDescriptor profile)
    {
        var installed = Translations.Installed(PatchDirectory(profile)!, CurrentRom(profile));
        return new[] { new LanguageInfo(Translations.English, "English", true, "The game's own language.") }
            .Concat(Translations.All.Select(entry => new LanguageInfo(entry.Code, entry.Name, installed.ContainsKey(entry.Code),
                (installed.TryGetValue(entry.Code, out var file) ? (entry.Code == TranslationFinder.Ryusui ? "Installed" : $"Patch in place ({file})") + ". It has its own saves" : entry.Code == TranslationFinder.Definitive ? "The Translations and mods page gets and adds it for you" : "Add the patch you downloaded: here, or as a .zip on the Translations and mods page")
                    + (entry.OwnCode ? ". Some options do not work in it; they are greyed out and say why" : "") + FirstStart(entry),
                entry.Credit, KeepsAchievements: false)))
            .ToList();
    }

    public LanguagePatchMatch IdentifyPatch(ProfileDescriptor profile, string path)
    {
        var rom = CurrentRom(profile);
        if (RomCheck.Check(rom).Kind != RomCheck.Kind.Usa) throw new InvalidDataException(NoRom);
        var entry = Translations.Identify(RomCheck.ReadData(rom), File.ReadAllBytes(path))
            ?? throw new InvalidDataException("The game does not know this patch. " + Translations.Accepted);
        return new(entry.Code, entry.Name);
    }

    /// <summary>These two check the ROM once, about half a minute, and then wait for Start.</summary>
    private static string FirstStart(Translations.Entry entry) =>
        entry.Code is "en-ryusui" or "en-definitive" or "de" ? ". Its first start checks itself for half a minute; then press Start" : "";

    private const string NoRom = "Choose your Breath of Fire II (USA) ROM on the Game page first: a patch is checked against it.";

    private static string? ZipProblem(IReadOnlyDictionary<string, JsonElement> values)
    {
        if (!values.TryGetValue(PatchZipId, out var value) || value.GetString() is not { Length: > 0 } zip) return null;
        var rom = values.TryGetValue(RomId, out var r) ? r.GetString() ?? "" : "";
        if (RomCheck.Check(rom).Kind != RomCheck.Kind.Usa) return NoRom;
        try { Translations.ReadZip(zip, rom); return null; }
        catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException or ArgumentException or NotSupportedException)
        { return PatchZip.Label + ": " + ZipError(error); }
    }

    private static string ZipError(Exception error) => error is InvalidDataException && !error.Message.StartsWith("This ", StringComparison.Ordinal)
        ? "That file is not a .zip or .7z the launcher can read." : error.Message;

    private static void AddFromZip(string folder, IReadOnlyDictionary<string, JsonElement> values)
    {
        if (!values.TryGetValue(PatchZipId, out var value) || value.GetString() is not { Length: > 0 } zip) return;
        foreach (var (name, patch, _) in Translations.ReadZip(zip, values[RomId].GetString()!)) KeepPatch(folder, name, patch);
    }

    private static void KeepPatch(string folder, string name, byte[] patch)
    {
        var languages = Path.Combine(folder, Translations.Folder);
        Directory.CreateDirectory(languages);
        var temporary = Path.Combine(languages, name + ".adding");
        File.WriteAllBytes(temporary, patch);
        File.Move(temporary, Path.Combine(languages, name), overwrite: true);
    }

    private static string Chosen(IReadOnlyDictionary<string, JsonElement> values) =>
        values.TryGetValue(NativeConfig.LanguageId, out var value) ? value.GetString() ?? Translations.English : Translations.English;

    /// <summary>What the Play page adds when the chosen language has no patch yet.</summary>
    private static string LanguageNote(string folder, IReadOnlyDictionary<string, JsonElement> values, string rom)
    {
        var code = Chosen(values);
        if (Translations.Find(code) is not { } entry) return "";
        return Translations.Installed(Path.Combine(folder, Translations.Folder), rom).ContainsKey(code) ? $" Language: {entry.Name}."
            : $" {entry.Name} needs its patch ({ModsPage} page). Until then the game plays in English.";
    }

    /// <summary>A translation, the randomizer and Archipelago turn achievements off, as the game does.</summary>
    public string? BlockedReason(ProfileDescriptor profile, IReadOnlyDictionary<string, JsonElement> values) =>
        Translations.Find(Chosen(values)) is { } entry
            ? $"Achievements need the original English game. {entry.Name} turns them off while you play in it. Choose English on the Language page to earn them."
            : values.TryGetValue("ap.enabled", out var ap) && ap.GetString() == "on" ? "Achievements are off in an Archipelago game. Turn Archipelago off on its page to earn them."
            : values.TryGetValue("rando.enabled", out var rando) && rando.GetString() == "on" ? "Achievements are off with the randomizer. Turn it off on its page to earn them."
            : null;
}
