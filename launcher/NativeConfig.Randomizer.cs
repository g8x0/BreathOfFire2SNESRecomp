using System.Globalization;
using System.Text;
using System.Text.Json;
using Companion.Launcher.Core;
using Companion.Launcher.Input;

/// <summary>The Randomizer and Archipelago pages. Each has a file of its own beside the game, which the game reads when it
/// starts: randomizer.ini (src/bof2_rando.c, docs/RANDOMIZER.md) and archipelago.ini (src/bof2_ap.c, docs/ARCHIPELAGO.md).
/// The game writes a few keys back (a fresh seed, On and Off from its own menu), so other lines are always kept.</summary>
public static partial class NativeConfig
{
    public const string RandomizerFile = "randomizer.ini", ArchipelagoFile = "archipelago.ini", ApPasswordId = "ap.password";
    /// <summary>What the password row shows when one is stored. The password itself is never read back into the window.</summary>
    public const string ApPasswordStored = "(saved)";

    private static (OptionDefinition Option, string Key) Row(string page, string id, string key, string label, string fallback, string help, params (string Value, string Label)[] choices) =>
        (new(id, page, label, choices.Length > 0 ? OptionKind.Choice : OptionKind.Text, OptionValue.From(fallback), help,
            Choices: choices.Length > 0 ? choices.Select(c => new ChoiceItem(c.Value, c.Label)).ToArray() : null), key);
    private static readonly (string, string)[] OffOn = { ("off", "Off"), ("on", "On") };

    private static readonly (OptionDefinition Option, string Key)[] RandomizerRows =
    {
        Row("Randomizer", "rando.enabled", "Enabled", "Randomizer", "off",
            "Shuffles where the items are, for a new game. Key items and story items never move, so every seed can be finished. Each seed keeps its own saves. Achievements are off while it is on. Takes effect the next time the game starts.", OffOn),
        Row("Randomizer", "rando.seed", "Seed", "Seed", "",
            "Any text. The same seed with the same choices gives the same game on every computer, so you can race a friend. Left empty, the game picks one and writes it here."),
        Row("Randomizer", "rando.new_seed", "NewSeed", "Next start", "keep",
            "New seed: the game picks a fresh one when it next starts, writes it in Seed above and goes back to This seed.", ("keep", "This seed"), ("new", "New seed")),
        Row("Randomizer", "rando.preset", "Preset", "What moves", "standard",
            "Standard: chests and dressers. Everything adds the sunken chests you fish up. Custom uses the two rows below.",
            ("standard", "Standard"), ("chests", "Chests only"), ("everything", "Everything"), ("custom", "Custom")),
        Row("Randomizer", "rando.hidden", "Hidden", "Dressers (Custom)", "on", "With Custom: shuffle the items in dressers and hidden walls.", OffOn),
        Row("Randomizer", "rando.fishing", "Fishing", "Sunken chests (Custom)", "off", "With Custom: shuffle the chests you fish up on the world map.", OffOn),
        Row("Randomizer", "rando.shops", "Shops", "Shops", "off", "Shuffles what the shops sell. Each thing keeps its price.", OffOn),
        Row("Randomizer", "rando.drops", "Drops", "Enemy drops", "off", "Shuffles what enemies leave behind.", OffOn),
        Row("Randomizer", "rando.spoiler", "Spoiler", "Spoiler file", "off",
            "Writes spoiler.txt, with every place and its item, beside the seed's saves (saves\\rando).", OffOn),
    };

    private static readonly (OptionDefinition Option, string Key)[] ArchipelagoRows =
    {
        Row("Archipelago", "ap.enabled", "Enabled", "Archipelago", "off",
            "Play a multiworld with others, in this game and many more. Chests, dressers and sunken chests then hold items for every player in the room, and yours reach you while you walk. Each room keeps its own saves. The randomizer and achievements are off while it is on. Takes effect the next time the game starts.", OffOn),
        Row("Archipelago", "ap.host", "Host", "Server", "archipelago.gg", "The room's server, as the room page shows it (for example archipelago.gg)."),
        (new("ap.port", "Archipelago", "Port", OptionKind.Integer, OptionValue.From(38281), "The room's port: the number after the colon in the room's address.", 1, 65535), "Port"),
        Row("Archipelago", "ap.slot", "Slot", "Slot name", "", "Your name in the room, exactly as in your player YAML. Capital letters count; at most 16 characters."),
        Row("Archipelago", ApPasswordId, "PasswordProtected", "Password", "",
            "Only when the room has one. It is stored " + (OperatingSystem.IsWindows() ? "encrypted for your Windows account" : HostPlatform.Mobile ? "in this app's private storage" : "in archipelago.ini, readable only by your account") + " and never shown again. Clear the row to remove it."),
        Row("Archipelago", "ap.deathlink", "DeathLink", "DeathLink", "off",
            "When your party falls in battle, everyone in the room with DeathLink falls too, and the other way round: at once if you are fighting, else in your next battle. Your player YAML gets the same choice, and the room's choice wins when the game connects. Also in the in-game settings.", OffOn),
    };

    private static readonly (string File, string Section, (OptionDefinition Option, string Key)[] Rows)[] SideFiles =
        { (RandomizerFile, "Randomizer", RandomizerRows), (ArchipelagoFile, "Archipelago", ArchipelagoRows) };

    private static IEnumerable<OptionDefinition> SideOptions => RandomizerRows.Concat(ArchipelagoRows).Select(row => row.Option)
        .Append(ArchipelagoTools.KeyItemsOption).Append(ArchipelagoTools.ProgressionOption);   // these two: the launcher's own settings.json

    private static string ReadSideFiles(string gameFolder, Dictionary<string, JsonElement> values)
    {
        var revisions = "";
        foreach (var (file, section, rows) in SideFiles)
        {
            var (document, revision) = new NativeFileStore(Path.Combine(gameFolder, file)).ReadIni();
            foreach (var (option, key) in rows)
                values[option.Id] = document?.Get(section, key)?.Trim() is { Length: > 0 } text ? SideValue(option, text) : option.DefaultValue.Clone();
            revisions += "+" + revision;
        }
        return revisions;
    }

    private static JsonElement SideValue(OptionDefinition option, string text) => option.Kind switch
    {
        _ when option.Id == ApPasswordId => OptionValue.From(ApPasswordStored),
        OptionKind.Integer => int.TryParse(text, NumberStyles.None, CultureInfo.InvariantCulture, out var n) && n >= option.Minimum && n <= option.Maximum ? OptionValue.From(n) : option.DefaultValue.Clone(),
        OptionKind.Choice => option.Choices!.FirstOrDefault(c => c.Value.Equals(text, StringComparison.OrdinalIgnoreCase)) is { } choice ? OptionValue.From(choice.Value) : option.DefaultValue.Clone(),
        _ => OptionValue.From(text),
    };

    private static IEnumerable<FileEdit> PlanSideFiles(string gameFolder, Func<string, bool> changed, IReadOnlyDictionary<string, JsonElement> after)
    {
        foreach (var (file, section, rows) in SideFiles)
        {
            if (!rows.Any(row => changed(row.Option.Id))) continue;
            var store = new NativeFileStore(Path.Combine(gameFolder, file));
            var (bytes, revision) = store.Read();
            var document = IniDocument.FromBytes(bytes ?? Encoding.UTF8.GetBytes("# Written by Breath of Fire II Companion and by the game's own menu.\n[" + section + "]\n"));
            foreach (var (option, key) in rows)
            {
                if (bytes is not null && !changed(option.Id)) continue;
                var text = option.Kind == OptionKind.Integer ? after[option.Id].GetInt32().ToString(CultureInfo.InvariantCulture) : after[option.Id].GetString()!;
                if (option.Id == ApPasswordId)
                {
                    if (text == ApPasswordStored) continue;   // unchanged: what is stored stays
                    text = OneLine(text, 127);
                    document.Set(section, key, text.Length == 0 ? "" : Dpapi.Protect(text));
                    continue;
                }
                document.Set(section, key, option.Id switch { "rando.seed" => SeedText(text), "ap.host" => OneLine(text, 255), "ap.slot" => OneLine(text, 63), _ => text });
            }
            yield return new(store.FilePath, bytes, revision, document.ToBytes());
        }
    }

    /// <summary>The room password the game would send.</summary>
    public static string StoredApPassword(string gameFolder)
    {
        var (document, _) = new NativeFileStore(Path.Combine(gameFolder, ArchipelagoFile)).ReadIni();
        return document?.Get("Archipelago", "PasswordProtected")?.Trim() is { Length: > 0 } stored ? Dpapi.Unprotect(stored) : "";
    }

    /// <summary>A seed as the game reads it: one line of printable ASCII, at most 64 characters.</summary>
    public static string SeedText(string text) => OneLine(new string(text.Where(ch => ch < 0x7F).ToArray()), 64);

    private static string OneLine(string text, int max)
    {
        var kept = new string(text.Where(ch => ch is >= ' ' and not (char)0x7F).ToArray()).Trim();
        return kept.Length > max ? kept[..max].TrimEnd() : kept;
    }
}
