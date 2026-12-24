using Avalonia;
using Avalonia.Controls;
using Avalonia.Platform.Storage;
using Companion.Launcher.Avalonia;
using Companion.Launcher.Core;

/// <summary>The Companion on Linux: the same adapter as Windows, on the kit's Avalonia window.</summary>
internal static class Program
{
    [STAThread]
    private static void Main(string[] args)
    {
        string? game = null;
        var rest = new List<string>();
        for (var i = 0; i < args.Length; i++)
            if (args[i] == "--game" && i + 1 < args.Length) game = args[++i];
            else rest.Add(args[i]);
        args = rest.ToArray();
        AppImageHome.Leave(game ?? AppContext.BaseDirectory);
        if (DirectPlay.IsRequested(args) && DirectPlay.Run(new LauncherController(new GameAdapter(gameFolder: game)), Console.Error) is { } exitCode) { Environment.ExitCode = exitCode; return; }
        HostPlatform.PickZip = PickPackAsync;
        CompanionApp.AdapterFactory = () => ToolWords.Watch(new GameAdapter(gameFolder: game));
        AppBuilder.Configure<CompanionApp>().UsePlatformDetect().WithInterFont().StartWithClassicDesktopLifetime(args);
    }
    /// <summary>The system's own file window. It gives the player's file itself, not a copy.</summary>
    private static async Task<string?> PickPackAsync(object? owner, string title)
    {
        if (TopLevel.GetTopLevel(owner as Visual) is not { } window) return null;
        var files = await window.StorageProvider.OpenFilePickerAsync(new FilePickerOpenOptions
        {
            Title = title, FileTypeFilter = new[] { new FilePickerFileType("Music packs") { Patterns = new[] { "*.zip", "*.pcm" } } },
        });
        return files.Count > 0 ? files[0].TryGetLocalPath() : null;
    }
}
