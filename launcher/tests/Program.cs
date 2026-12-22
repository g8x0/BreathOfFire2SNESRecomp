using System.Diagnostics;
using System.Drawing;
using System.Net;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using Companion.Launcher.Core;
using Companion.Launcher.Input;
using Companion.Launcher.Languages;
using Companion.Launcher.Music;
using Companion.Launcher.RetroAchievements;
using Companion.Launcher.Updates;

if (args is ["update", var releaseZip, var installed, var installedVersion, var newVersion, var updateData])
{
    // scripts/test_release.py: the launcher's own updater, from a folder of an older version to a real release zip.
    var asset = new UpdateAsset(Path.GetFileName(releaseZip), new Uri(Path.GetFullPath(releaseZip)), new FileInfo(releaseZip).Length, null);
    var work = Path.Combine(Path.GetDirectoryName(Path.GetFullPath(installed))!, ".companion-update-test");
    Directory.CreateDirectory(work);
    Console.WriteLine(UpdateInstaller.Install(new InstallAt(new GameAdapter(updateData, installed), installed, installedVersion, updateData),
        new UpdateRelease(SemanticVersion.Parse(newVersion), "v" + newVersion, newVersion, "", asset, null, null, false),
        releaseZip, work, new UpdateInstallOptions { ShortcutDirectories = Array.Empty<string>() }).NewDirectory);
    return 0;
}

// Adapter checks on a temporary game folder with synthetic files only. The ROM and the built game are read from where
// they are (BOF2_ROM, BOF2_EXE) when given; checks that need them say so when skipped.
var checks = 0;
var skipped = new List<string>();
void Check(bool condition, string name) { if (!condition) throw new Exception("FAIL: " + name); checks++; }

var root = Path.Combine(Path.GetTempPath(), "bof2-companion-tests-" + Guid.NewGuid().ToString("N"));
string NewGame(string name, string? config = null)
{
    var path = Path.Combine(root, name);
    Directory.CreateDirectory(path);
    File.WriteAllBytes(Path.Combine(path, GameProcess.ExeName), Array.Empty<byte>());   // a stand-in: only its name is checked
    if (config is not null) File.WriteAllText(Path.Combine(path, "config.ini"), config);
    return path;
}
GameAdapter Adapter(string game) => new(Path.Combine(root, "data-" + Path.GetFileName(game)), game);
var profile = GameAdapter.Original;
var missingRom = OptionValue.From(Path.Combine(root, "missing.sfc"));
Dictionary<string, JsonElement> Copy(SettingsSnapshot s) => s.Values.ToDictionary(pair => pair.Key, pair => pair.Value.Clone());
void Save(GameAdapter adapter, params (string Id, JsonElement Value)[] changes)
{
    var before = adapter.ReadSettings(profile);
    var values = Copy(before);
    foreach (var (id, value) in changes) values[id] = value;
    adapter.ApplySettings(profile, values, before.Revision);
}
string Refusal(GameAdapter adapter, params (string Id, JsonElement Value)[] changes)
{
    try { Save(adapter, changes); return ""; }
    catch (SettingsValidationException error) { return string.Join(" ", error.Errors); }
}
// Another valid value for a row, whatever its kind.
JsonElement Other(OptionDefinition option, JsonElement now) => option.Kind switch
{
    OptionKind.Boolean => OptionValue.From(!now.GetBoolean()),
    OptionKind.Integer => OptionValue.From(now.GetInt32() == option.Minimum ? option.Maximum!.Value : option.Minimum!.Value),
    OptionKind.Choice => OptionValue.From(option.Choices!.First(c => c.Value != now.GetString()).Value),
    OptionKind.Key => OptionValue.From("F12"),
    OptionKind.Text => OptionValue.From("1280x960"),
    _ => OptionValue.From(Path.Combine(root, "look.glslp")),
};

Directory.CreateDirectory(root);
try
{
    var rom = Environment.GetEnvironmentVariable("BOF2_ROM");
    var exe = Environment.GetEnvironmentVariable("BOF2_EXE");
    var haveRom = rom is not null && RomCheck.Check(rom).Kind == RomCheck.Kind.Usa;
    if (rom is not null) Check(haveRom, "BOF2_ROM is the USA ROM");
    else skipped.Add("ROM checks (set BOF2_ROM to the USA ROM)");

    // ---- reading and writing: only changed keys, comments and order kept
    const string Config = "[General]\nAutosave = true\n\n[Graphics]\n# Window scale\nWindowScale = 4   # mine\nFullscreen = 0\nVSync = on\nOutputMethod = OpenGL\nDisplayAspect = crt\n\n"
        + "[Sound]\nEnableAudio = 1\nVolume = 250\nAudioFreq = 22050\n\n[KeyMap]\nLoad = F1,F2\nSave = Shift+F1,Shift+F2,Shift+F3,Shift+F4,Shift+F5,Shift+F6,Shift+F7,Shift+F8,Shift+F9,Shift+F10,Ctrl+F1\n\n"
        + "[GamepadMap]\nEnableGamepad1 = true\nControls =   DpadUp, DpadDown, DpadLeft, DpadRight, Back, Start, B, A, Y, X, Lb, Rb\nGamepadDeadzone = 10000\n\n[Mystery]\nKeep = me\n";
    var game = NewGame("game", Config);
    var adapter = Adapter(game);
    var read = adapter.ReadSettings(profile).Values;
    Check(read["video.scale"].GetInt32() == 4 && read["video.vsync"].GetString() == "1" && read["video.aspect"].GetString() == "4:3", "values read in every spelling the game takes");
    Check(!read["game.resume"].GetBoolean(), "Autosave = true is off, as the game reads it");
    Check(read["video.renderer"].GetString() == "opengl", "the older OutputMethod decides while Renderer is missing");
    Check(read["audio.volume"].GetInt32() == 100 && read["audio.rate"].GetString() == "22050", "volume clamped; an unlisted sample rate is shown");
    Check(!read["video.sprites"].GetBoolean() && read["key.bigger"].GetString() == "None", "missing keys show what the game does without them");
    Check(read["key.load2"].GetString() == "F2" && read["key.load3"].GetString() == "None", "a short slot list leaves the rest unbound");
    Save(adapter, (GameAdapter.RomId, missingRom));
    Check(File.ReadAllText(Path.Combine(game, "config.ini")) == Config, "a launcher-only change leaves config.ini alone");
    Save(adapter, ("video.scale", OptionValue.From(5)), ("game.resume", OptionValue.From(true)), ("input.pad_enabled", OptionValue.From(false)), ("key.save1", OptionValue.From("Ctrl+F5")));
    var written = File.ReadAllText(Path.Combine(game, "config.ini"));
    var expected = Config.Replace("WindowScale = 4   # mine", "WindowScale = 5 # mine").Replace("Autosave = true", "Autosave = 1").Replace("EnableGamepad1 = true", "EnableGamepad1 = false").Replace("Save = Shift+F1,", "Save = Ctrl+F5,");
    Check(written == expected, "four keys changed; comments, spelling, an eleventh slot and unknown sections kept");
    Check(!File.Exists(Path.Combine(game, "keybinds.ini")), "keybinds.ini untouched");
    Save(adapter, ("pad.a", OptionValue.From("Space")));
    var keybinds = File.ReadAllText(Path.Combine(game, "keybinds.ini"));
    Check(keybinds.Contains("[player1]") && Regex.IsMatch(keybinds, @"(?m)^a\s*=\s*Space\s*$") && Regex.IsMatch(keybinds, @"(?m)^select\s*=\s*Right Shift\s*$"), "keybinds.ini made whole");

    // ---- refusals
    Check(Refusal(adapter, (NativeConfig.WindowSizeId, OptionValue.From("big"))).Contains("1280x960") && Refusal(adapter, (NativeConfig.WindowSizeId, OptionValue.From("10x10"))) != "", "a bad window size is refused");
    Check(Refusal(adapter, (NativeConfig.ShaderId, OptionValue.From(@"C:\a#b\x.glslp"))).Contains('#') && Refusal(adapter, (NativeConfig.ShaderId, OptionValue.From(@"C:\x.txt"))).Contains(".glslp"), "a shader the game cannot read is refused");
    var notGba = Path.Combine(root, "not.gba");
    File.WriteAllBytes(notGba, new byte[4194304]);
    Check(Refusal(adapter, (NativeConfig.GbaRomId, OptionValue.From(notGba))).Contains("USA") && Refusal(adapter, (NativeConfig.PatchId, OptionValue.From(notGba))).Contains("GoodLuckTrying"), "wrong GBA files are refused");
    Check(Refusal(adapter, (NativeConfig.PortraitsId, OptionValue.From("1"))).Contains("first"), "GBA portraits need a file");
    Check(Refusal(adapter, (NativeConfig.BattleUiId, OptionValue.From("1"))).Contains("GBA ROM"), "the GBA battle screen needs the ROM");
    // The real files, when the tester has them: BOF2_GBA_ROM and BOF2_GBA_PATCH.
    if (Environment.GetEnvironmentVariable("BOF2_GBA_ROM") is { } gbaRom && Environment.GetEnvironmentVariable("BOF2_GBA_PATCH") is { } gbaPatch)
    {
        Check(GbaFiles.CheckRom(gbaRom).Good && GbaFiles.CheckPatch(gbaPatch).Good && !GbaFiles.CheckPatch(gbaRom).Good, "the GBA ROM and the patch are recognised");
        Save(adapter, (NativeConfig.GbaRomId, OptionValue.From(gbaRom)), (NativeConfig.PortraitsId, OptionValue.From("1")), (NativeConfig.BattleUiId, OptionValue.From("1")));
        var saved = File.ReadAllText(Path.Combine(game, "config.ini"));
        Check(Regex.IsMatch(saved, @"(?m)^GbaRom\s*=\s*" + Regex.Escape(gbaRom) + @"\s*$") && Regex.IsMatch(saved, @"(?m)^Portraits\s*=\s*1\s*$"), "and saved as a path only: " + saved[^200..]);
        Save(adapter, (NativeConfig.GbaRomId, OptionValue.From("")), (NativeConfig.PortraitsId, OptionValue.From("0")), (NativeConfig.BattleUiId, OptionValue.From("0")));
    }
    else skipped.Add("GBA files (set BOF2_GBA_ROM and BOF2_GBA_PATCH)");
    var stale = adapter.ReadSettings(profile);
    File.AppendAllText(Path.Combine(game, "config.ini"), "# touched\n");
    var staleValues = Copy(stale);
    staleValues["video.scale"] = OptionValue.From(2);
    try { adapter.ApplySettings(profile, staleValues, stale.Revision); Check(false, "stale write refused"); } catch (SettingsConflictException) { checks++; }

    // ---- a folder with no config.ini: a complete file is written, never a partial one
    var fresh = NewGame("fresh");
    var freshAdapter = Adapter(fresh);
    Save(freshAdapter, (GameAdapter.RomId, missingRom), ("audio.volume", OptionValue.From(40)));
    var freshText = File.ReadAllText(Path.Combine(fresh, "config.ini"));
    Check(freshText.Contains("Controls=DpadUp") && freshText.Contains("NoSpriteLimits=1") && freshText.Contains("WindowBigger=Ctrl+Up") && freshText.Contains("Volume=40"), "a fresh config.ini holds every row");
    var defaults = freshAdapter.Definition.Options.ToDictionary(o => o.Id, o => o.DefaultValue.GetRawText());
    Check(freshAdapter.ReadSettings(profile).Values.All(v => v.Key is GameAdapter.RomId or "audio.volume" || v.Value.GetRawText() == defaults[v.Key]), "and reads back as the defaults");
    var shipped = NewGame("shipped");
    File.WriteAllText(Path.Combine(shipped, "config.default.ini"), "# shipped\n[Sound]\nVolume = 90\n");
    Save(Adapter(shipped), (GameAdapter.RomId, missingRom), ("audio.enabled", OptionValue.From(false)));
    Check(File.ReadAllText(Path.Combine(shipped, "config.ini")).StartsWith("# shipped"), "config.default.ini is the start when the release has one");

    // ---- every row: changed, written, read back the same
    foreach (var option in freshAdapter.Definition.Options.Where(o => o.Id is not (GameAdapter.FolderId or GameAdapter.RomId)))
    {
        if (option.Id is NativeConfig.GbaRomId or NativeConfig.PatchId or NativeConfig.PortraitsId or NativeConfig.BattleUiId) continue;   // need the real files; checked above
        if (option.Id == NativeConfig.PadId) continue;   // its list needs a controller; checked below
        if (option.Id == GameAdapter.PatchZipId) continue;   // never saved; checked below
        var value = Other(option, freshAdapter.ReadSettings(profile).Values[option.Id]);
        Save(freshAdapter, (option.Id, value));
        Check(freshAdapter.ReadSettings(profile).Values[option.Id].GetRawText() == value.GetRawText(), "round trip: " + option.Id);
    }
    Check(freshAdapter.Definition.Options.Select(o => o.Id).Distinct().Count() == freshAdapter.Definition.Options.Count, "row ids are unique");
    Check(freshAdapter.Definition.Options.All(o => o.Section != "Controller"), "no page named Controller (the launcher has its own)");

    // ---- choices that depend on the computer
    const string Guid1 = "030000005e040000ff02000000007200";
    var device = new ControllerDeviceInfo("1", "Test Pad", 0x045e, 0x02ff, Guid1.ToUpperInvariant(), "GAMEPAD");
    var pads = NativeConfig.Options(fresh, new[] { device }).First(o => o.Id == NativeConfig.PadId);
    Check(pads.Choices!.Count == 2 && pads.Choices[1].Value == Guid1 && pads.Choices[1].Label == "Test Pad", "a connected controller is offered by name");
    var padGame = NewGame("pad", "[Controller]\nGuidP1 = " + Guid1 + "\nSourceP1 = 0\n");
    Directory.CreateDirectory(Path.Combine(padGame, "assets", "shaders"));
    foreach (var name in new[] { "crt-soft.glslp", "other.slangp" }) File.WriteAllText(Path.Combine(padGame, "assets", "shaders", name), "");
    var padAdapter = Adapter(padGame);
    Check(padAdapter.ReadSettings(profile).Values[NativeConfig.PadId].GetString() == Guid1, "a saved controller that is not connected stays chosen");
    Check(padAdapter.ReadSettings(profile).Values["input.keyboard"].GetString() == "2", "SourceP1 = 0 shows the keyboard as off");
    Save(padAdapter, (GameAdapter.RomId, missingRom), (NativeConfig.PadId, OptionValue.From("")), (NativeConfig.ShaderId, OptionValue.From("assets/shaders/crt-soft.glslp")));
    var padText = File.ReadAllText(Path.Combine(padGame, "config.ini"));
    Check(Regex.IsMatch(padText, @"(?m)^GuidP1 =\s*$") && padText.Contains("Shader=assets/shaders/crt-soft.glslp"), "any controller again; a shipped shader is chosen from a list");
    Check(!padAdapter.Definition.Options.First(o => o.Id == NativeConfig.ShaderId).Choices!.Any(c => c.Value.EndsWith(".slangp")), "shaders this build cannot run are not listed");
    File.WriteAllText(Path.Combine(padGame, "librashader.dll"), "");
    Check(NativeConfig.Options(padGame).First(o => o.Id == NativeConfig.ShaderId).Choices!.Any(c => c.Value == "assets/shaders/other.slangp"), "with librashader.dll they are");

    // ---- controller buttons
    var pad = adapter.ImportExisting(profile)!;
    Check(Math.Abs(pad.DefaultProfile.LeftStick.InnerDeadzone - 0.1) < 1e-9, "the old generated deadzone reads as the game's 10%");
    var index = pad.Profiles.IndexOf(pad.DefaultProfile);
    pad.Profiles[index] = pad.DefaultProfile with { LeftStick = pad.DefaultProfile.LeftStick with { InnerDeadzone = 0.25 } };
    var ids = SnesRecompGamepadMap.SnesActionIds();
    (pad.DefaultProfile.Bindings[ids[6]], pad.DefaultProfile.Bindings[ids[7]]) = (pad.DefaultProfile.Bindings[ids[7]], pad.DefaultProfile.Bindings[ids[6]]);
    adapter.ExportToRuntime(profile, pad);
    var padIni = IniDocument.FromBytes(File.ReadAllBytes(Path.Combine(game, "config.ini")));
    Check(padIni.Get("GamepadMap", "Controls")!.Replace(" ", "") == "DpadUp,DpadDown,DpadLeft,DpadRight,Back,Start,A,B,Y,X,Lb,Rb", "A and B swapped in Controls: " + padIni.Get("GamepadMap", "Controls"));
    Check(padIni.Get("Controller", "DeadzoneP1") == "25" && padIni.Get("Mystery", "Keep") == "me", "deadzone written; the rest kept");
    Check(Math.Abs(adapter.ImportExisting(profile)!.DefaultProfile.LeftStick.InnerDeadzone - 0.25) < 1e-9, "deadzone read back");

    // ---- ROM: refused ones say why (made-up files)
    var wrong = Path.Combine(root, "wrong.sfc");
    File.WriteAllBytes(wrong, new byte[1024]);
    Check(RomCheck.Check(wrong) is { Kind: RomCheck.Kind.Other } small && small.Message.Contains("1,024".Replace(",", System.Globalization.NumberFormatInfo.CurrentInfo.NumberGroupSeparator)), "wrong size named");
    File.WriteAllBytes(wrong, new byte[RomCheck.Size + 512]);
    Check(RomCheck.Check(wrong) is { Kind: RomCheck.Kind.Other } patched && patched.Message.Contains("unpatched"), "right size, wrong contents");
    var notReady = adapter.CheckReady(profile, adapter.ReadSettings(profile).Values);
    Check(!notReady.Ready && notReady.Choose!.SequenceEqual(new[] { GameAdapter.RomId }), "no ROM: Play asks for it");
    Check(adapter.GameFor(profile, adapter.ReadSettings(profile).Values) is null, "no achievements set without the right ROM");
    if (haveRom)
    {
        Save(adapter, (GameAdapter.RomId, OptionValue.From(rom!)));
        var values = adapter.ReadSettings(profile).Values;
        var identity = RomCheck.Check(rom!).Identity!;
        Check(identity.Md5 == RomCheck.Md5 && identity.Sha256 == RomCheck.Sha256, "MD5 and SHA-256");
        Check(adapter.CheckReady(profile, values).Ready, "ready to play");
        Check(adapter.GameFor(profile, values) is { GameId: 450 } reference && reference.Hash == RomCheck.Md5, "achievements: game 450 with the USA hash");
        var plan = adapter.BuildLaunchPlan(profile, values, false);
        Check(plan.Arguments.SequenceEqual(new[] { "--no-launcher", "--rom", rom! }) && plan.WorkingDirectory == game, "launch: the game with --rom, in its folder");
        File.WriteAllText(Path.Combine(shipped, "rom.cfg"), rom + "\n");
        Check(GameAdapter.DefaultRom(shipped) == rom, "the ROM the game remembers is suggested");
    }

    // ---- translations: IPS and BPS on made-up data, then the real patches when BOF2_PATCHES names a folder of them
    static byte[] Bps(int sourceSize, int targetSize, params byte[] actions) => "BPS1"u8.ToArray().Append((byte)(0x80 | sourceSize)).Append((byte)(0x80 | targetSize)).Append((byte)0x80).Concat(actions).Concat(new byte[12]).ToArray();
    var plain = new byte[] { 1, 2, 3, 4 };
    Check(Translations.Apply(plain, "PATCH\0\0\u0001\0\u0002\u0008\u0009\0\0\u0005\0\0\0\u0002\u0007EOF"u8.ToArray()).SequenceEqual(new byte[] { 1, 8, 9, 4, 0, 7, 7 }), "an IPS patch: a record, a run, a longer image");
    // SourceRead 2, TargetRead 1 (9), SourceCopy 2 from 0, TargetCopy 3 from 2 (reads what it wrote)
    Check(Translations.Apply(plain, Bps(4, 8, 0x84, 0x81, 9, 0x86, 0x80, 0x8B, 0x84)).SequenceEqual(new byte[] { 1, 2, 9, 1, 2, 9, 1, 2 }), "a BPS patch: all four kinds of step");
    foreach (var bad in new[] { "nothing"u8.ToArray(), "PATCH\0\0"u8.ToArray(), Bps(5, 5, 0x90), Bps(4, 2, 0x90) })
        try { Translations.Apply(plain, bad); Check(false, "a damaged patch is refused"); } catch (InvalidDataException) { checks++; }
    var english = adapter.Languages(profile);
    Check(english[0] is { Code: "en", Ready: true, KeepsAchievements: true } && english.Skip(1).All(l => !l.Ready && !l.KeepsAchievements && l.Credit.Length > 0), "no patch: only English is ready");
    Check(adapter.Definition.Options.First(o => o.Id == NativeConfig.LanguageId).Choices!.Select(c => c.Value).SequenceEqual(english.Select(l => l.Code)), "the choice and the list agree");
    Check(adapter.BlockedReason(profile, adapter.ReadSettings(profile).Values) is null, "achievements allowed in English");
    if (haveRom)
    {
        Save(adapter, (NativeConfig.LanguageId, OptionValue.From("es")));
        var spanish = adapter.ReadSettings(profile).Values;
        Check(File.ReadAllText(Path.Combine(game, "config.ini")).Contains("Language=es"), "the language is written for the game");
        Check(adapter.BlockedReason(profile, spanish)!.Contains("Español"), "achievements off in a translation, with the reason");
        Check(adapter.CheckReady(profile, spanish) is { Ready: true } note && note.Summary.Contains("needs its patch"), "a missing patch is said on the Play page");
        var badZip = Path.Combine(root, "bad.zip");
        File.WriteAllText(badZip, "not a zip");
        Check(Refusal(adapter, (GameAdapter.PatchZipId, OptionValue.From(badZip))).Contains("not a .zip"), "a broken zip is refused in plain words");
        File.Delete(badZip);
        using (var archive = System.IO.Compression.ZipFile.Open(badZip, System.IO.Compression.ZipArchiveMode.Create))
            using (var writer = new StreamWriter(archive.CreateEntry("other.ips").Open())) writer.Write("PATCHEOF");
        Check(Refusal(adapter, (GameAdapter.PatchZipId, OptionValue.From(badZip))).Contains("no translation patch the game knows"), "a zip with another patch is refused");
        var unknown = Path.Combine(root, "other.ips");
        File.WriteAllText(unknown, "PATCHEOF");
        try { LanguagePatches.Add(adapter, profile, unknown); Check(false, "unknown patch refused"); } catch (InvalidDataException error) { Check(error.Message.Contains("does not know"), "an unknown patch is refused"); }
        Check(!Directory.Exists(Path.Combine(game, "languages")) || !Directory.EnumerateFileSystemEntries(Path.Combine(game, "languages")).Any(), "nothing refused was kept");
    }
    var patches = Environment.GetEnvironmentVariable("BOF2_PATCHES");
    if (haveRom && Directory.Exists(patches))
    {
        var files = Directory.EnumerateFiles(patches, "*", SearchOption.AllDirectories).Where(Translations.IsPatchName).ToList();
        var taken = new HashSet<string>();
        foreach (var file in files)
        {
            var zip = Path.Combine(root, "download.zip");
            File.Delete(zip);
            using (var archive = System.IO.Compression.ZipFile.Open(zip, System.IO.Compression.ZipArchiveMode.Create))
            {
                using (var writer = new StreamWriter(archive.CreateEntry("folder/readme.txt").Open())) writer.Write("read me");
                System.IO.Compression.ZipFileExtensions.CreateEntryFromFile(archive, file, "folder/" + Path.GetFileName(file));
            }
            Save(adapter, (GameAdapter.PatchZipId, OptionValue.From(zip)));
            Check(adapter.ReadSettings(profile).Values[GameAdapter.PatchZipId].GetString() == "", "the zip is taken once and not remembered");
            taken.Add(adapter.IdentifyPatch(profile, file).Code);
        }
        var ready = adapter.Languages(profile).Where(l => l.Ready && l.Code != "en").Select(l => l.Code).ToHashSet();
        Check(taken.Count > 0 && ready.SetEquals(taken), $"{taken.Count} real patches taken from a zip and ready: {string.Join(", ", ready)}");
        var direct = Path.Combine(root, "direct");
        Directory.CreateDirectory(direct);
        var second = NewGame("game2", Config);
        var secondAdapter = Adapter(second);
        Save(secondAdapter, (GameAdapter.RomId, OptionValue.From(rom!)));
        Check(LanguagePatches.Add(secondAdapter, profile, files[0]).Code == adapter.IdentifyPatch(profile, files[0]).Code && secondAdapter.Languages(profile).Count(l => l.Ready) == 2, "a patch file added by itself is ready too");
    }
    else skipped.Add("real translation patches (set BOF2_PATCHES to a folder with them)");

    // ---- saves, logs, sign-in file
    Check(adapter.SaveSources(profile).Single() == Path.Combine(game, "saves") && adapter.LogDirectory(profile) == Path.Combine(game, "logs"), "saves and logs folders");
    Check(adapter.CredentialStore(profile) is TokenFileStore, "sign-in token kept beside the game");

    // ---- updates: no release yet, and a real one
    foreach (var (status, body) in new[] { (HttpStatusCode.OK, "[]"), (HttpStatusCode.NotFound, "{\"message\":\"Not Found\"}") })
        using (var client = new UpdateClient(adapter.UpdateSource, new Reply(status, body)))
        {
            var (release, published) = await client.FetchAsync("windows-x64");
            Check(release is null && published == 0, $"no release yet ({(int)status}) is not an error");
        }
    var asset = "breathoffire2-0.2.0-windows-x64.zip";
    var link = "https://github.com/rages4calm/BreathOfFire2SNESRecomp/releases/download/v0.2.0/" + asset;
    var feed = JsonSerializer.Serialize(new[] { new { tag_name = "v0.2.0", name = "0.2.0", body = "", draft = false, prerelease = false, html_url = "https://github.com/rages4calm/BreathOfFire2SNESRecomp/releases/tag/v0.2.0",
        published_at = "2026-01-01T00:00:00Z", assets = new[] { new { name = asset, browser_download_url = link, size = 10, digest = "sha256:" + new string('a', 64) } } } });
    Check(UpdateFeed.PickLatest(feed, adapter.UpdateSource, "windows-x64") is { } found && found.Version.ToString() == "0.2.0", "a release is found by its zip name");
    {
        var parent = Path.Combine(root, "Games", "Breath of Fire II");
        var old = Path.Combine(parent, "v0.1.0");
        Directory.CreateDirectory(Path.Combine(old, "saves"));
        foreach (var (name, text) in new[] { ("config.ini", "mine"), ("keybinds.ini", "keys"), ("rom.cfg", "path"), ("retroachievements.token", "made up"), (GameProcess.ExeName, "old game"), ("Breath of Fire II Companion.exe", "old launcher") })
            File.WriteAllText(Path.Combine(old, name), text);
        File.WriteAllBytes(Path.Combine(old, "saves", "save.srm"), new byte[] { 1, 2, 3 });
        Directory.CreateDirectory(Path.Combine(old, "languages"));
        File.WriteAllText(Path.Combine(old, "languages", "mine.ips"), "PATCHEOF");
        var zip = Path.Combine(root, asset);
        using (var archive = System.IO.Compression.ZipFile.Open(zip, System.IO.Compression.ZipArchiveMode.Create))
            foreach (var (name, text) in new[] { ("Breath of Fire II Companion.exe", "new launcher"), (GameProcess.ExeName, "new game") })
                using (var writer = new StreamWriter(archive.CreateEntry("breathoffire2-0.2.0/" + name).Open())) writer.Write(text);
        var release = new UpdateRelease(SemanticVersion.Parse("0.2.0"), "v0.2.0", "0.2.0", "", new UpdateAsset(asset, new Uri(zip), new FileInfo(zip).Length, null), null, null, false);
        var work = Path.Combine(parent, ".companion-update-test");
        Directory.CreateDirectory(work);
        var next = UpdateInstaller.Install(new InstallAt(adapter, old, "0.1.0", Path.Combine(root, "updates")), release, zip, work, new UpdateInstallOptions { ShortcutDirectories = Array.Empty<string>() }).NewDirectory;
        Check(File.ReadAllText(Path.Combine(next, GameProcess.ExeName)) == "new game" && Directory.Exists(old), "the update installs beside the old version");
        Check(new[] { "config.ini", "keybinds.ini", "rom.cfg", "retroachievements.token" }.All(name => File.Exists(Path.Combine(next, name))) && new FileInfo(Path.Combine(next, "saves", "save.srm")).Length == 3
            && File.Exists(Path.Combine(next, "languages", "mine.ips")), "settings, sign-in, saves and translation patches come along");
    }

    // ---- look: readable text, and pictures that draw
    foreach (var (text, on) in new[] { (KeyArt.Text, KeyArt.Background), (KeyArt.Text, KeyArt.Surface), (KeyArt.Muted, KeyArt.Background), (KeyArt.Muted, KeyArt.Surface), (KeyArt.Accent, KeyArt.Background), (KeyArt.Accent, KeyArt.Surface),
        (KeyArt.Rule, KeyArt.Background), (KeyArt.Title, KeyArt.Background), (KeyArt.Background, KeyArt.Accent) })
        Check(Contrast(text, on) >= 4.5, $"contrast {text} on {on}: {Contrast(text, on):0.0}");
    var logo = KeyArt.LogoPath(Path.Combine(root, "data-game"));
    using (var image = new Bitmap(logo)) Check(image.Width > 600 && image.GetPixel(0, 0).A == 0, "the logo is in the data folder, with its transparency");
    File.WriteAllText(logo, "damaged");
    KeyArt.EnsureLogo(Path.Combine(root, "data-game"));
    using (var image = new Bitmap(logo)) Check(image.Width > 600, "a damaged logo is written again");

    // ---- the Definitive page in one step
    {
        var one = Adapter(NewGame("presets"));
        var page = one.Definition.Options.Where(o => o.Section == "Definitive").ToArray();
        Check(page.Length >= 21 && one.Presets.Count == 2 && one.Presets.All(p => p.Values.Count == page.Length), "both sets hold every row of the Definitive page");
        Check(page.All(o => one.Presets[1].Values[o.Id].GetRawText() == o.DefaultValue.GetRawText()), "all off is what a fresh install has");
        Check(page.All(o => one.Presets[0].Values[o.Id].GetRawText() != o.DefaultValue.GetRawText() && o.Choices!.Any(c => c.Value == one.Presets[0].Values[o.Id].GetString())), "all on turns every one on");
        Save(one, one.Presets[0].Values.Select(v => (v.Key, v.Value)).ToArray());
        Check(one.Presets[0].Values.All(v => one.ReadSettings(profile).Values[v.Key].GetRawText() == v.Value.GetRawText()), "all on is saved and read back");
    }

    // ---- the game reads what the launcher wrote
    if (exe is not null && File.Exists(exe) && haveRom)
    {
        var (log, _) = await RunGame(NewData("exe-defaults", null));
        Check(!Complaint(log, out var line), "the game accepts a fresh config.ini: " + line);

        // Every row away from its default, except the few that would stop a hidden 60-frame run from starting.
        var all = NewGame("exe-all");
        var allAdapter = Adapter(all);
        Save(allAdapter, (GameAdapter.RomId, OptionValue.From(rom!)));
        var values = allAdapter.ReadSettings(profile).Values;
        var key = 0;
        var names = new[] { "F12", "Insert", "Home", "End", "PageUp", "PageDown", "Delete", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0" };
        var changes = allAdapter.Definition.Options.Where(o => o.Id is not (GameAdapter.FolderId or GameAdapter.RomId or GameAdapter.PatchZipId or NativeConfig.PadId or NativeConfig.ShaderId or NativeConfig.GbaRomId or NativeConfig.PatchId or NativeConfig.PortraitsId or NativeConfig.BattleUiId or "video.renderer" or NativeConfig.RetroAchievementsId))
            .Select(o => (o.Id, o.Kind == OptionKind.Key && o.KeyChords ? OptionValue.From((key / names.Length) switch { 0 => "", 1 => "Ctrl+", _ => "Shift+" } + names[key++ % names.Length])
                : o.Kind == OptionKind.Key ? values[o.Id] : Other(o, values[o.Id]))).ToArray();
        Save(allAdapter, changes);
        allAdapter.ExportToRuntime(profile, pad);
        string after;
        (log, after) = await RunGame(NewData("exe-all-data", all));
        Check(!Complaint(log, out line), "the game accepts every changed row: " + line);
        Check(log.Contains("scale=1 ") && log.Contains("audio=0") && log.Contains("freq=44100") && log.Contains("samples=256"), "and uses them: " + log.Split('\n').FirstOrDefault(l => l.Contains("config parsed")));
        Check(after.Contains("Autosave"), "config.ini is still there after the run");
    }
    else skipped.Add("settings read by the game (set BOF2_EXE to the built game and BOF2_ROM)");

    // ---- music packs: made-up silent tracks under the names packs use (docs/MUSIC.md)
    byte[] Silent() { var t = new byte[8 + 44100 * 4]; "MSU1"u8.CopyTo(t); return t; }
    string Pack(string name, params string[] files)
    {
        var folder = Path.Combine(root, name);
        foreach (var file in files)
        {
            Directory.CreateDirectory(Path.GetDirectoryName(Path.Combine(folder, file))!);
            File.WriteAllBytes(Path.Combine(folder, file), file.EndsWith(".pcm") ? Silent() : new byte[] { 1 });
        }
        return folder;
    }
    var musicGame = NewGame("music-game");
    var musicAdapter = Adapter(musicGame);
    var musicFolder = musicAdapter.MusicDirectory(profile);
    Check(musicAdapter.Tracks.Count == 47 && MusicPackImporter.Read(musicAdapter, profile).Summary(47).Contains("original music"), "47 tracks, no pack at first");
    // The known pack's own layout: every track, extras the game never asks for, a subfolder with an alternate.
    var full = Pack("Known pack", Enumerable.Range(1, 47).Select(n => $"bof2_msu-{n}.pcm").Concat(new[] { "bof2_msu-100.pcm", "bof2_msu-102.pcm", "Extra/bof2_msu-101.pcm", "bof2_msu.msu", "bof2_msu.ips" }).ToArray());
    var zipped = Path.Combine(root, "pack.zip");
    System.IO.Compression.ZipFile.CreateFromDirectory(full, zipped);
    var got = await MusicPackImporter.ImportAsync(musicAdapter, profile, zipped);
    Check(got.Missing.Count == 0 && got.Ignored.Count == 5 && got.Summary(47) == "All 47 tracks are here.", "the ZIP gives all 47; extras named as not used: " + string.Join("; ", got.Ignored));
    // Any names with a number, some tracks only.
    got = await MusicPackImporter.ImportAsync(musicAdapter, profile, Pack("Few", "03 - My Home Sweet Home.pcm", "track7.pcm", "BOF2-34.pcm", "readme.txt"));
    Check(got.Found.SequenceEqual(new[] { 3, 7, 34 }) && got.Missing.Count == 44 && Directory.GetFiles(musicFolder, "*.pcm").Length == 3, "a smaller pack replaces the old one whole");
    // Names only.
    foreach (var track in MusicTracks.All) Check(MusicTracks.ByTitle($"201. {track.Title.ToUpperInvariant()} (loop).pcm") == track.Number, "a file named after the song is found: " + track.Title);
    var named = Pack("Named", MusicTracks.All.Take(5).Select(t => string.Concat(t.Title.Split(Path.GetInvalidFileNameChars())) + ".pcm").Append("Bonus.pcm").ToArray());
    got = await MusicTracks.ImportByTitleAsync(musicAdapter, profile, Directory.GetFiles(named)[0], null, CancellationToken.None);
    Check(got.Found.SequenceEqual(new[] { 1, 2, 3, 4, 5 }) && got.Source == "Named", "song names alone: " + string.Join(",", got.Found));
    var namedZip = Path.Combine(root, "Named pack.zip");
    System.IO.Compression.ZipFile.CreateFromDirectory(named, namedZip);
    got = await MusicTracks.ImportByTitleAsync(musicAdapter, profile, namedZip, null, CancellationToken.None);
    Check(got.Found.Count == 5 && got.Source == "Named pack" && !Directory.GetDirectories(musicGame, ".music-names-*").Any(), "the same from a ZIP, nothing left behind");
    try { await MusicTracks.ImportByTitleAsync(musicAdapter, profile, Path.Combine(Pack("Nothing", "Bonus.pcm"), "Bonus.pcm"), null, CancellationToken.None); Check(false, "no song names"); }
    catch (InvalidDataException) { checks++; }
    Check(MusicPackImporter.Read(musicAdapter, profile).Found.Count == 5, "a refused pack leaves the old one");
    Check(musicAdapter.KnownPacks.All(p => p.Page.Scheme == "https" && p.Sha256 is null), "known packs open a page");
    Check(UiSoundsArt.Ensure(Path.Combine(root, "no-sounds"), musicGame, rom ?? "") is null, "no menu sounds from a stand-in game");
    Check(((IJukeboxGame)musicAdapter).JukeboxTracks.Select(t => t.Number).SequenceEqual(Enumerable.Range(17, 47)), "jukebox songs 17 to 63");
    Save(musicAdapter, (GameAdapter.RomId, missingRom));
    Check(musicAdapter.JukeboxProcess(profile) is null && musicAdapter.JukeboxUnavailableReason(profile) is { Length: > 0 }, "the jukebox says what it waits for");
    if (exe is not null && File.Exists(exe) && haveRom)
    {
        var (log, _) = await RunGame(musicGame);
        Check(log.Contains("[music] 5 of 47 tracks"), "the game finds the five imported tracks");
        Save(musicAdapter, ("music.original", OptionValue.From(true)));
        (log, _) = await RunGame(musicGame);
        Check(log.Contains("[music] 5 of 47 tracks, original music chosen"), "and leaves them alone when asked to");
        var sounds = UiSoundsArt.Ensure(Path.Combine(root, "sounds"), Path.GetDirectoryName(Path.GetFullPath(exe))!, rom!);
        Check(sounds is not null && new[] { sounds.Move, sounds.Accept, sounds.Back }.All(f => new FileInfo(f!).Length is > 4000 and < 400_000), "three menu sounds from the ROM");
        Save(musicAdapter, (GameAdapter.RomId, OptionValue.From(rom!)));
        var info = musicAdapter.JukeboxProcess(profile)!;
        info.FileName = exe;
        foreach (var (input, end, seconds) in new[] { ("rate 48000\nplay 17\n", "{\"ended\":17}", 1), ("rate 32000\nplay 19\n", "{\"loop\":19,\"n\":1}", 20) })
        {
            info.UseShellExecute = false;
            info.RedirectStandardInput = info.RedirectStandardOutput = info.RedirectStandardError = true;
            using var process = Process.Start(info)!;
            var pcm = new MemoryStream();
            var reading = process.StandardOutput.BaseStream.CopyToAsync(pcm);
            process.StandardInput.Write(input);
            process.StandardInput.Flush();
            var reached = false;
            while (!reached && await process.StandardError.ReadLineAsync() is { } line) reached = line.Trim() == end;
            try { process.StandardInput.WriteLine("quit"); process.StandardInput.Close(); } catch (IOException) { }
            _ = process.StandardError.ReadToEndAsync();
            if (!process.WaitForExit(20_000)) { process.Kill(true); Check(false, "the jukebox ends"); }
            await reading;
            var bytes = pcm.ToArray();
            Check(reached && process.ExitCode == 0 && bytes.Length > 4 * 32000 * seconds && Enumerable.Range(0, bytes.Length / 2).Any(i => Math.Abs((int)BitConverter.ToInt16(bytes, i * 2)) > 256), "jukebox: " + end);
        }
    }
    else skipped.Add("music, jukebox and menu sounds with the game (BOF2_EXE and BOF2_ROM)");

    Console.WriteLine(JsonSerializer.Serialize(new { passed = true, checks, skipped }));
    return 0;

    // A data folder for the game: a launcher-written config.ini and keybinds.ini.
    string NewData(string name, string? from)
    {
        var data = Path.Combine(root, name);
        Directory.CreateDirectory(data);
        if (from is null) File.WriteAllBytes(Path.Combine(data, "config.ini"), NativeConfig.StartingConfig(data));
        else foreach (var file in new[] { "config.ini", "keybinds.ini" }) if (File.Exists(Path.Combine(from, file))) File.Copy(Path.Combine(from, file), Path.Combine(data, file));
        return data;
    }
    async Task<(string Log, string Config)> RunGame(string data)
    {
        var start = new ProcessStartInfo(exe!) { RedirectStandardError = true, RedirectStandardOutput = true, UseShellExecute = false, CreateNoWindow = true };
        foreach (var a in new[] { "--no-launcher", "--rom", rom!, "--data-dir", data, "--unpaced", "--exit-at-frame", "60" }) start.ArgumentList.Add(a);
        start.Environment["SDL_AUDIODRIVER"] = "dummy"; start.Environment["SDL_VIDEODRIVER"] = "dummy";
        using var process = Process.Start(start)!;
        var stdout = process.StandardOutput.ReadToEndAsync();
        var stderr = process.StandardError.ReadToEndAsync();
        if (!process.WaitForExit(60_000)) { process.Kill(true); throw new Exception("FAIL: the game did not finish 60 frames"); }
        var log = await stderr + await stdout;
        Check(process.ExitCode == 0, "the game ran 60 frames: " + log[..Math.Min(1500, log.Length)]);
        Check(log.Contains("config parsed"), "the game read its config.ini");
        return (log, File.ReadAllText(Path.Combine(data, "config.ini")));
    }
    bool Complaint(string log, out string line)
    {
        line = log.Split('\n').FirstOrDefault(l => !l.Contains("[program-sources]") && Regex.IsMatch(l, "can't parse|unknown key|invalid\\b|duplicate key|unknown button|not a usable", RegexOptions.IgnoreCase))?.Trim() ?? "";
        return line.Length > 0;
    }
}
finally
{
    try { Directory.Delete(root, true); } catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
}

static double Contrast(string a, string b)
{
    static double Light(string hex)
    {
        var c = ColorTranslator.FromHtml(hex);
        static double Channel(byte v) { var s = v / 255.0; return s <= 0.03928 ? s / 12.92 : Math.Pow((s + 0.055) / 1.055, 2.4); }
        return 0.2126 * Channel(c.R) + 0.7152 * Channel(c.G) + 0.0722 * Channel(c.B);
    }
    var (x, y) = (Light(a), Light(b));
    return (Math.Max(x, y) + 0.05) / (Math.Min(x, y) + 0.05);
}

/// <summary>Answers every request with one reply; nothing goes to the network.</summary>
sealed class Reply(HttpStatusCode status, string body) : HttpMessageHandler
{
    protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken cancel) =>
        Task.FromResult(new HttpResponseMessage(status) { Content = new StringContent(body, Encoding.UTF8, "application/json"), RequestMessage = request });
}

/// <summary>The adapter's updates, on an install folder of the test's own.</summary>
sealed class InstallAt(IUpdatableGame game, string install, string version, string data) : IUpdatableGame
{
    public UpdateSource UpdateSource => game.UpdateSource;
    public string UpdateDataDirectory => data;
    public string? CurrentVersion => version;
    public string InstallDirectory => install;
    public void MigrateInstall(UpdateMigrationContext context) => game.MigrateInstall(context);
    public bool CarryPlayerFiles => game.CarryPlayerFiles;
}
