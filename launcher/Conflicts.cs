using System.Collections;
using System.Diagnostics.CodeAnalysis;
using System.Text.Json;
using Companion.Launcher.Core;

/// <summary>
/// What does not go together, in one place: which row has no effect with the player's other choices, and why, in words.
/// The launcher greys those rows out (GameAdapter.CheckOptions), each page says it at the top, and the Play page says what is waiting.
/// These are the game's own rules (Bof2LangOptionWorks and Bof2LangBuiltIn in src/bof2_lang.c, src/bof2_rando.c,
/// src/bof2_ap.c, src/bof2_sound.c); launcher/tests compares the two lists with the C file, so they cannot drift apart.
/// Nothing here changes a setting: a greyed-out row keeps its value for when it counts again.
/// </summary>
public static class Conflicts
{
    /// <summary>config.ini keys that work in translations with a program of their own (kProven in src/bof2_lang.c).</summary>
    public static readonly IReadOnlySet<string> Proven = new HashSet<string>
    {
        "TextSpeed", "RandomBattles", "ScarfCollar", "ExpRate", "ZennyRate", "MaxStats", "ConfirmButton", "ReduceFlashing", "WaveEffects", "Widescreen",
        "SmoothBattles", "FixCrashes", "FixAgilityUp", "FixShamanLuck", "FixKuwadora", "FixBabaruku", "FixEnemyMagic",
        "OriginalMusic", "PackVolume", "AfterBattle", "FastForwardMusic",
        "BattleSpeed", "SharedExp", "PartyChange", "UncapDamage", "UncapStats", "EnemyHp", "SortBag", "Stats", "Timer", "TimerStart", "TimerSplits", "TimerCorner", "SmoothMotion",
        "FieldGuide", "GuideKey", "GuideMonsters", "GuideSpoilers", "MissableNotices", "GuideWindow",
        "DeEnemies", "DeItems", "DeSpells", "DeLearn", "DeStart", "DeLevels", "DeDrops", "DeShops", "DeWisdom",
        "DeStatus", "DeElements", "DeGear", "DeSkills", "DeFusion", "DeSmoke", "DeWarp", "DeBoombada", "DeEnding",
    };
    /// <summary>What the Definitive Edition does itself, besides every key that starts with "De" (kIn in src/bof2_lang.c).</summary>
    public static readonly IReadOnlySet<string> BuiltIn = new HashSet<string> { "FixAgilityUp", "FixShamanLuck", "SharedExp", "PartyChange", "UncapDamage", "UncapStats" };

    private const string Originals = "the original English and Spanish";

    private static string Word(IReadOnlyDictionary<string, JsonElement> values, string id) => values.TryGetValue(id, out var value)
        ? value.ValueKind switch { JsonValueKind.True => "on", JsonValueKind.False => "off", JsonValueKind.String => value.GetString() ?? "", _ => value.GetRawText() } : "";
    private static bool On(IReadOnlyDictionary<string, JsonElement> values, string id) => Word(values, id) == "on";
    private static Translations.Entry? Language(IReadOnlyDictionary<string, JsonElement> values) => Translations.Find(Word(values, NativeConfig.LanguageId));

    /// <summary>Why the row <paramref name="id"/> has no effect with these choices, or null when it works.</summary>
    public static string? Reason(string id, IReadOnlyDictionary<string, JsonElement> values)
    {
        var language = Language(values);
        var own = language is { OwnCode: true } ? language : null;
        bool archipelago = own is null && On(values, "ap.enabled"), definitive = own?.Code == TranslationFinder.Definitive, randomizer = !definitive && !archipelago && On(values, "rando.enabled");
        var (section, key) = NativeConfig.KeyOf(id);

        if (id == NativeConfig.RetroAchievementsId)
            return language is not null ? $"Off in {language.Name}: achievements need the original English game."
                : archipelago ? "Off while Archipelago is on." : randomizer ? "Off while the randomizer is on." : null;
        if (id.StartsWith("read.", StringComparison.Ordinal))
            return language is not null ? $"Off in {language.Name}: only the original English can be read." : null;
        if (id.StartsWith("ap.", StringComparison.Ordinal))
            return own is not null ? $"Off in {own.Name}. Archipelago works in {Originals}." : null;
        if (id.StartsWith("rando.", StringComparison.Ordinal))
            return definitive ? "Off in the Definitive Edition, which has its own shops and treasure."
                : archipelago ? "Off while Archipelago is on: its room places the items."
                : id is "rando.hidden" or "rando.fishing" && Word(values, "rando.preset") != "custom" ? "Only used when What moves is set to Custom." : null;

        if (definitive && section == "Gameplay" && (BuiltIn.Contains(key) || key.StartsWith("De", StringComparison.Ordinal)))
            return "Already built into the Definitive Edition.";
        if (definitive && id == "play.charms") return $"Off in the Definitive Edition, which has its own code for them. It works in {Originals} and the other translations.";
        if (own is not null && id == "play.run") return $"{own.Name} has its own running: hold B.";
        if (own is not null && (id is NativeConfig.PalettePackId || section == "Gameplay" && key is not ("GbaRom" or "PortraitPatch")) && !Proven.Contains(key))
            return $"Off in {own.Name}. It works in {Originals}.";

        return id switch
        {
            "de.shops" when randomizer && On(values, "rando.shops") => "Off while the randomizer shuffles the shops.",
            "de.drops" when randomizer && On(values, "rando.drops") => "Off while the randomizer shuffles enemy drops.",
            "music.volume" or "music.after_battle" when On(values, "music.original") => "Not used while Use original music is on (Music page).",
            NativeConfig.ShaderId when Word(values, "video.renderer") is not ("" or "auto" or "opengl") => "Shaders need the Automatic or OpenGL renderer (Performance page).",
            "video.motion" when Shader(values) => "Not together with a shader (Filters page).",
            "video.shader_warmup" when !Shader(values) => "Only used with a shader.",
            "video.stretch" when On(values, "video.integer") => "Not used while Whole-number scaling is on.",
            "video.borders" when On(values, "video.stretch") && !On(values, "video.integer") => "Nothing to fill while the picture is stretched to the window.",
            "video.color_filter_strength" when Word(values, "video.color_filter") is "" or "none" => "Only used with a colour filter.",
            "game.rewind_length" when !On(values, "game.rewind") => "Only used with Rewind on.",
            _ => null,
        };
    }

    private static bool Shader(IReadOnlyDictionary<string, JsonElement> values) => Word(values, NativeConfig.ShaderId) is not ("" or "none" or "None")
        && Word(values, "video.renderer") is "" or "auto" or "opengl";

    /// <summary>The rows the player switched on that have no effect now, by label: what a translation, or Archipelago, puts on hold.</summary>
    public static IReadOnlyList<string> Waiting(IEnumerable<OptionDefinition> options, IReadOnlyDictionary<string, JsonElement> values)
    {
        var names = new List<string>();
        foreach (var option in options)
        {
            if (option.Kind is not (OptionKind.Boolean or OptionKind.Choice) || Reason(option.Id, values) is not { } why || why.StartsWith("Already", StringComparison.Ordinal)) continue;
            if (!values.TryGetValue(option.Id, out var value) || value.GetRawText() == option.DefaultValue.GetRawText()) continue;
            // A page with one switch of its own counts by that switch; small print of a display row is not news.
            if (option.Section is "Randomizer" or "Archipelago" && !option.Id.EndsWith(".enabled", StringComparison.Ordinal)) continue;
            if (option.Section is "Display" or "Filters" or "Audio" or "Music" or "Performance" or "RetroAchievements" && option.Id != NativeConfig.PalettePackId) continue;
            var name = option.Section == "Definitive" ? "the Definitive page" : option.Label;
            if (!names.Contains(name)) names.Add(name);
        }
        return names;
    }

    public static string List(IReadOnlyList<string> names) => names.Count switch
    {
        0 => "", 1 => names[0], <= 4 => string.Join(", ", names.Take(names.Count - 1)) + " and " + names[^1],
        _ => string.Join(", ", names.Take(3)) + $" and {names.Count - 3} more",
    };

    /// <summary>What to say at the top of a page, or null.</summary>
    public static string? PageNote(string section, IEnumerable<OptionDefinition> options, IReadOnlyDictionary<string, JsonElement> values)
    {
        if (section == GameAdapter.ModsPage) return Overview;
        var rows = options.Where(option => option.Section == section).ToList();
        var off = rows.Count(option => Reason(option.Id, values) is not null);
        if (section == "Definitive" && Language(values) is null)
            return "The Definitive Edition's rules, one by one, for the original story. To play the Definitive Edition itself, with its script and music, open Translations and mods.";
        if (off == 0) return null;
        var language = Language(values);
        if (language?.Code == TranslationFinder.Definitive && section == "Definitive")
            return "You play the Definitive Edition itself, which already has everything on this page. These switches are for the original story.";
        var playing = language is null ? "" : $"You play in {language.Name}. ";
        var back = language is { OwnCode: true } ? " To get everything back, open Translations and mods and turn on Original English." : "";
        if (off == rows.Count) return playing + "Nothing on this page works with what is switched on now. Your choices are kept." + back;
        return playing + "Greyed-out rows have no effect with what is switched on now. Each says why, and keeps your choice." + back;
    }

    public const string Overview =
        "All of these are supported. Use one at a time. Never patch your ROM: the game does it in memory.";

    public const string Together =
        "ONE AT A TIME: the original English, one translation (Ryusui's, Spanish, Portuguese or German), or the Definitive Edition. Each has its own saves.\n\n"
        + "WORKS WITH ALL OF THEM: widescreen, save states, rewind, text speed, battle speed, random battles, experience, zenny, Field Guide, enemy HP, stats and timer, smooth motion, reduced flashing and music packs.\n\n"
        + "ALL BUT THE DEFINITIVE EDITION: the randomizer and the switches on the Definitive page (the hack has those already).\n\n"
        + "ORIGINAL ENGLISH OR SPANISH ONLY: Archipelago, Run, shop comparison, the mouse in menus, the GBA look and palette packs.\n\n"
        + "ORIGINAL ENGLISH ONLY: RetroAchievements and reading aloud.\n\n"
        + "NOT TOGETHER: the randomizer and Archipelago (Archipelago wins). Both turn RetroAchievements off.\n\n"
        + "Anything that does not fit your choice is greyed out on its page and says why.";
}

/// <summary>The kit asks for a page's words each time it draws the page, so they can follow the player's choices.</summary>
internal sealed class PageNotes(IReadOnlyList<string> pages) : IReadOnlyDictionary<string, string>
{
    public Func<string, string?> Note { get; set; } = _ => null;
    public bool TryGetValue(string key, [MaybeNullWhen(false)] out string value) => (value = Note(key)) is not null;
    public string this[string key] => Note(key) ?? throw new KeyNotFoundException(key);
    public bool ContainsKey(string key) => Note(key) is not null;
    public IEnumerable<string> Keys => pages.Where(ContainsKey);
    public IEnumerable<string> Values => Keys.Select(key => this[key]);
    public int Count => Keys.Count();
    public IEnumerator<KeyValuePair<string, string>> GetEnumerator() => Keys.Select(key => new KeyValuePair<string, string>(key, this[key])).GetEnumerator();
    IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
}
