using System.Diagnostics;
using Companion.Launcher.Core;

/// <summary>
/// What differs between the systems this one adapter serves: Windows (WinForms shell), Linux (desktop\) and Android
/// (android\, both on the kit's Avalonia shell). Options a system has no use for are not shown there; their values stay in
/// the game's files untouched, so a folder moved between systems keeps every setting.
/// </summary>
public static class HostPlatform
{
    public static bool Mobile { get; } =
#if PHONE_TEST
        true;   // launcher/tests/phone: the same rows, tools and saving as on Android, on a computer
#else
        OperatingSystem.IsAndroid();
#endif
    /// <summary>The launch route the Android host accepts instead of a program path.</summary>
    public const string PackageRoute = "game";
    /// <summary>Set by the Android host: whether the game's own process is alive.</summary>
    public static Func<bool>? PackageGameRunning { get; set; }
    /// <summary>Set by the Android and Linux hosts: the system's file picker, for a tool that asks for a music pack. It gets
    /// the tool's owner and a title, and gives a path (on Android a private copy the caller deletes), or null when the
    /// player cancels.</summary>
    public static Func<object?, string, Task<string?>>? PickZip { get; set; }
    /// <summary>The same for a translation or hack: a .zip, a .7z or the patch itself.</summary>
    public static Func<object?, string, Task<string?>>? PickPatch { get; set; }

    /// <summary>Set by the Android host: gives the text to the system's share menu, where the player picks who gets it. The
    /// logs are in the app's private storage, which nobody can open otherwise.</summary>
    public static Func<string, bool>? ShareReport { get; set; }
    /// <summary>Set by the Android host: the device, and how the last runs ended according to Android.</summary>
    public static Func<string>? DescribeDevice { get; set; }

    /// <summary>Reading aloud uses the voices of Windows. The captions work everywhere.</summary>
    private static readonly HashSet<string> WindowsVoice = new() { "read.aloud", "read.voice", "read.speed", "read.volume" };
    /// <summary>A phone has one full-screen window and no keyboard, and draws without the desktop shader stage. Tapping
    /// the game's menus is switched on the game's own touch panel. A phone's controllers cannot be listed here.</summary>
    private static readonly HashSet<string> DesktopOnly = new()
    {
        GameAdapter.FolderId, "video.fullscreen", "video.scale", NativeConfig.WindowSizeId, "video.vsync", "video.pacing", "video.nodelay",
        "video.shader", "video.shader_warmup", "video.renderer", "input.keyboard", NativeConfig.PadId, "mouse.enabled", "mouse.pointer",
        "guide.key", "guide.window", ArchipelagoTools.KeyItemsId, ArchipelagoTools.ProgressionId,
    };
    /// <summary>The CRT look stands in for the shaders, which a computer has.</summary>
    private static readonly HashSet<string> PhoneOnly = new() { NativeConfig.ScreenLookId };
    /// <summary>For the tests: the rows a phone hides by name.</summary>
    public static IEnumerable<string> PhoneHides => DesktopOnly.Concat(WindowsVoice);
    private static readonly HashSet<string> KeyboardSections = new() { "Hotkeys", "Keyboard", "Save states" };
    /// <summary>Tools that work on an Archipelago install, which only a computer has.</summary>
    private static readonly HashSet<string> DesktopTools = new() { "ap-next", "ap-install", "ap-yaml" };

    public static bool Offers(OptionDefinition option) => Offers(option, OperatingSystem.IsWindows(), Mobile);
    public static bool Offers(OptionDefinition option, bool windows, bool mobile) =>
        (mobile || !PhoneOnly.Contains(option.Id)) && (windows || !WindowsVoice.Contains(option.Id)) && !(mobile && (DesktopOnly.Contains(option.Id) || KeyboardSections.Contains(option.Section)));
    public static bool Offers(LauncherTool tool) => Offers(tool, Mobile);
    public static bool Offers(LauncherTool tool, bool mobile) => !(mobile ? DesktopTools.Contains(tool.Id) : tool.Id == TranslationFinder.AddId);

    /// <summary>Linux: whether any process runs the program at this path (one of another user's cannot be read and is not ours).</summary>
    public static bool RunsOnLinux(string program)
    {
        foreach (var process in Process.GetProcesses())
            using (process)
            {
                try { if (new FileInfo($"/proc/{process.Id}/exe").LinkTarget == program) return true; }
                catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
            }
        return false;
    }
}
