using System.Diagnostics;
using System.Text.Json;
using Companion.Launcher.Core;
using Companion.Launcher.Languages;
#if WINDOWS
using Microsoft.Win32;
#endif

/// <summary>
/// The Tools page's one button for Ryusui's translation: it takes the patch from the Downloads folder and switches the
/// game to it, or opens the page it comes from when it is not there yet. The patch is never part of this project and is
/// never downloaded by it: the player fetches it from its own page.
/// </summary>
public static class TranslationFinder
{
    public const string Ryusui = "en-ryusui", GetId = "language.ryusui", AddId = "language.ryusui-add";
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
                    .Where(file => file.Length is > 0 and <= LanguagePatches.MaximumBytes && (Translations.IsPatchName(file.Name) || file.Extension.Equals(".zip", StringComparison.OrdinalIgnoreCase))).ToList();
            }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException) { return Array.Empty<FileInfo>(); }
        }
    }

    /// <summary>The patch for <paramref name="code"/> in one file, a .zip or the patch itself; null when it holds another.</summary>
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
    private const string RyusuiTitle = "Ryusui's English translation";

    private LauncherTool[] LanguageTools => new[]
    {
        new LauncherTool(TranslationFinder.GetId, RyusuiTitle + (HostPlatform.Mobile ? ": 1. get it" : ""),
            HostPlatform.Mobile
                ? "Optional: play in the new English translation by Ryusui and d4s. This opens its download page. Download version 1.2b, leave it zipped, then come back for step 2."
                : "Optional: play in the new English translation by Ryusui and d4s. Finds its download (version 1.2b) in your Downloads folder, adds it and switches the game to it. If it is not there yet, this opens the download page: download it, leave it zipped, and press this again.",
            GetRyusuiAsync),
        new LauncherTool(TranslationFinder.AddId, RyusuiTitle + ": 2. add it", "Choose the zip you downloaded. It is checked and added, and the game switches to it.", AddRyusuiAsync),
    };

    private async Task<LauncherToolResult> GetRyusuiAsync(LauncherToolContext context)
    {
        if (RyusuiRom(context.Profile) is not { } rom) return LauncherToolResult.Failure(NoRom);
        if (Translations.Installed(PatchDirectory(context.Profile)!, rom).ContainsKey(TranslationFinder.Ryusui)) return UseRyusui(context.Profile, "It is already added.");
        if (!HostPlatform.Mobile)
        {
            context.Progress?.Report(new OperationProgress("Looking in your Downloads folder..."));
            if (await Task.Run(() => TranslationFinder.Find(TranslationFinder.Ryusui, rom, TranslationFinder.Downloads(), context.CancellationToken)) is { } found)
            {
                KeepPatch(CurrentFolder(context.Profile), found.Name, found.Patch);
                return UseRyusui(context.Profile, $"Added from {Path.GetFileName(found.File)}.");
            }
        }
        if (!TranslationFinder.Open(TranslationFinder.RyusuiPage)) return LauncherToolResult.Failure("Could not open the browser. The page is " + TranslationFinder.RyusuiPage.AbsoluteUri);
        return LauncherToolResult.Success("The download page is open in your browser. Download version 1.2b, leave it zipped, " + (HostPlatform.Mobile ? "then use step 2 below." : "then press this button again."));
    }

    private async Task<LauncherToolResult> AddRyusuiAsync(LauncherToolContext context)
    {
        if (RyusuiRom(context.Profile) is not { } rom) return LauncherToolResult.Failure(NoRom);
        if (HostPlatform.PickZip is not { } pick || await pick(context.Owner, "Choose the translation's ZIP file") is not { } path) return LauncherToolResult.Success("Nothing was changed.");
        try
        {
            if (await Task.Run(() => TranslationFinder.Take(TranslationFinder.Ryusui, rom, path)) is not { } found) return LauncherToolResult.Failure("That is another translation. Add it on the Language page.");
            KeepPatch(CurrentFolder(context.Profile), found.Name, found.Patch);
            return UseRyusui(context.Profile, "Added.");
        }
        catch (InvalidDataException error) { return LauncherToolResult.Failure(error.Message.StartsWith("This zip", StringComparison.Ordinal) ? error.Message : "That file is not a .zip the launcher can read."); }
        finally { if (HostPlatform.Mobile) File.Delete(path); }   // the picker's private copy
    }

    private string? RyusuiRom(ProfileDescriptor profile) => CurrentRom(profile) is { } rom && RomCheck.Check(rom).Kind == RomCheck.Kind.Usa ? rom : null;

    /// <summary>Sets the language, so there is nothing left to do but press Play.</summary>
    private LauncherToolResult UseRyusui(ProfileDescriptor profile, string how)
    {
        const string first = " Press Play. Its first start checks itself for about half a minute; then press Start.";
        var now = ReadSettings(profile);
        if (Chosen(now.Values) == TranslationFinder.Ryusui) return LauncherToolResult.Success(how + " The language is English (Ryusui)." + first);
        var values = now.Values.ToDictionary(pair => pair.Key, pair => pair.Value, StringComparer.Ordinal);
        values[NativeConfig.LanguageId] = OptionValue.From(TranslationFinder.Ryusui);
        try { ApplySettings(profile, values, now.Revision); }
        catch (Exception error) when (error is IOException or InvalidOperationException or UnauthorizedAccessException or SettingsValidationException)
        { return LauncherToolResult.Failure(how + " The language could not be switched: " + error.Message + " Choose English (Ryusui) on the Language page."); }
        return LauncherToolResult.Success(how + " The language is now English (Ryusui). It has its own saves." + first);
    }
}
