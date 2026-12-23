using Companion.Launcher.Core;

/// <summary>
/// What differs between the systems this one adapter serves: Windows (WinForms shell) and Android (android\, the kit's
/// Avalonia shell). Options a system has no use for are not shown there; their values stay in the game's files untouched.
/// </summary>
public static class HostPlatform
{
    public static bool Mobile { get; } = OperatingSystem.IsAndroid();
    /// <summary>The launch route the Android host accepts instead of a program path.</summary>
    public const string PackageRoute = "game";
    /// <summary>Set by the Android host: whether the game's own process is alive.</summary>
    public static Func<bool>? PackageGameRunning { get; set; }
    /// <summary>Set by the Android host: the system's file picker, for a tool that asks for a ZIP. It gets the tool's
    /// owner and a title, and gives a private copy the caller deletes, or null when the player cancels.</summary>
    public static Func<object?, string, Task<string?>>? PickZip { get; set; }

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
    /// <summary>For the tests: the rows a phone hides by name.</summary>
    public static IEnumerable<string> PhoneHides => DesktopOnly.Concat(WindowsVoice);
    private static readonly HashSet<string> KeyboardSections = new() { "Hotkeys", "Keyboard", "Save states" };
    /// <summary>Tools that work on an Archipelago install, which only a computer has.</summary>
    private static readonly HashSet<string> DesktopTools = new() { "ap-next", "ap-install", "ap-yaml" };

    public static bool Offers(OptionDefinition option) => Offers(option, OperatingSystem.IsWindows(), Mobile);
    public static bool Offers(OptionDefinition option, bool windows, bool mobile) =>
        (windows || !WindowsVoice.Contains(option.Id)) && !(mobile && (DesktopOnly.Contains(option.Id) || KeyboardSections.Contains(option.Section)));
    public static bool Offers(LauncherTool tool) => Offers(tool, Mobile);
    public static bool Offers(LauncherTool tool, bool mobile) => !(mobile && DesktopTools.Contains(tool.Id));
}
