using System.Security.Cryptography;
using Companion.Launcher.Core;

/// <summary>
/// The launcher's own look: the project's logo (docs/images/logo.png, built into the launcher) and colours taken from
/// it. Nothing is taken from the game.
/// </summary>
public static class KeyArt
{
    // The lettering's shadow, its fire, and the blue of the II.
    public const string Background = "#10152B", Surface = "#1C2445", Accent = "#F79A3A", Text = "#F4F1EE", Muted = "#B1B9D3", Rule = "#4AA5F2", Title = "#FFC27A";

    public static string LogoPath(string dataRoot) => Path.Combine(dataRoot, GameAdapter.GameId, "art", "logo.png");

    public static LauncherTheme Theme(string dataRoot) => new(Background, Surface, Accent, Text, Muted)
    {
        Logo = EnsureLogo(dataRoot),
        Kicker = "Super Nintendo · Recompiled",
        TitleColor = Title,
        RuleColor = Rule,
        DisplayFont = DisplayFont(),
    };

    /// <summary>Constantia Bold, which comes with Windows; without it the launcher uses its normal typeface.</summary>
    private static string? DisplayFont()
    {
        var path = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Fonts), "constanb.ttf");
        return File.Exists(path) ? path : null;
    }

    /// <summary>The logo as a file in the data folder, where the launcher library wants it; written again when it changed. Null when it cannot be written; the page then shows the name as text.</summary>
    public static string? EnsureLogo(string dataRoot)
    {
        var path = LogoPath(dataRoot);
        using var source = typeof(KeyArt).Assembly.GetManifestResourceStream("logo.png")!;
        if (File.Exists(path) && new FileInfo(path).Length == source.Length) return path;
        var part = path + "." + Convert.ToHexString(RandomNumberGenerator.GetBytes(4)) + ".part";
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            using (var file = File.Create(part)) source.CopyTo(file);
            File.Move(part, path, overwrite: true);
            return path;
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException)
        {
            try { File.Delete(part); } catch (Exception e) when (e is IOException or UnauthorizedAccessException) { }
            return File.Exists(path) ? path : null;
        }
    }
}
