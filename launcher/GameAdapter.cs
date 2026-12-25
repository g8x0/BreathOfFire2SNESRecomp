using System.Diagnostics;
using System.Globalization;
using System.Text;
using System.Text.Json;
using Companion.Launcher.Core;
using Companion.Launcher.Input;
using Companion.Launcher.Music;
using Companion.Launcher.RetroAchievements;
using Companion.Launcher.Updates;

/// <summary>
/// Breath of Fire II on the Companion launcher. The launcher's own choices (game folder, ROM) are kept in its
/// settings.json; everything else is the game's own files in the game folder, read fresh each time: config.ini and
/// keybinds.ini (NativeConfig), retroachievements.token and saves\.
/// </summary>
public sealed partial class GameAdapter : JsonGameAdapterBase, IRetroAchievementsGame, IControllerAwareGame, IGameSaves, IUpdatableGame, IGameDiagnostics,
    IMusicPackGame, IJukeboxGame, IGameTools, IGamePresets, IGameVersion
{
    public const string GameId = "breath-of-fire-2";
    public const string FolderId = "game.folder", RomId = "rom.path";
    public const string TokenFile = "retroachievements.token";
    public static readonly ProfileDescriptor Original = new("original", "USA", "original");
    private static readonly string[] LauncherKeys = { FolderId, RomId, ArchipelagoTools.KeyItemsId, ArchipelagoTools.ProgressionId };

    /// <summary>The repository's VERSION, which every host project is built with.</summary>
    public string DisplayVersion { get; } = typeof(GameAdapter).Assembly.GetName().Version is { } v ? $"{v.Major}.{v.Minor}.{v.Build}" : "";

    /// <summary>The whole Definitive page in one step. Every option of that page is in both sets.</summary>
    public IReadOnlyList<OptionPreset> Presets { get; } = new[]
    {
        new OptionPreset("definitive-on", "Definitive rules: all on", "The rules and numbers of the Definitive Edition with the original story. The Definitive Edition itself is on the Translations and mods page.",
            NativeConfig.DefinitiveIds.ToDictionary(id => id, id => OptionValue.From(id == "de.share" ? "2" : "1"))),
        new OptionPreset("definitive-off", "Definitive rules: all off", "Turns off every option of the Definitive page: the original rules and numbers.",
            NativeConfig.DefinitiveIds.ToDictionary(id => id, _ => OptionValue.From("0"))),
    };

    /// <summary>The game folder the launcher opened on.</summary>
    public string StartupFolder { get; }

    /// <param name="dataRoot">Where the launcher keeps its own files. Default: COMPANION_DATA_ROOT, else the shared Companion folder.</param>
    /// <param name="gameFolder">The game folder to use instead of the saved one (the --game argument).</param>
    public GameAdapter(string? dataRoot = null, string? gameFolder = null) : this(Prepare(dataRoot, gameFolder)) { }

    private GameAdapter((string Root, string Folder) startup) : base(BuildDefinition(startup.Folder, startup.Root), new[] { Original }, startup.Root)
    {
        StartupFolder = startup.Folder;
        ((PageNotes)Definition.SectionIntros).Note = page => Conflicts.PageNote(page, Definition.Options, Now);
    }

    private static (string, string) Prepare(string? dataRoot, string? gameFolder)
    {
        var root = Path.GetFullPath(dataRoot ?? Environment.GetEnvironmentVariable("COMPANION_DATA_ROOT") ?? CompanionDataPaths.DesktopRoot());
        string? saved = null;
        try { saved = Text(new JsonSettingsStore(Path.Combine(Identity.ProfileDirectory(root, GameId, Original), "settings.json")).Read().Values, FolderId); }
        catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException or JsonException) { }
        return (root, FindGameFolder(gameFolder, saved));
    }

    /// <summary>The --game folder if given; else the folder this launcher sits in, or one a few levels above it, that
    /// holds the game; else the saved one. The launcher's own copy comes first so that after an update (a new version
    /// folder beside the old one) it runs the new game, not the copy it was pointed at before.</summary>
    public static string FindGameFolder(string? requested, string? saved, string? launcherFolder = null)
    {
        if (!string.IsNullOrWhiteSpace(requested)) return Path.GetFullPath(requested);
        for (var directory = new DirectoryInfo(launcherFolder ?? AppContext.BaseDirectory); directory is not null; directory = directory.Parent)
            if (HoldsGame(directory.FullName)) return directory.FullName;
        if (HoldsGame(saved)) return Path.GetFullPath(saved!);
        return saved is { Length: > 0 } && Path.IsPathFullyQualified(saved) ? saved : "";
    }

    // ---- Updates: GitHub releases of this repository, one zip per platform (scripts/package_release.sh, package_linux.sh). ----
    public UpdateSource UpdateSource { get; } = new("rages4calm", "BreathOfFire2SNESRecomp",
        new Dictionary<string, string> { ["windows-x64"] = "breathoffire2-{version}-windows-x64.zip", ["linux-x64"] = "breathoffire2-{version}-linux-x64.zip" },
        OperatingSystem.IsWindows() ? "Breath of Fire II Companion.exe" : "Breath of Fire II Companion");
    public string UpdateDataDirectory => Path.Combine(DataRoot, GameId);

    // No MigrateInstall hook: files the old package did not ship (config.ini, keybinds.ini, rom.cfg, the sign-in token,
    // saves\ ...) are carried to the new version by the library. The release must not ship any file players change.

    public static bool HoldsGame(string? folder) =>
        folder is { Length: > 0 } && Path.IsPathFullyQualified(folder) && File.Exists(Path.Combine(folder, GameProcess.Marker));

    private static bool Usable(string? folder) => folder is { Length: > 0 } && Path.IsPathFullyQualified(folder) && Directory.Exists(folder);

    private static GameDefinition BuildDefinition(string folder, string root)
    {
        var options = new List<OptionDefinition>
        {
            OptionDefinition.FilePath(RomId, "Game", "Your ROM", DefaultRom(folder), PathPicker.File("SNES ROMs", "sfc", "smc"),
                "Your own Breath of Fire II (USA) ROM. Never copied or changed."),
            OptionDefinition.FolderPath(FolderId, "Game", "Game folder", folder,
                "The folder holding the game. Normally already set."),
        };
        options.AddRange(NativeConfig.Options(folder, ConnectedControllers(folder)));
        options.Insert(options.FindIndex(option => option.Section != "Game"), PatchZip);   // its page comes second
        options.InsertRange(options.FindIndex(option => option.Id == NativeConfig.PalettePackId) + 1, PaletteSources);
        // The sounds are made by running the game as a program, which an Android app cannot do.
        var sounds = HostPlatform.Mobile ? null : UiSoundsArt.Ensure(root, folder, DefaultRom(folder));
        var shown = options.Where(HostPlatform.Offers).ToList();
        return new(GameId, "Breath of Fire\u00A0II", "SNES recomp port · USA", shown, Branding: KeyArt.Theme(root) with { Sounds = sounds })
            { SectionIntros = new PageNotes(shown.Select(option => option.Section).Distinct().ToList()) };
    }

    /// <summary>The controllers connected now, as the game names them. Only asked when the game's own SDL3 library is there.</summary>
    private static IReadOnlyList<ControllerDeviceInfo> ConnectedControllers(string folder)
    {
        if (!Usable(folder) || !File.Exists(Path.Combine(folder, OperatingSystem.IsWindows() ? "SDL3.dll" : "libSDL3.so.0"))) return Array.Empty<ControllerDeviceInfo>();
        using var backend = new Sdl3ControllerBackend(new[] { folder });
        return backend.Available ? backend.Poll().ToArray() : Array.Empty<ControllerDeviceInfo>();
    }

    /// <summary>The ROM to suggest: rom.cfg's path if it is the USA ROM, else the usual file name in the game folder.</summary>
    public static string DefaultRom(string folder)
    {
        if (!Usable(folder)) return "";
        var candidates = new List<string>();
        try
        {
            var cached = Path.Combine(folder, "rom.cfg");
            if (File.Exists(cached) && new FileInfo(cached).Length < 8192 &&
                File.ReadAllLines(cached).Select(line => line.Trim().Trim('"')).FirstOrDefault(line => line.Length > 0) is { } line && Path.IsPathFullyQualified(line))
                candidates.Add(line);
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or ArgumentException) { }
        candidates.Add(Path.Combine(folder, RomCheck.FileName));
        return candidates.FirstOrDefault(path => RomCheck.Check(path).Kind == RomCheck.Kind.Usa)
            ?? candidates.FirstOrDefault(File.Exists) ?? (HostPlatform.Mobile ? "" : candidates[^1]);
    }

    // ---------------------------------------------------------------- settings

    private string? readProblem;

    /// <summary>The settings as last read or saved, for the greyed-out rows and the pages' words. A new object for every reading.</summary>
    internal IReadOnlyDictionary<string, JsonElement> Now { get => now; private set { now = value; NowChanged?.Invoke(); } }
    private IReadOnlyDictionary<string, JsonElement> now = new Dictionary<string, JsonElement>();
    /// <summary>Perhaps not on the window's thread.</summary>
    internal event Action? NowChanged;

    public override SettingsSnapshot ReadSettings(ProfileDescriptor profile)
    {
        var stored = base.ReadSettings(profile);
        var values = new Dictionary<string, JsonElement>(StringComparer.Ordinal);
        var folder = Text(stored.Values, FolderId) ?? StartupFolder;
        values[FolderId] = OptionValue.From(folder);
        // A saved ROM path that no longer exists gives way to this copy's own ROM, instead of blocking Play.
        var savedRom = Text(stored.Values, RomId);
        var ownRom = DefaultRom(folder);
        values[RomId] = OptionValue.From(savedRom is null || (!File.Exists(savedRom) && File.Exists(ownRom)) ? ownRom : savedRom);
        var nativeRevision = "none";
        readProblem = null;
        if (Usable(folder))
        {
            try
            {
                var (native, revision) = NativeConfig.Read(folder, Definition.Options);
                foreach (var pair in native) values[pair.Key] = pair.Value;
                nativeRevision = revision;
            }
            catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException or DecoderFallbackException)
            {
                readProblem = "Cannot read the game's settings: " + error.Message;
                nativeRevision = "unreadable";
            }
        }
        foreach (var id in new[] { ArchipelagoTools.KeyItemsId, ArchipelagoTools.ProgressionId })
            if (stored.Values.TryGetValue(id, out var own)) values[id] = own.Clone();
        foreach (var option in Definition.Options) values.TryAdd(option.Id, option.DefaultValue.Clone());
        Now = values;
        return new(values, stored.Revision + "|" + folder + "|" + nativeRevision);
    }

    public override IReadOnlyList<string> ValidateCustom(ProfileDescriptor profile, IReadOnlyDictionary<string, JsonElement> values)
    {
        var errors = new List<string>();
        if (!HostPlatform.Mobile && (!values.TryGetValue(FolderId, out var folder) || !Path.IsPathFullyQualified(folder.GetString() ?? "")))
            errors.Add("Game folder: enter the full path of the folder holding " + GameProcess.ExeName + ".");
        if (!values.TryGetValue(RomId, out var rom) || !(HostPlatform.Mobile && rom.GetString() is "" or null) && !Path.IsPathFullyQualified(rom.GetString() ?? ""))
            errors.Add("Your ROM: enter the full path of your Breath of Fire II (USA) ROM.");
        errors.AddRange(NativeConfig.Problems(values));
        if (ZipProblem(values) is { } zipProblem) errors.Add(zipProblem);
        errors.AddRange(PaletteProblems(values));
        return errors;
    }

    public override void ApplySettings(ProfileDescriptor profile, IReadOnlyDictionary<string, JsonElement> values, string expectedRevision)
    {
        var errors = OptionValidation.Validate(Definition, values).Concat(ValidateCustom(profile, values)).ToArray();
        if (errors.Length > 0) throw new SettingsValidationException(errors);
        Directory.CreateDirectory(ProfileDirectory(profile));
        using var gate = new FileStream(Path.Combine(ProfileDirectory(profile), "game-files.lock"), FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);
        var current = ReadSettings(profile);
        if (current.Revision != expectedRevision) throw new SettingsConflictException();
        // Rows this system does not show keep what the files say.
        var all = values.ToDictionary(pair => pair.Key, pair => pair.Value, StringComparer.Ordinal);
        foreach (var pair in current.Values) all.TryAdd(pair.Key, pair.Value);
        values = all;
        if (GbaProblem(current.Values, values) is { } gba) throw new SettingsValidationException(new[] { gba });
        if (NativeConfig.KeyProblem(current.Values, values) is { } hotkey) throw new SettingsValidationException(new[] { hotkey });

        // The launcher's own file: its two keys, plus anything else a newer launcher saved there.
        var stored = base.ReadSettings(profile);
        var json = stored.Values.Where(pair => !Definition.Options.Any(option => option.Id == pair.Key) || LauncherKeys.Contains(pair.Key))
            .ToDictionary(pair => pair.Key, pair => pair.Value.Clone(), StringComparer.Ordinal);
        foreach (var key in LauncherKeys)
            // A value never chosen stays unsaved, so it keeps following the game folder.
            // One this system does not show (a phone has no folder row and makes no player YAML) may be in none of the three.
            if (values.TryGetValue(key, out var chosen) && (stored.Values.ContainsKey(key) || !current.Values.TryGetValue(key, out var old) || !Same(chosen, old))) json[key] = chosen.Clone();
        var jsonChanged = json.Count != stored.Values.Count || json.Any(pair => !stored.Values.TryGetValue(pair.Key, out var saved) || !Same(saved, pair.Value));
        void WriteJson() { if (jsonChanged) Store(profile).Write(json, stored.Revision); }

        var folder = values[FolderId].GetString()!;
        // A different game folder: save the choice only. Its own settings are read from it next, not overwritten with these.
        if (!SamePath(folder, current.Values[FolderId].GetString()))
        {
            WriteJson();
            return;
        }
        AddFromZip(folder, values);
        values = AddPalettes(folder, current.Values, values);
        var edits = NativeConfig.Plan(folder, current.Values, values);
        if (edits.Count > 0)
        {
            if (!HoldsGame(folder)) throw new InvalidOperationException($"There is no {GameProcess.ExeName} in {folder}. Set the Game folder first.");
            if (readProblem is not null) throw new InvalidOperationException(readProblem);
            if (GameProcess.IsRunning(folder))
                throw new InvalidOperationException("Close the game before changing its settings here. The game saves its own settings when it closes, which would undo these.");
        }
        Commit(edits, WriteJson);
        Now = new Dictionary<string, JsonElement>(values, StringComparer.Ordinal);
    }

    /// <summary>Writes every file, then <paramref name="last"/>. If any step fails, the files already written are put back.</summary>
    internal static void Commit(IReadOnlyList<FileEdit> edits, Action last)
    {
        var done = new List<(FileEdit Edit, string Revision)>();
        try
        {
            foreach (var edit in edits)
            {
                new NativeFileStore(edit.Path).Write(edit.Updated, edit.Revision);
                // It can hold the room password, which only Windows encrypts (Dpapi.cs).
                if (!OperatingSystem.IsWindows() && Path.GetFileName(edit.Path) == NativeConfig.ArchipelagoFile)
                    File.SetUnixFileMode(edit.Path, UnixFileMode.UserRead | UnixFileMode.UserWrite);
                done.Add((edit, NativeFileStore.Revision(edit.Updated)));
            }
            last();
        }
        catch
        {
            foreach (var (edit, revision) in Enumerable.Reverse(done))
                try
                {
                    if (edit.Original is not null) new NativeFileStore(edit.Path).Write(edit.Original, revision);
                    else if (File.Exists(edit.Path) && NativeFileStore.Revision(File.ReadAllBytes(edit.Path)) == revision) File.Delete(edit.Path);
                }
                catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
            throw;
        }
    }

    public override Readiness CheckReady(ProfileDescriptor profile, IReadOnlyDictionary<string, JsonElement> values)
    {
        var folder = FolderIn(values);
        if (!HoldsGame(folder)) return new(false, "Choose the game folder to begin.") { Choose = new[] { FolderId, RomId } };
        var rom = RomCheck.Check(values.TryGetValue(RomId, out var r) ? r.GetString() ?? "" : "");
        if (rom.Kind != RomCheck.Kind.Usa) return new(false, rom.Message) { Choose = new[] { RomId } };
        var summary = new StringBuilder(rom.Message);
        summary.Append(LanguageNote(folder, values, values[RomId].GetString()!));
        if (Conflicts.Waiting(Definition.Options, values) is { Count: > 0 } waiting) summary.Append($" On hold, because it does not go together: {Conflicts.List(waiting)}.");
        if (readProblem is not null) summary.Append(' ').Append(readProblem);
        return new(true, summary.ToString());
    }

    public override LaunchPlan BuildLaunchPlan(ProfileDescriptor profile, IReadOnlyDictionary<string, JsonElement> values, bool resume)
    {
        if (resume) throw new NotSupportedException("This game has no resume.");
        var ready = CheckReady(profile, values);
        if (!ready.Ready) throw new InvalidOperationException(ready.Summary);
        var folder = FolderIn(values);
        return new(HostPlatform.Mobile ? HostPlatform.PackageRoute : Path.Combine(folder, GameProcess.ExeName), folder, new[] { "--no-launcher", "--rom", values[RomId].GetString()! });
    }

    private string FolderIn(IReadOnlyDictionary<string, JsonElement> values) => HostPlatform.Mobile ? StartupFolder : Text(values, FolderId) ?? "";

    /// <summary>The game folder in the saved launcher settings (a new one is used once it is saved).</summary>
    public string CurrentFolder(ProfileDescriptor profile)
    {
        try { return Text(base.ReadSettings(profile).Values, FolderId) ?? StartupFolder; }
        catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException or JsonException) { return StartupFolder; }
    }

    private static string? Text(IReadOnlyDictionary<string, JsonElement> values, string key) =>
        values.TryGetValue(key, out var value) && value.ValueKind == JsonValueKind.String ? value.GetString() : null;

    private static bool Same(JsonElement a, JsonElement b) => a.GetRawText() == b.GetRawText();

    public static bool SamePath(string? a, string? b)
    {
        if (string.IsNullOrEmpty(a) || string.IsNullOrEmpty(b)) return string.IsNullOrEmpty(a) && string.IsNullOrEmpty(b);
        try { return string.Equals(Path.GetFullPath(a).TrimEnd('\\', '/'), Path.GetFullPath(b).TrimEnd('\\', '/'), StringComparison.OrdinalIgnoreCase); }
        catch (Exception error) when (error is ArgumentException or NotSupportedException or PathTooLongException) { return false; }
    }

    // ---------------------------------------------------------------- music (src/bof2_music.c, docs/MUSIC.md)

    public IReadOnlyList<MusicTrack> Tracks => MusicTracks.All;
    public string MusicDirectory(ProfileDescriptor profile) => Path.Combine(CurrentFolder(profile), "music");
    public string TrackFileName(int number) => $"bof2_msu-{number}.pcm";
    public IReadOnlyList<KnownMusicPack> KnownPacks => MusicTracks.Packs;
    public IReadOnlyList<LauncherTool> Tools => LanguageTools.Concat(ApTools).Concat(new[] { MusicTracks.ByTitleTool(this), CheckGbaTool() }).Concat(ReportTools).Where(HostPlatform.Offers).ToArray();

    // ---------------------------------------------------------------- jukebox (src/bof2_jukebox.c, docs/JUKEBOX.md)
    // The game's own --jukebox stdin mode: `rate`, `play`, PCM on stdout, loop/ended JSON on stderr, exit 2 = refusal.

    public IReadOnlyList<MusicTrack> JukeboxTracks => MusicTracks.Jukebox;

    /// <summary>The ROM in the saved launcher settings, else the one the game folder suggests.</summary>
    private string CurrentRom(ProfileDescriptor profile)
    {
        try { return ReadSettings(profile).Values[RomId].GetString() ?? ""; }
        catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException or JsonException) { return DefaultRom(CurrentFolder(profile)); }
    }

    public ProcessStartInfo? JukeboxProcess(ProfileDescriptor profile)
    {
        if (JukeboxUnavailableReason(profile) is not null) return null;
        var folder = CurrentFolder(profile);
        var start = new ProcessStartInfo(Path.Combine(folder, GameProcess.ExeName)) { WorkingDirectory = folder, CreateNoWindow = true };
        foreach (var arg in new[] { "--jukebox", "--rom", CurrentRom(profile) }) start.ArgumentList.Add(arg);
        start.Environment["SDL_VIDEODRIVER"] = "dummy";
        start.Environment["SDL_AUDIODRIVER"] = "dummy";
        return start;
    }

    public string? JukeboxUnavailableReason(ProfileDescriptor profile)
    {
        if (HostPlatform.Mobile) return "The jukebox runs in the Windows and Linux versions. In the game itself, the music plays as always.";
        if (!HoldsGame(CurrentFolder(profile))) return "Choose the game folder on the Play page first.";
        var check = RomCheck.Check(CurrentRom(profile));
        return check.Kind == RomCheck.Kind.Usa ? null : check.Message;
    }

    // ---------------------------------------------------------------- RetroAchievements

    public string RaClientName => "BreathOfFire2Companion";

    /// <summary>retroachievements.token beside the game, where the game reads it.</summary>
    public IRaCredentialStore CredentialStore(ProfileDescriptor profile)
    {
        var folder = CurrentFolder(profile);
        return new TokenFileStore(Path.Combine(Usable(folder) ? folder : AppContext.BaseDirectory, TokenFile));
    }

    /// <summary>Game 450, for the verified USA ROM.</summary>
    public RaGameReference? GameFor(ProfileDescriptor profile, IReadOnlyDictionary<string, JsonElement> values)
    {
        var rom = RomCheck.Check(values.TryGetValue(RomId, out var r) ? r.GetString() ?? "" : "");
        return rom.Kind == RomCheck.Kind.Usa ? new("Breath of Fire II", RomCheck.RetroAchievementsGameId, rom.Identity!.Md5) : null;
    }

    // ---------------------------------------------------------------- controllers

    private static readonly IReadOnlyList<InputActionDefinition> Actions = SnesRecompGamepadMap.SnesActions().Append(
        new(PartyAction, "Change party", "This port", new[] { new PadBinding(PhysicalControl.LeftStickPress) }, MaximumBindings: 1)).Concat(ShortcutActions).ToArray();
    /// <summary>The port's own button (src/bof2_party.c, config.ini [Controller] Action2Pad); it is never fed to the game.</summary>
    private const string PartyAction = "bof2.party";

    /// <summary>The host's pad code for one control (snesrecomp host_pad_binding.h): SDL button + 1, or 100 + 2 x axis (+1 positive).</summary>
    public static int PadCode(PhysicalControl control) => control switch
    {
        < PhysicalControl.LeftTrigger => (int)control + 1,
        PhysicalControl.LeftTrigger => 109, PhysicalControl.RightTrigger => 111,
        PhysicalControl.LeftStickLeft => 100, PhysicalControl.LeftStickRight => 101, PhysicalControl.LeftStickUp => 102, PhysicalControl.LeftStickDown => 103,
        PhysicalControl.RightStickLeft => 104, PhysicalControl.RightStickRight => 105, PhysicalControl.RightStickUp => 106, PhysicalControl.RightStickDown => 107,
        _ => 0,
    };
    private static PhysicalControl? ControlOf(int code) =>
        code <= 0 ? null : PhysicalControls.All.Cast<PhysicalControl?>().FirstOrDefault(control => PadCode(control!.Value) == code);

    public IReadOnlyList<InputActionDefinition> InputActions => Actions;
    public string ControllerConfigurationPath(ProfileDescriptor profile) => Path.Combine(DataRoot, GameId, "controllers.json");
    public IEnumerable<string> Sdl3SearchDirectories => Usable(StartupFolder) ? new[] { StartupFolder } : Array.Empty<string>();
    /// <summary>The game reads one pad map and one stick deadzone for player 1; nothing per controller, no rumble.</summary>
    public ControllerRuntimeFeatures RuntimeFeatures => new(Vibration: false, StickShaping: true, PerDeviceProfiles: false);

    /// <summary>Starts from the game's own [GamepadMap] Controls and deadzone, so the first look matches what the game does now.</summary>
    public ControllerConfiguration? ImportExisting(ProfileDescriptor profile)
    {
        var folder = CurrentFolder(profile);
        if (!Usable(folder)) return null;
        try
        {
            var (document, _) = new NativeFileStore(Path.Combine(folder, NativeConfig.ConfigFile)).ReadIni();
            if (document is null) return null;
            var configuration = ControllerConfiguration.CreateDefault(Actions);
            if (document.Get("GamepadMap", "Controls") is { Length: > 0 } controls)
                foreach (var (id, bindings) in SnesRecompGamepadMap.Read(NativeConfig.StripComment(controls), SnesRecompGamepadMap.SnesActionIds()))
                    configuration.DefaultProfile.Bindings[id] = bindings;
            if (document.Get("Controller", NativeConfig.PartyPadSetting) is { } text && int.TryParse(NativeConfig.StripComment(text), NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out var code))
                configuration.DefaultProfile.Bindings[PartyAction] = ControlOf(code) is { } control ? new() { new PadBinding(control).ToString() } : new();
            ReadShortcuts(document, configuration.DefaultProfile);
            var index = configuration.Profiles.IndexOf(configuration.DefaultProfile);
            configuration.Profiles[index] = configuration.DefaultProfile with { LeftStick = configuration.DefaultProfile.LeftStick with { InnerDeadzone = Deadzone(document) } };
            return configuration;
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or FormatException or DecoderFallbackException or InvalidDataException) { return null; }
    }

    /// <summary>The game's deadzone as a fraction: [Controller] DeadzoneP1 (a percent) wins over [GamepadMap] GamepadDeadzone (0–32767), as in config.c.</summary>
    private static double Deadzone(IniDocument document)
    {
        if (document.Get("Controller", "DeadzoneP1") is { } percentText && int.TryParse(NativeConfig.StripComment(percentText), NumberStyles.None, CultureInfo.InvariantCulture, out var percent) && percent <= 100)
            return Math.Min(percent / 100.0, 0.9);
        if (document.Get("GamepadMap", "GamepadDeadzone") is { } rawText && int.TryParse(NativeConfig.StripComment(rawText), NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out var raw))
            return raw == 10000 ? 0.1 : Math.Clamp(raw / 32767.0, 0, 0.9);   // 10000 is an old default the game reads as its new one
        return 0.1;
    }

    /// <summary>Writes [GamepadMap] Controls, the shortcuts and the deadzone into config.ini. Nothing else in the file changes.</summary>
    public void ExportToRuntime(ProfileDescriptor profile, ControllerConfiguration configuration)
    {
        var folder = CurrentFolder(profile);
        if (!HoldsGame(folder)) throw new InvalidOperationException($"There is no {GameProcess.ExeName} in {folder}. Set the Game folder first.");
        if (GameProcess.IsRunning(folder)) throw new InvalidOperationException("Close the game before changing controller buttons here. The game saves its own settings when it closes, which would undo these.");
        CheckButtons(configuration.DefaultProfile);
        var store = new NativeFileStore(Path.Combine(folder, NativeConfig.ConfigFile));
        var (bytes, revision) = store.Read();
        var document = IniDocument.FromBytes(bytes ?? NativeConfig.StartingConfig(folder));
        var existing = document.Get("GamepadMap", "Controls") ?? "";
        // Keep the shoulder spelling the file already uses (the game writes Lb and Rb).
        var shoulderAsLb = existing.Length == 0 || existing.Contains("Lb", StringComparison.OrdinalIgnoreCase) || existing.Contains("Rb", StringComparison.OrdinalIgnoreCase);
        var profileToWrite = configuration.DefaultProfile;
        document.Set("GamepadMap", "Controls", SnesRecompGamepadMap.Write(WriteShortcuts(document, profileToWrite, shoulderAsLb), SnesRecompGamepadMap.SnesActionIds(), shoulderAsLb));
        document.Set("GamepadMap", "GamepadDeadzone", SnesRecompGamepadMap.Deadzone(profileToWrite).ToString(CultureInfo.InvariantCulture));
        // One control; -1 is the host's "cleared" (0 would give the game's default back).
        document.Set("Controller", NativeConfig.PartyPadSetting, (profileToWrite.BindingsFor(PartyAction).FirstOrDefault() is { Modifier: null } binding && PadCode(binding.Control) is > 0 and var pad ? pad : -1).ToString(CultureInfo.InvariantCulture));
        // DeadzoneP1 overrides GamepadDeadzone, so it must say the same thing.
        document.Set("Controller", "DeadzoneP1", ((int)Math.Round(Math.Clamp(profileToWrite.LeftStick.InnerDeadzone, 0, 0.9) * 100)).ToString(CultureInfo.InvariantCulture));
        store.Write(document.ToBytes(), revision);
    }

    // ---------------------------------------------------------------- saves

    /// <summary>saves\ beside the game: the cartridge save and the save states.</summary>
    public IReadOnlyList<string> SaveSources(ProfileDescriptor profile) => new[] { Path.Combine(CurrentFolder(profile), "saves") };
    public string BackupDirectory(ProfileDescriptor profile) => Path.Combine(DataRoot, GameId, "save-backups");
    public string? LogDirectory(ProfileDescriptor profile) => Path.Combine(CurrentFolder(profile), "logs");
}
