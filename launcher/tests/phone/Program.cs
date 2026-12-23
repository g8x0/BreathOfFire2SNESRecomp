using Avalonia;
using Avalonia.Controls;
using Avalonia.Headless;
using Avalonia.Interactivity;
using Avalonia.Threading;
using Avalonia.VisualTree;
using Companion.Launcher.Avalonia;
using Companion.Launcher.Core;

// The whole way of a phone player: choose the ROM, press Play, open every page, change every setting there is, use the tools.
internal static class Program
{
    private sealed class Launches : IGameLaunchService
    {
        public readonly List<LaunchPlan> Plans = new();
        public Task RunAsync(LaunchPlan plan, CancellationToken cancel = default) { Plans.Add(plan); return Task.CompletedTask; }
    }

    [STAThread]
    private static int Main()
    {
        var checks = 0;
        void Check(bool good, string name) { if (!good) throw new Exception("FAIL: " + name); checks++; }
        if (Environment.GetEnvironmentVariable("BOF2_ROM") is not { Length: > 0 } rom) { Console.WriteLine("{\"passed\":false,\"skipped\":[\"everything (set BOF2_ROM to the USA ROM)\"]}"); return 1; }
        Environment.SetEnvironmentVariable(CompanionView.SilentVariable, "1");
        AppBuilder.Configure<CompanionApp>().UseSkia().UseHeadless(new AvaloniaHeadlessPlatformOptions { UseHeadlessDrawing = false }).SetupWithoutStarting();
        var root = Path.Combine(Path.GetTempPath(), "bof2-phone-test-" + Guid.NewGuid().ToString("N"));
        var game = Path.Combine(root, "game");
        Directory.CreateDirectory(game);
        try
        {
            File.WriteAllText(Path.Combine(game, GameProcess.Marker), "[General]\nAutosave = 1\n");
            Directory.CreateDirectory(Path.Combine(game, "assets", "shaders"));
            foreach (var name in new[] { "crt-soft", "lcd-grid" }) File.WriteAllText(Path.Combine(game, "assets", "shaders", name + ".glslp"), "");
            Check(new GameAdapter(Path.Combine(root, "filters"), game).Definition.Options.Any(o => o.Id == NativeConfig.ShaderId && o.Kind == OptionKind.Choice && o.Choices!.Count == 3), "the picture filters are a list on a phone");
            var opened = new List<Uri>();
            TranslationFinder.OpenPage = opened.Add;
            var shared = "";
            HostPlatform.ShareReport = text => { shared = text; return true; };
            HostPlatform.DescribeDevice = () => "a test phone";
            var launches = new Launches();
            var controller = new LauncherController(ToolWords.Watch(new GameAdapter(Path.Combine(root, "companion"), game)));
            var picked = new List<string>();
            var view = new CompanionView(controller, launches)
            {
                ImportDirectory = Path.Combine(root, "imports"),
                // As Android's picker: a name and a stream, no path.
                PickItem = kind => { picked.Add(kind); return kind == "option:" + GameAdapter.RomId ? new PickedFile("my rom.sfc", null, _ => Task.FromResult<Stream>(File.OpenRead(rom))) : null; },
            };
            var window = new Window { Width = 412, Height = 915, Content = view };
            window.Show(); Pump();
            Button? Find(string name) => window.GetVisualDescendants().OfType<Button>().FirstOrDefault(button => button.Name == name);
            void Press(string name)
            {
                (Find(name) ?? throw new Exception("FAIL: no button " + name)).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
                for (var i = 0; i < 20; i++) { Pump(); Thread.Sleep(10); }
            }

            Check(HostPlatform.Mobile && Find("play") is { IsEnabled: false }, "no ROM yet: Play waits");
            Press("play.browse:" + GameAdapter.RomId);
            for (var i = 0; i < 200 && Find("play") is not { IsEnabled: true }; i++) { Pump(); Thread.Sleep(25); }
            Check(picked.Count == 1 && Find("play") is { IsEnabled: true }, "a picked ROM is copied, checked and saved, and Play is ready");
            Check(new LauncherController(new GameAdapter(Path.Combine(root, "companion"), game)).Snapshot.Values[GameAdapter.RomId].GetString() is { } kept && File.Exists(kept), "it is still chosen after a restart");
            Press("play");
            Check(launches.Plans.Single() is { Executable: HostPlatform.PackageRoute } plan && plan.WorkingDirectory == game && plan.Arguments.Contains("--rom"), "Play starts the game with it");

            foreach (var section in controller.Definition.Options.Select(option => option.Section).Distinct().Where(section => section is not ("Music" or "Language" or "RetroAchievements" or "Achievements"))) { view.Navigate("section:" + section); Pump(); checks++; }
            foreach (var page in new[] { "play", "music", "jukebox", "language", "saves", "retroachievements", "tools" }) { view.Navigate(page); Pump(); checks++; }
            window.CaptureRenderedFrame();

            // Every row, to another value and back. A refusal in words is fine; anything else would have closed the app.
            var refused = 0;
            foreach (var option in controller.Definition.Options.Where(option => option.Id != GameAdapter.RomId))
            {
                var before = controller.Snapshot.Values[option.Id].Clone();
                foreach (var value in new[] { Other(option, before), before })
                {
                    try { controller.Commit(option.Id, value); }
                    catch (Exception error) when (error is IOException or UnauthorizedAccessException or InvalidOperationException or ArgumentException) { refused++; }
                    checks++;
                }
            }
            foreach (var preset in controller.Presets) { controller.CommitPreset(preset.Id); checks++; }
            Console.WriteLine($"{controller.Definition.Options.Count} rows changed, {refused} refusals in words");

            void Look(string name) { for (var i = 0; i < 5; i++) Pump(); if (Environment.GetEnvironmentVariable("BOF2_PICTURES") is { Length: > 0 } to) window.CaptureRenderedFrame()?.Save(Path.Combine(Directory.CreateDirectory(to).FullName, "phone-" + name + ".png")); }
            view.Navigate("section:" + GameAdapter.ModsPage); Pump();
            string Language() => controller.Snapshot.Values[NativeConfig.LanguageId].GetString()!;
            void Until(string code) { for (var i = 0; i < 400 && Language() != code; i++) { Pump(); Thread.Sleep(25); } }
            if (Environment.GetEnvironmentVariable("BOF2_RYUSUI_ZIP") is { Length: > 0 } zip)
            {
                var languages = Directory.CreateDirectory(Path.Combine(game, "languages")).FullName;   // where the app's own files are copied to
                using (var archive = System.IO.Compression.ZipFile.OpenRead(zip))
                    System.IO.Compression.ZipFileExtensions.ExtractToFile(archive.Entries.Single(entry => entry.Name.EndsWith(".ips")), Path.Combine(languages, "ryusui.ips"));
                Press("tool-run:" + TranslationFinder.RyusuiId); Until(TranslationFinder.Ryusui);
                Check(Language() == TranslationFinder.Ryusui, "one press switches to Ryusui's translation");
                Look("mods-ryusui");
                Check(Find("tool-run:" + TranslationFinder.RyusuiId)?.Content as string == "Turn off", "its button now says Turn off");
                view.Navigate("section:Randomizer"); Look("randomizer-ryusui");
                Control Row(string id) => window.GetVisualDescendants().OfType<Control>().First(control => control.Name == "option:" + id);
                Check(Row("rando.enabled").IsEffectivelyEnabled, "the randomizer works with the translation");
                view.Navigate("section:Gameplay"); Look("gameplay-ryusui");
                Check(Row("play.text").IsEffectivelyEnabled && !Row("play.run").IsEffectivelyEnabled, "text speed is not greyed out, running is");
                Check(window.GetVisualDescendants().OfType<TextBlock>().Any(block => block.Name == "option-note:play.run" && block.IsVisible && block.Text!.Contains("English (Ryusui) has its own running")), "and running says why");
                controller.Commit("play.text", OptionValue.From("1")); for (var i = 0; i < 5; i++) Pump();
                Check(Row("play.text").IsEffectivelyEnabled && !Row("play.run").IsEffectivelyEnabled, "and that stays so after a change is saved");
                view.Navigate("section:" + GameAdapter.ModsPage); Pump();
                Press("tool-run:" + TranslationFinder.RyusuiId); Until("en");
                Check(Language() == "en", "the next press switches back");
            }
            Look("mods-english");
            Press("tool-run:" + TranslationFinder.GetId);
            Check(opened.Single() == TranslationFinder.DefinitivePage, "the Definitive Edition's page opens");
            Press("tool-run:" + TranslationFinder.AddId);
            if (Environment.GetEnvironmentVariable("BOF2_DEFINITIVE") is { Length: > 0 } hack)
            {
                HostPlatform.PickPatch = (_, _) => { var copy = Path.Combine(root, "picked.zip"); File.Copy(hack, copy, true); return Task.FromResult<string?>(copy); };
                Press("tool-run:" + TranslationFinder.AddId); Until(TranslationFinder.Definitive);
                Check(Language() == TranslationFinder.Definitive && !File.Exists(Path.Combine(root, "picked.zip")), "step 2 adds the .7z and switches the language");
            }
            ProblemReport.Write(game, new InvalidOperationException("made up for the test"));
            view.Navigate("tools"); Pump();
            Press("tool-run:report");
            Check(shared.Contains("made up for the test") && shared.Contains("a test phone"), "the problem report holds the last error");
            Console.WriteLine($"{{\"passed\":true,\"checks\":{checks}}}");
            return 0;
        }
        finally { Directory.Delete(root, recursive: true); }
    }

    private static System.Text.Json.JsonElement Other(OptionDefinition option, System.Text.Json.JsonElement now) => option.Kind switch
    {
        OptionKind.Boolean => OptionValue.From(!now.GetBoolean()),
        OptionKind.Integer => OptionValue.From(now.GetInt32() == option.Minimum ? option.Maximum!.Value : option.Minimum!.Value),
        OptionKind.Choice => OptionValue.From(option.Choices!.FirstOrDefault(choice => choice.Value != now.GetString())?.Value ?? now.GetString()!),
        OptionKind.Key => OptionValue.From("F12"),
        _ => OptionValue.From("something"),
    };

    private static void Pump() { Dispatcher.UIThread.RunJobs(); AvaloniaHeadlessPlatform.ForceRenderTimerTick(); Dispatcher.UIThread.RunJobs(); }
}
