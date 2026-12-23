using System.Text.Json;
using Companion.Launcher.Core;

/// <summary>What does not go together, greyed out by the launcher (Conflicts.cs has the rules), and the Credits page.</summary>
public sealed partial class GameAdapter : IOptionAvailability, IGameCredits
{
    public OptionAvailability CheckOptions(ProfileDescriptor profile, IReadOnlyDictionary<string, JsonElement> values)
    {
        var answer = new OptionAvailability();
        foreach (var option in Definition.Options)
            if (Conflicts.Reason(option.Id, values) is { } why) answer.Disable(option.Id, why);
        return answer;
    }

    /// <summary>The same people as in README.md, Credits.</summary>
    public GameCredits Credits { get; } = new(
        "This project stands on other people's work. Being named here does not mean they endorse it. Of the hacks, patches, translations and music packs, only Ryusui's translation is included.",
        [
            new("This project", new Uri("https://github.com/rages4calm/BreathOfFire2SNESRecomp")),
            new("All credits, with links", new Uri("https://github.com/rages4calm/BreathOfFire2SNESRecomp#credits")),
            new("Breath of Fire II disassembly", new Uri("https://github.com/rages4calm/BreathOfFire2-Disassembly")),
            new("snesrecomp", new Uri("https://github.com/RetroPortingToolKit/snesrecomp")),
        ],
        [
            CreditGroup.WithRoles("English translation (included)", ("Ryusui", "translation"), ("d4s", "programming")),
            CreditGroup.WithRoles("Definitive Edition", ("ThegreatBen", "author"), ("chillyfeez", "ASM"), ("Nitrodon", "data"), ("Colmines92", "hacking"), ("Ryusui", "retranslation")),
            CreditGroup.Of("Spanish translation", "Vegetal Gibber", "CHRoNo") with { Note = "Vegetal Translations" },
            CreditGroup.Of("Brazilian Portuguese translation", "Dindo", "denim", "Taihen", "Saty", "Venom Snake"),
            CreditGroup.Of("German translation", "d4s", "Bredator", "Reaper84", "Flobo", "Hydr0x") with { Note = "Team BOF2" },
            CreditGroup.WithRoles("GBA portraits", ("GoodLuckTrying", "author"), ("Zarby89", "compression"), ("abyssonym", "palettes")),
            CreditGroup.WithRoles("Music packs", ("Cubear", "MSU-1 patch"), ("Nolan", "orchestral music"), ("JUD6MENT", "pack"), ("Craig", "pack")),
            CreditGroup.WithRoles("The framework", ("mstan and contributors", "snesrecomp"), ("snesrev", "zelda3, smw"), ("elzo_d", "LakeSnes"), ("SDL contributors", "window, input and sound")),
            CreditGroup.WithRoles("Shaders and colours", ("SnowflakePowered", "librashader"), ("TroggleMonkey", "CRT-Royale"), ("guest(r)", "crt-guest-advanced"), ("cgwg", "crt-geom"), ("EasyMode", "crt-easymode"),
                ("Sp00kyFox", "ScaleFX"), ("blargg", "NTSC filter"), ("Maxim Stepin", "hqx"), ("Zenju", "xBRZ"), ("Pokefan531 and hunterk", "GBA colours")),
            CreditGroup.WithRoles("Services", ("RetroAchievements", "and the authors of the Breath of Fire II set"), ("Archipelago", "and its contributors")),
        ],
        "Breath of Fire II is © Capcom. This project is not affiliated with or endorsed by Capcom.");
}
