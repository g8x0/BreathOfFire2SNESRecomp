using System.Drawing;
using System.Text.Json;
using System.Text.RegularExpressions;
using Companion.Launcher.Core;
using Companion.Launcher.Input;
using Companion.Launcher.Windows;

/// <summary>What does not go together (launcher/Conflicts.cs): the rules against the game's own source, and the Windows window
/// that greys the rows out. The window is built and drawn to pictures (BOF2_PICTURES=folder), never shown.</summary>
internal static class Shade
{
    /// <summary>Off every screen, not in the taskbar and never the active window: controls only draw inside a window that counts as shown.</summary>
    private sealed class Unseen : Form
    {
        public Unseen() { StartPosition = FormStartPosition.Manual; Location = new Point(-32000, -32000); FormBorderStyle = FormBorderStyle.None; ShowInTaskbar = false; }
        protected override bool ShowWithoutActivation => true;
        protected override CreateParams CreateParams { get { var p = base.CreateParams; p.ExStyle |= 0x08000000 | 0x80; return p; } }
    }

    private static Dictionary<string, JsonElement> With(GameAdapter adapter, params (string Id, string Value)[] changes)
    {
        var values = adapter.Definition.Options.ToDictionary(option => option.Id, option => option.DefaultValue.Clone(), StringComparer.Ordinal);
        foreach (var (id, value) in changes)
        {
            if (!values.TryGetValue(id, out var now)) throw new Exception("FAIL: no row " + id);
            values[id] = now.ValueKind is JsonValueKind.True or JsonValueKind.False ? OptionValue.From(value == "on") : OptionValue.From(value);
        }
        return values;
    }

    public static void Rules(GameAdapter adapter, string source, Action<bool, string> check)
    {
        string[] InC(string name) => Regex.Matches(Regex.Match(source, Regex.Escape(name) + @"\[\] = \{(.*?)\};", RegexOptions.Singleline).Groups[1].Value, "\"(\\w+)\"").Select(m => m.Groups[1].Value).ToArray();
        check(InC("kProven").Length > 10 && Conflicts.Proven.SetEquals(InC("kProven")), "the launcher knows what works in a translation exactly as the game does");
        check(InC("kIn").Length > 3 && Conflicts.BuiltIn.SetEquals(InC("kIn")), "and what the Definitive Edition brings itself");
        foreach (var entry in Translations.All) check(Regex.IsMatch(source, "\"" + Regex.Escape(entry.Code) + "\"[^}]*\"" + entry.ImageSha256 + "\", [01], " + (entry.OwnCode ? "1" : "0")), entry.Code + ": the same patched game, the same kind");

        var options = adapter.Definition.Options;
        string? Why(string id, params (string, string)[] changes) => Conflicts.Reason(id, With(adapter, changes));
        string[] Off(params (string, string)[] changes) => options.Where(o => Why(o.Id, changes) is not null).Select(o => o.Id).ToArray();
        check(!Off().Except(new[] { "rando.hidden", "rando.fishing", "video.shader_warmup", "video.color_filter_strength" }).Any(), "a fresh install has nothing on hold but small print: " + string.Join(" ", Off()));
        foreach (var code in new[] { "en-ryusui", "en-definitive", "pt-BR", "de" })
        {
            var off = Off(("language", code));
            check(new[] { "ap.enabled", "retroachievements.enabled", "read.aloud", "read.captions", "extra.shop_compare", "mouse.enabled", "gba.battle", "gba.portraits", "play.run", "de.names", "video.palette_pack" }.All(off.Contains), code + ": what cannot work is greyed out");
            check(!off.Intersect(new[] { "language", "play.text", "play.battles", "play.exp", "play.zenny", "comfort.flash", "comfort.waves", "wide.enabled", "wide.shape", "wide.battle", "music.original", "music.volume", "fixes.crashes", "fixes.kuwadora", "game.rewind", "video.fullscreen", "input.confirm", "language.zip", "gba.rom", "extra.enemy_hp", "extra.sort_bag", "guide.enabled", "guide.pad", "stats.enabled", "timer.mode", "video.motion", "play.battle_speed" }).Any(), code + ": what works is not");
            check(new[] { "rando.enabled", "de.enemies", "de.fusion" }.All(id => off.Contains(id) == (code == "en-definitive")), code + ": the randomizer and the rules, but in the hack");
            check(off.Contains("play.charms") == (code == "en-definitive"), code + ": the scarf and the collar, but in the hack");
            check(off.Contains("fixes.agility_up") == (code == "en-definitive"), code + ": a fix the hack has itself");
        }
        var spanish = Off(("language", "es"));
        check(new[] { "retroachievements.enabled", "read.aloud" }.All(spanish.Contains) && !spanish.Intersect(new[] { "rando.enabled", "ap.enabled", "extra.enemy_hp", "guide.enabled", "de.enemies", "gba.battle", "play.run" }).Any(), "a text-only translation keeps the rest");
        check(Why("de.enemies", ("language", "en-definitive")) == "Already built into the Definitive Edition." && Why("rando.enabled", ("ap.enabled", "on"))!.Contains("Archipelago") && Why("ap.enabled", ("rando.enabled", "on")) is null
            && Why("retroachievements.enabled", ("rando.enabled", "on")) is not null && Why("de.shops", ("rando.enabled", "on"), ("rando.shops", "on")) is not null && Why("de.shops", ("rando.enabled", "on")) is null, "randomizer, Archipelago and achievements");
        check(Why("video.stretch", ("video.integer", "on")) is not null && Why("video.borders", ("video.stretch", "on")) is not null && Why("music.volume", ("music.original", "on")) is not null && Why("rando.hidden", ("rando.preset", "custom")) is null, "picture and sound");
        var waiting = Conflicts.Waiting(options, With(adapter, ("language", "de"), ("ap.enabled", "on"), ("extra.shop_compare", "on"), ("play.run", "1"), ("extra.enemy_hp", "2"), ("de.enemies", "1"), ("play.exp", "1")));
        check(waiting.Order().SequenceEqual(new[] { "Archipelago", "Compare gear in shops", "Run" }.Order()), "what waits is named once each: " + string.Join(", ", waiting));
        check(Conflicts.Waiting(options, With(adapter)).Count == 0, "and nothing is named when nothing waits");
        check(Conflicts.PageNote("Archipelago", options, With(adapter, ("language", "en-ryusui")))!.Contains("Nothing on this page works") && Conflicts.PageNote("Gameplay", options, With(adapter, ("language", "en-ryusui")))!.StartsWith("You play in English (Ryusui)") && Conflicts.PageNote("Gameplay", options, With(adapter)) is null, "each page says it at the top");
    }

    private static bool Says(Control top, string text) => top.Text.Contains(text) || top.Controls.Cast<Control>().Any(child => Says(child, text));

    public static void Window(GameAdapter adapter, Action<string> choose, Action<bool, string> check)
    {
        Exception? failure = null;
        var thread = new Thread(() =>
        {
            try
            {
                var pictures = Environment.GetEnvironmentVariable("BOF2_PICTURES");
                foreach (var code in new[] { "en", "en-ryusui", "en-definitive" })
                {
                    choose(code);
                    using var form = new LauncherForm(new LauncherController(adapter), null, new SimulatedControllerBackend());
                    using var host = new Unseen { ClientSize = form.Size };
                    form.TopLevel = false;
                    host.Controls.Add(form);
                    host.Show();
                    form.Show();
                    ToolWords.Attach(form, adapter);
                    Control Row(string id) => form.Controls.Find("option:" + id, true).FirstOrDefault() ?? throw new Exception("FAIL: no row " + id + " on the page");
                    string Said(string id) => form.Controls.Find("option-note:" + id, true).FirstOrDefault()?.Text ?? "";
                    void Page(string name, string key)
                    {
                        form.Navigate(key);
                        if (pictures is null) return;
                        Directory.CreateDirectory(pictures);
                        form.PerformLayout();
                        Application.DoEvents();
                        using var bitmap = new Bitmap(form.Width, form.Height);
                        form.DrawToBitmap(bitmap, new Rectangle(Point.Empty, form.Size));
                        bitmap.Save(Path.Combine(pictures, $"{name}-{code}.png"));
                    }
                    Page("play", "play");
                    Page("mods", "section:" + GameAdapter.ModsPage);
                    var buttons = new[] { TranslationFinder.RyusuiId, TranslationFinder.GetId, TranslationFinder.OriginalId }.Select(id => form.Controls.Find("tool-run:" + id, true).Single().Text).ToArray();
                    check(buttons[0] == (code == "en-ryusui" ? "Turn off" : "Turn on") && buttons[1] == "Get or add it" && buttons[2] == (code == "en" ? "It is on" : "Turn on"), code + ": the buttons say what they do: " + string.Join(", ", buttons));
                    check(form.Controls.Find("section-intro", true).Single().Text == Conflicts.Overview, "the page says what is supported and what goes together");
                    Page("language", "language");
                    Page("randomizer", "section:Randomizer");
                    check(Row("rando.enabled").Enabled == (code != "en-definitive") && Said("rando.enabled").Contains("Off in") == (code == "en-definitive"), code + ": the randomizer row");
                    Page("gameplay", "section:Gameplay");
                    check(Row("play.text").Enabled && Row("play.run").Enabled == (code == "en"), code + ": text speed stays, running does not");
                    Page("battles", "section:Battles and menus");
                    Page("definitive", "section:Definitive");
                    check(Row("de.enemies").Enabled == (code != "en-definitive"), code + ": the Definitive rules");
                    if (code != "en") continue;
                    Page("credits", "credits");
                    check(adapter.Credits.Validated().Groups.Count == 10 && Says(form, "ThegreatBen") && Says(form, "Ryusui"), "the Credits page names the people");
                }
            }
            catch (Exception error) { failure = error; }
        });
        thread.SetApartmentState(ApartmentState.STA);
        thread.Start();
        thread.Join();
        if (failure is not null) throw failure;
    }
}
