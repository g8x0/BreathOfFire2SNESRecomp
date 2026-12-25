using System.Diagnostics;
using System.Text.Json;
using Companion.Launcher.Core;
using Companion.Launcher.Languages;
#if WINDOWS
using Microsoft.Win32;
#endif

/// <summary>
/// The Translations and mods page's buttons for the two English translations. Ryusui's comes with the release, unchanged and with its readme,
/// as that readme allows: its button switches the game to it and back. The Definitive Edition is the player's own download:
/// its button takes the patch from the Downloads folder and switches the game to it, or opens the page it comes from.
/// </summary>
public static class TranslationFinder
{
    public const string Ryusui = "en-ryusui", RyusuiId = "language.ryusui", OriginalId = "language.original", Definitive = "en-definitive", GetId = "language.definitive", AddId = "language.add", TogetherId = "language.together";
    public static readonly Uri DefinitivePage = new("https://www.romhacking.net/hacks/9157/");
    public static readonly Uri RyusuiPage = new("https://www.romhacking.net/translations/1384/");
    private const int MostFiles = 80;

    /// <summary>For the tests: folders to look in instead of the player's Downloads, and what opens a page.</summary>
    internal static IReadOnlyList<string>? LookIn { get; set; }
    public static Action<Uri>? OpenPage { get; set; }

    /// <summary>The newest file in <paramref name="folders"/> that holds the patch for <paramref name="code"/>, with the patch.</summary>
    public static (string File, string Name, byte[] Patch)? Find(string code, string rom, IEnumerable<string> folders, CancellationToken cancel = default)
    {
        foreach (var file in folders.Where(Directory.Exists).SelectMany(Files).OrderByDescending(file => file.LastWriteTimeUtc).Take(MostFiles))
        {
            cancel.ThrowIfCancellationRequested();
            try { if (Take(code, rom, file.FullName) is { } found) return (file.FullName, found.Name, found.Patch); }
            catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException or NotSupportedException) { }   // another download, not ours to judge
        }
        return null;

        static IEnumerable<FileInfo> Files(string folder)
        {
            try
            {
                return new DirectoryInfo(folder).EnumerateFiles()
                    .Where(file => file.Length is > 0 and <= LanguagePatches.MaximumBytes && (Translations.IsPatchName(file.Name) || file.Extension.ToLowerInvariant() is ".zip" or ".7z")).ToList();
            }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException) { return Array.Empty<FileInfo>(); }
        }
    }

    /// <summary>The patch for <paramref name="code"/> in one file, a .zip, a .7z or the patch itself; null when it holds another.</summary>
    public static (string Name, byte[] Patch)? Take(string code, string rom, string path)
    {
        if (!Translations.IsPatchName(path))
            return Translations.ReadZip(path, rom).Where(item => item.Entry.Code == code).Select(item => ((string, byte[])?)(item.Name, item.Patch)).FirstOrDefault();
        var patch = File.ReadAllBytes(path);
        return Translations.Identify(RomCheck.ReadData(rom), patch)?.Code == code ? (Path.GetFileName(path), patch) : null;
    }

    /// <summary>The Downloads folder, also when the player moved it.</summary>
    public static IReadOnlyList<string> Downloads()
    {
        if (LookIn is not null) return LookIn;
        var home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
        var folders = new List<string>();
#if WINDOWS
        try
        {
            using var key = Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders");
            if (key?.GetValue("{374DE290-123F-4565-9164-39C4925E467B}") is string moved) folders.Add(moved);
        }
        catch (Exception error) when (error is System.Security.SecurityException or UnauthorizedAccessException or IOException) { }
#else
        try
        {
            const string name = "XDG_DOWNLOAD_DIR=";
            var list = Path.Combine(home, ".config", "user-dirs.dirs");
            if (File.Exists(list) && File.ReadLines(list).FirstOrDefault(line => line.StartsWith(name, StringComparison.Ordinal)) is { } line)
                folders.Add(line[name.Length..].Trim().Trim('"').Replace("$HOME", home));
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
#endif
        folders.Add(Path.Combine(home, "Downloads"));
        return folders.Where(Path.IsPathFullyQualified).Distinct(StringComparer.OrdinalIgnoreCase).ToList();
    }

    internal static bool Open(Uri page)
    {
        try
        {
            if (OpenPage is not null) OpenPage(page);
            else using (Process.Start(new ProcessStartInfo(page.AbsoluteUri) { UseShellExecute = true })) { }
            return true;
        }
        catch (Exception error) when (error is System.ComponentModel.Win32Exception or InvalidOperationException or PlatformNotSupportedException) { return false; }
    }
}

public sealed partial class GameAdapter
{
    private const string RyusuiTitle = "Ryusui's English translation", DefinitiveTitle = "Definitive Edition";

    /// <summary>The page for everything that replaces the game's text or rules: the second one, so nobody has to look for it.</summary>
    public const string ModsPage = "Translations and mods";

    private bool Playing(string code) => Now.TryGetValue(NativeConfig.LanguageId, out var chosen) && chosen.ValueKind == JsonValueKind.String && chosen.GetString() == code;
    private bool InEnglish => !Now.TryGetValue(NativeConfig.LanguageId, out var chosen) || chosen.ValueKind != JsonValueKind.String || chosen.GetString() is null or "" or Translations.English;
    private bool Added(string code) => Now.TryGetValue(RomId, out var rom) && rom.GetString() is { Length: > 0 } path && HasPatch(Original, path, code);

    /// <summary>What a tool's button says instead of "Open" (ToolWords puts it there), or null.</summary>
    public string? ButtonFor(string tool) => tool switch
    {
        TranslationFinder.OriginalId => InEnglish ? "It is on" : "Turn on",
        TranslationFinder.RyusuiId => Playing(TranslationFinder.Ryusui) ? "Turn off" : "Turn on",
        TranslationFinder.GetId => !Added(TranslationFinder.Definitive) ? HostPlatform.Mobile ? "Get it" : "Get or add it" : Playing(TranslationFinder.Definitive) ? "Turn off" : "Turn on",
        TranslationFinder.AddId => "Choose file",
        TranslationFinder.TogetherId => "Check mine",
        _ => null,
    };

    private LauncherTool[] LanguageTools => new[]
    {
        new LauncherTool(TranslationFinder.OriginalId, "Original English" + (InEnglish ? ": ON" : ""),
            "The game as it came out. This is the way back from every translation: all the options work again, and the translation stays added.",
            context => Task.FromResult(UseLanguage(context.Profile, Translations.English, "")), Section: ModsPage),
        new LauncherTool(TranslationFinder.RyusuiId, RyusuiTitle + (Playing(TranslationFinder.Ryusui) ? ": ON" : Added(TranslationFinder.Ryusui) ? ": supported and installed" : ": supported"),
            "The new English translation by Ryusui and d4s, version 1.2b. This switches the game to it; press again for the original English.",
            context => Task.FromResult(SwitchRyusui(context)), Section: ModsPage),
        new LauncherTool(TranslationFinder.GetId, DefinitiveTitle + (Added(TranslationFinder.Definitive) ? Playing(TranslationFinder.Definitive) ? ": ON" : ": supported and added" : HostPlatform.Mobile ? ": supported. 1. Get it" : ": supported, free download"),
            HostPlatform.Mobile
                ? "Optional: play ThegreatBen's Definitive Edition (version 2.3), with its new script, music and balance. This opens its download page. Download it, leave it packed, then come back for step 2. Once it is added, this switches it on or off."
                : "Optional: play ThegreatBen's Definitive Edition (version 2.3), with its new script, music and balance. Finds its download in your Downloads folder, adds it and switches the game to it. If it is not there yet, this opens the download page: download it, leave it packed, and press this again. Once it is added, this switches it on or off.",
            GetDefinitiveAsync, Section: ModsPage),
        new LauncherTool(TranslationFinder.AddId, DefinitiveTitle + ": 2. add it", "Choose the file you downloaded. It is checked and added, and the game switches to it.", AddPatchAsync, Section: ModsPage),
        new LauncherTool(TranslationFinder.TogetherId, "What goes together", Conflicts.Together, context => Task.FromResult(CheckTogether(context)), Section: ModsPage) { After = PatchZipId },
    };

    private LauncherToolResult CheckTogether(LauncherToolContext context)
    {
        var values = ReadSettings(context.Profile).Values;
        var playing = $"You play in {Translations.NameOf(Chosen(values))}. ";
        return LauncherToolResult.Success(Conflicts.Waiting(Definition.Options, values) is { Count: > 0 } waiting
            ? $"{playing}On hold, because it does not go together: {Conflicts.List(waiting)}. Their pages say why."
            : playing + "Everything you switched on goes together.");
    }

    private bool HasPatch(ProfileDescriptor profile, string rom, string code) => Translations.Installed(PatchDirectory(profile)!, rom).ContainsKey(code);

    private LauncherToolResult SwitchRyusui(LauncherToolContext context)
    {
        if (UsaRom(context.Profile) is not { } rom) return LauncherToolResult.Failure(NoRom);
        if (Chosen(ReadSettings(context.Profile).Values) == TranslationFinder.Ryusui) return UseLanguage(context.Profile, Translations.English, "");
        if (HasPatch(context.Profile, rom, TranslationFinder.Ryusui)) return UseLanguage(context.Profile, TranslationFinder.Ryusui, "");
        return LauncherToolResult.Failure("This copy of the game came without it. Download the full release again, or get version 1.2b from " + TranslationFinder.RyusuiPage.AbsoluteUri + " and add it on the Language page.");
    }

    private async Task<LauncherToolResult> GetDefinitiveAsync(LauncherToolContext context)
    {
        if (UsaRom(context.Profile) is not { } rom) return LauncherToolResult.Failure(NoRom);
        if (Chosen(ReadSettings(context.Profile).Values) == TranslationFinder.Definitive && HasPatch(context.Profile, rom, TranslationFinder.Definitive)) return UseLanguage(context.Profile, Translations.English, "");
        if (HasPatch(context.Profile, rom, TranslationFinder.Definitive)) return UseLanguage(context.Profile, TranslationFinder.Definitive, "");
        if (!HostPlatform.Mobile)
        {
            context.Progress?.Report(new OperationProgress("Looking in your Downloads folder..."));
            if (await Task.Run(() => TranslationFinder.Find(TranslationFinder.Definitive, rom, TranslationFinder.Downloads(), context.CancellationToken)) is { } found)
            {
                KeepPatch(CurrentFolder(context.Profile), found.Name, found.Patch);
                return UseLanguage(context.Profile, TranslationFinder.Definitive, $"Added from {Path.GetFileName(found.File)}. ");
            }
        }
        if (!TranslationFinder.Open(TranslationFinder.DefinitivePage)) return LauncherToolResult.Failure("Could not open the browser. The page is " + TranslationFinder.DefinitivePage.AbsoluteUri);
        return LauncherToolResult.Success("The download page is open in your browser. Download version 2.3, leave it packed, " + (HostPlatform.Mobile ? "then use step 2 below." : "then press this button again."));
    }

    private async Task<LauncherToolResult> AddPatchAsync(LauncherToolContext context)
    {
        if (UsaRom(context.Profile) is not { } rom) return LauncherToolResult.Failure(NoRom);
        if (HostPlatform.PickPatch is not { } pick || await pick(context.Owner, "Choose the file you downloaded") is not { } path) return LauncherToolResult.Success("Nothing was changed.");
        try
        {
            if (await Task.Run(() => TranslationFinder.Take(TranslationFinder.Definitive, rom, path)) is not { } found)
                return LauncherToolResult.Failure("That is not the Definitive Edition 2.3. Another translation is added on the Language page.");
            KeepPatch(CurrentFolder(context.Profile), found.Name, found.Patch);
            return UseLanguage(context.Profile, TranslationFinder.Definitive, "Added. ");
        }
        catch (InvalidDataException error) { return LauncherToolResult.Failure(ZipError(error)); }
        finally { if (HostPlatform.Mobile) File.Delete(path); }   // the picker's private copy
    }

    private string? UsaRom(ProfileDescriptor profile) => CurrentRom(profile) is { } rom && RomCheck.Check(rom).Kind == RomCheck.Kind.Usa ? rom : null;

    /// <summary>Sets the language, so there is nothing left to do but press Play.</summary>
    private LauncherToolResult UseLanguage(ProfileDescriptor profile, string code, string how)
    {
        var now = ReadSettings(profile);
        var name = Translations.NameOf(code);
        var values = now.Values.ToDictionary(pair => pair.Key, pair => pair.Value, StringComparer.Ordinal);
        values[NativeConfig.LanguageId] = OptionValue.From(code);
        try { ApplySettings(profile, values, now.Revision); }
        catch (Exception error) when (error is IOException or InvalidOperationException or UnauthorizedAccessException or SettingsValidationException)
        { return LauncherToolResult.Failure($"{how}The language could not be switched: {error.Message} Choose {name} on the Language page."); }
        return LauncherToolResult.Success(code == Translations.English ? "Off. The game is in its original English again, with the saves you had there."
            : $"{how}On: {name}. It has its own saves. Press Play."
              + (code == TranslationFinder.Definitive ? "" : " Its first start checks itself for about half a minute; then press Start.")
              + (Conflicts.Waiting(Definition.Options, values) is { Count: > 0 } waiting ? $" On hold while you play it: {Conflicts.List(waiting)}." : ""));
    }
}
