using System.Globalization;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using Companion.Launcher.Core;
using Companion.Launcher.Input;

/// <summary>A planned write to one game file: its bytes as read, their revision, and the new bytes.</summary>
public sealed record FileEdit(string Path, byte[]? Original, string Revision, byte[] Updated);

/// <summary>
/// The game's own settings that the launcher shows, in the two files the game reads beside its executable: config.ini
/// (snesrecomp's runner/src/desktop/config.c) and keybinds.ini. Only changed keys are written; comments, order and
/// unknown keys stay exactly as they were.
///
/// TO ADD A ROW: add one line to <see cref="Fields"/> (Bool, Choice, Int or Hotkey). The page is the second argument;
/// a new page name makes a new page, in the order the lines come. Nothing else needs changing: reading, writing,
/// validation, a fresh config.ini and the tests all go through the table.
///
/// Keys config.c knows but this game's host does not use have no row: [Graphics] Widescreen ([Widescreen] Enabled
/// decides), Mode7Enabled, Mode7Scale and Mode7Supersample (the game never shows Mode 7) and NewRenderer (set again every frame), [Rewind] Interval (kept as it is), [Controller] Action1Key (the guide has its own key row) and Action3, SaveStateMenuPad
/// and LauncherGesture, [KeyMap] OpenLauncher, ToggleWidescreen and the debug keys, [General] SkipLauncher and
/// EnableSnes9xOracle, [Netplay].
/// </summary>
public static partial class NativeConfig
{
    public const string ConfigFile = "config.ini", DefaultConfigFile = "config.default.ini", KeybindsFile = "keybinds.ini";
    public const string RetroAchievementsId = "retroachievements.enabled", WindowSizeId = "video.window_size", ShaderId = "video.shader", PadId = "input.pad", LanguageId = "language", PalettePackId = "video.palette_pack";
    public const string GbaPage = "GBA version", GbaRomId = "gba.rom", PatchId = "gba.patch", PortraitsId = "gba.portraits", BattleUiId = "gba.battle";

    /// <summary>One key of config.ini and its row.</summary>
    private sealed record Field(string Section, string Key, OptionDefinition Option)
    {
        /// <summary>What the game does when an existing config.ini lacks the key, where that differs from a fresh file's value.</summary>
        public JsonElement? Absent { get; init; }
        /// <summary>The game reads this Boolean as a number: "true" would mean off.</summary>
        public bool NumberOnly { get; init; }
        /// <summary>Other spellings the game accepts, turned into the row's own value (null: not a value).</summary>
        public Func<string, string?>? Spelling { get; init; }
        /// <summary>A Choice whose file value may be something else the game accepts: it is then listed too, instead of being misreported.</summary>
        public bool Open { get; init; }
    }

    /// <summary>Where a row is kept in config.ini, or two empty words for a row of another file.</summary>
    public static (string Section, string Key) KeyOf(string id) => Places.TryGetValue(id, out var place) ? place : ("", "");
    private static readonly Lazy<Dictionary<string, (string, string)>> PlacesOnce = new(() => Fields!.ToDictionary(field => field.Option.Id, field => (field.Section, field.Key), StringComparer.Ordinal));
    private static Dictionary<string, (string, string)> Places => PlacesOnce.Value;

    private static Field Choice(string id, string page, string label, string section, string key, string fallback, string help, params (string Value, string Label)[] choices) =>
        new(section, key, new(id, page, label, OptionKind.Choice, OptionValue.From(fallback), help, Choices: choices.Select(c => new ChoiceItem(c.Value, c.Label)).ToArray()));
    private static Field Bool(string id, string page, string label, string section, string key, bool fallback, string help) =>
        new(section, key, new(id, page, label, OptionKind.Boolean, OptionValue.From(fallback), help));
    private static Field Int(string id, string page, string label, string section, string key, int fallback, int min, int max, string help) =>
        new(section, key, new(id, page, label, OptionKind.Integer, OptionValue.From(fallback), help, min, max));
    private static Field Hotkey(string id, string label, string key, string fallback, string help) =>
        new("KeyMap", key, OptionDefinition.KeyBinding(id, "Hotkeys", label, fallback, help + " Click, then press the key or key combination.", chords: true));

    private const string ReportKeyId = "key.report", ReportKey = "F9";

    private static readonly (string Value, string Label)[] Times = Enumerable.Range(0, 8).Select(n => ($"{n}", $"{n + 1}x")).Append(("8", "16x")).ToArray();

    /// <summary>Every row of the Definitive page.</summary>
    public static IEnumerable<string> DefinitiveIds => Fields.Where(f => f.Option.Section == "Definitive").Select(f => f.Option.Id);

    private static readonly Field[] Fields =
    {
        // ---- Game
        Bool("game.resume", "Game", "Resume where you left off", "General", "Autosave", false,
            "Quitting saves the moment into save-state slot 1, and the next start carries on from it. Anything you keep in slot 1 is replaced each time. The game's own saves are not touched.") with { NumberOnly = true },
        Choice("game.turbo_speed", "Game", "Fast-forward speed", "General", "TurboSpeed", "0",
            "How fast the game runs while you hold the fast-forward key (Tab). The fixed speeds are upper limits: a slower computer may not reach the higher ones.",
            ("0", "As fast as possible"), ("2", "2x"), ("3", "3x"), ("4", "4x"), ("6", "6x"), ("8", "8x"), ("16", "16x")) with { Open = true },
        Bool("game.rewind", "Game", "Rewind", "Rewind", "Enabled", true,
            "Keeps the last few seconds so you can step back with the Rewind key. Off uses a little less memory."),
        Choice("game.rewind_length", "Game", "Rewind length", "Rewind", "Depth", "60",
            "How far back you can go. Longer uses more memory.",
            ("60", "6 seconds"), ("120", "12 seconds"), ("240", "24 seconds")) with { Open = true },
        Bool("game.reports", "Game", "Record for problem reports", "General", "ProblemReports", true,
            "Keeps the last seconds of play in memory, so a report you make with Report a problem in the in-game settings can show how it happened. Nothing is written until you save a report, and nothing is ever sent by itself."),

        // ---- Gameplay and Comfort: the game's own options (src/bof2_options.c has the same table; docs/OPTIONS.md)
        Choice("play.text", "Gameplay", "Text speed", "Gameplay", "TextSpeed", "0",
            "How fast dialogue appears. Pauses, choices and scenes that play by themselves keep their timing.",
            ("0", "Original"), ("1", "Fast"), ("2", "Instant")),
        Choice("play.run", "Gameplay", "Run", "Gameplay", "Run", "0",
            "Walk at twice the speed. With Always, hold B to walk. Slow ground stays slow.",
            ("0", "Off"), ("1", "Hold B"), ("2", "Always")),
        Choice("play.battles", "Gameplay", "Random battles", "Gameplay", "RandomBattles", "3",
            "How often enemies attack while you walk. Story and boss battles always happen.",
            ("0", "Off"), ("1", "1/4 as many"), ("2", "Half as many"), ("3", "Normal"), ("4", "2x"), ("5", "3x"), ("6", "4x"), ("7", "8x"), ("8", "16x")),
        Choice("play.charms", "Gameplay", "Better Holy Scarf and Collar", "Gameplay", "ScarfCollar", "0",
            "The Holy Scarf (HolySF) halves random battles and the Collar doubles them, on anyone in the party. In the original they change little, about a quarter, and only on the member in front.", ("0", "Off"), ("1", "On")),
        Choice("play.battle_speed", "Gameplay", "Battle speed", "Gameplay", "BattleSpeed", "0",
            "How fast attacks, spells and enemy turns play out. Battle menus and messages keep their speed, and so does the music.",
            ("0", "Normal"), ("1", "2x"), ("2", "3x"), ("3", "4x")),
        Choice("play.exp", "Gameplay", "Experience", "Gameplay", "ExpRate", "0",
            "Multiplies the experience each battle gives.", Times),
        Choice("play.zenny", "Gameplay", "Zenny", "Gameplay", "ZennyRate", "0",
            "Multiplies the money each battle gives, up to 65535 a battle.", Times),
        Choice("play.max_stats", "Gameplay", "Max stats", "Gameplay", "MaxStats", "0",
            "A cheat: everyone in the party has the highest attack, defence, agility, wisdom and luck. HP and AP stay as they are. Off gives your own stats back.",
            ("0", "Off"), ("1", "On")),
        Choice("comfort.flash", "Comfort", "Reduce flashing", "Gameplay", "ReduceFlashing", "0",
            "Dims the picture when it flashes, so it brightens slowly. Lowers the risk for photosensitive players but cannot promise the game is safe.",
            ("0", "Off"), ("1", "On")),
        Choice("comfort.waves", "Comfort", "Wave effects", "Gameplay", "WaveEffects", "1",
            "Ripples in some places, spells and scenes. Off holds the picture still.",
            ("1", "On"), ("0", "Off")),
        Bool("fixes.slowdown", "Gameplay", "Smooth battles", "Gameplay", "SmoothBattles", false,
            "Removes the slowdown the original has in busy battles. New, and tested less than the rest."),
        Bool("fixes.crashes", "Gameplay", "Fix crashes in the original game", "Gameplay", "FixCrashes", true,
            "Stops crashes the original game has, like trading in a priceless item at a shop. Changes nothing else."),
        Bool("fixes.agility_up", "Gameplay", "The Ag-Up spell works", "Gameplay", "FixAgilityUp", false,
            "In the original, the spell Ag-Up does nothing. On, it doubles the fighter's agility until the battle ends."),
        Bool("fixes.shaman_luck", "Gameplay", "Shamans change luck", "Gameplay", "FixShamanLuck", false,
            "In the original, the luck bonus of united shamans is never added. On, it is. You see it the next time the game works out that character's stats, for example when you change equipment."),
        Bool("fixes.kuwadora", "Gameplay", "Kuwadora's last phase", "Gameplay", "FixKuwadora", false,
            "Below a quarter of his HP, Kuwadora should start casting spells. In the original he never does. On makes that fight harder."),
        Bool("fixes.babaruku", "Gameplay", "Babaruku's spells", "Gameplay", "FixBabaruku", false,
            "Babaruku should choose his spells by how much HP he has left. In the original he looks at the HP of your first fighter instead. He also misjudges when to drain AP, and his own Shield spell weakens him."),
        Bool("fixes.enemy_magic", "Gameplay", "Enemies mind their HP and AP", "Gameplay", "FixEnemyMagic", false,
            "Guardian cures himself when he is badly hurt, the old man helps every Guardeye, and some enemies drain AP or stop casting when theirs runs low. In the original these checks never work. On makes some fights harder."),

        // ---- Stats and timer (src/bof2_lifetime.c, bof2_timer.c; docs/STATS.md)
        Bool("stats.enabled", "Stats and timer", "Lifetime stats", "Gameplay", "Stats", false,
            "Counts battles, enemies, the biggest hit, knock-outs, fish, steps, zenny and play time, for each save and for everything you have played. See them with Show stats in the in-game settings. Your saves are not touched.") with { NumberOnly = true },
        Choice("timer.mode", "Stats and timer", "Speedrun timer", "Gameplay", "Timer", "0",
            "Real time is the clock on the wall. Game time counts the game's own frames and stops while the settings are open. Times and splits are kept in the speedrun folder.",
            ("0", "Off"), ("1", "Real time"), ("2", "Game time"), ("3", "Both")),
        Choice("timer.start", "Stats and timer", "Timer starts with", "Gameplay", "TimerStart", "0",
            "What starts a run: a new game, or any save file you choose.",
            ("0", "A new game"), ("1", "Any save file")),
        Choice("timer.splits", "Stats and timer", "Splits", "Gameplay", "TimerSplits", "0",
            "All bosses, in any order, ending with the last battle. Your own list is splits.json in the speedrun folder; start from splits.example.json there.",
            ("0", "All bosses"), ("1", "My own list")),
        Choice("timer.corner", "Stats and timer", "Timer on screen", "Gameplay", "TimerCorner", "0",
            "The corner it is shown in. Hidden, it still counts.",
            ("0", "Top right"), ("1", "Top left"), ("2", "Bottom right"), ("3", "Bottom left"), ("4", "Hidden")),

        // ---- Battles and menus (docs/BATTLES_AND_MENUS.md)
        Choice("extra.enemy_hp", "Battles and menus", "Enemy HP", "Gameplay", "EnemyHp", "0",
            "In battle, shows a gauge under each enemy you can see. Bars and numbers also shows how many HP it has left.",
            ("0", "Off"), ("1", "Bars"), ("2", "Bars and numbers")),
        Bool("extra.shop_compare", "Battles and menus", "Compare gear in shops", "Gameplay", "ShopCompare", false,
            "When you buy gear, each portrait shows how it would change attack or defense, and V how it would change vigor. E means that member wears it now. In widescreen, a list beside the picture shows everyone who has joined. The equip page says \"same\" when a thing changes nothing."),
        Bool("extra.shop_owned", "Battles and menus", "Show what you own in shops", "Gameplay", "ShopOwned", false,
            "When you buy, shows how many you have in the bag and in storage, and how many are worn."),
        Bool("extra.notes", "Battles and menus", "Clearer descriptions", "Gameplay", "ClearNotes", false,
            "Attack spells tell their element, power and target. Accessories and gear with a hidden bonus tell what it is."),
        Bool("extra.sort_bag", "Battles and menus", "Keep the bag in order", "Gameplay", "SortBag", false,
            "Sorts the bag and joins stacks each time you open the menu, a shop or a battle, as Clean in the item menu does. Undoes an order you made by hand."),

        // ---- GBA version
        new("Gameplay", "GbaRom", OptionDefinition.FilePath(GbaRomId, GbaPage, "Your GBA ROM", "", PathPicker.File("GBA ROMs", "gba"),
            "Your own Breath of Fire II (USA) GBA ROM. Never copied or changed.")),
        new("Gameplay", "PortraitPatch", OptionDefinition.FilePath(PatchId, GbaPage, "Portrait patch", "", PathPicker.File("Portrait patch", "ips", "zip"),
            "Without the ROM: GBA Portraits 1.2 by GoodLuckTrying, .ips or zip.")),
        Choice(PortraitsId, GbaPage, "Portraits", "Gameplay", "Portraits", "0",
            "GBA shows the faces of the Game Boy Advance version in the menus and shops. Needs one of the two files above.",
            ("0", "SNES"), ("1", "GBA")),
        Choice(BattleUiId, GbaPage, "Battle screen", "Gameplay", "BattleUi", "0",
            "GBA draws battles with the panels, windows and letters of the Game Boy Advance version. Only the picture changes. Needs your GBA ROM.",
            ("0", "SNES"), ("1", "GBA")),
        Choice("gba.colors", GbaPage, "GBA colours", "Gameplay", "GbaColors", "1",
            "The pictures were made for the dark GBA screen and look glaring on yours. Corrected softens them. The patch keeps its own colours.",
            ("1", "Corrected"), ("0", "As on the GBA")),
        // ---- Field Guide (src/bof2_options.c, src/bof2_fieldguide.c; docs/FIELD_GUIDE.md)
        Bool("guide.enabled", "Field Guide", "Keep the Field Guide", "Gameplay", "FieldGuide", false,
            "Records where you have been and what you have fought, from now on, and keeps it with each save: maps with their chests, the world map, monsters, shamans, your town and your own notes. Nothing in the game changes."),
        Choice("guide.key", "Field Guide", "Key", "Gameplay", "GuideKey", "0",
            "Opens the Field Guide while you walk. The game waits meanwhile. The same key, Esc or B closes it.",
            ("0", "M"), ("1", "N"), ("2", "G"), ("3", "J"), ("4", "K"), ("5", "None")),
        Choice("guide.pad", "Field Guide", "Controller button", "Controller", "Action1Pad", "9",
            "Opens the Field Guide while you walk. L3 and R3 are the stick clicks. With Select held, R3 still opens rewind. On an Android handheld, C is the first left paddle and Z the first right one.",
            ("9", "R3"), ("8", "L3"), ("17", "First right paddle"), ("18", "First left paddle"), ("19", "Second right paddle"), ("20", "Second left paddle"), ("0", "None")) with { Open = true },
        Choice("guide.monsters", "Field Guide", "Monster details", "Gameplay", "GuideMonsters", "0",
            "When the guide tells a monster's strength, weak spots and drops.",
            ("0", "Once beaten"), ("1", "Once met")),
        Bool("guide.spoilers", "Field Guide", "Spoilers", "Gameplay", "GuideSpoilers", false,
            "Also shows what you have not found: chests, hidden items, and who can live in your town and what they do."),
        Bool("guide.missable", "Field Guide", "Missable notices", "Gameplay", "MissableNotices", false,
            "A short line when someone here could move to your town. Each house takes one person for good. Works without the Field Guide too."),
        Bool("guide.window", "Field Guide", "Map window", "Gameplay", "GuideWindow", false,
            "The guide's map in a second window beside the game. Tab in it turns the page. Needs the Field Guide."),

        // ---- Definitive: rules and balance from the Definitive Edition, each its own switch (docs/DEFINITIVE.md)
        Choice("de.party", "Definitive", "Change party", "Gameplay", "PartyChange", "0",
            "Opens the game's own party screen while you walk, almost anywhere. The button is your own, not the game's: L3 (the left stick, pressed) on a controller and E on the keyboard. Change it under Controllers and Keyboard. Start does nothing while you walk in the original, so it can open the screen too. B leaves without a change. It stays closed until you have a home in Township and five members, and where the story needs certain members; a message then says why.",
            ("0", "Off"), ("1", "Button"), ("2", "Button and Start")),
        Choice("de.share", "Definitive", "Shared experience", "Gameplay", "SharedExp", "0",
            "Members who stay out of the fight learn too. Half and Full give each of them that share of the battle's experience, and the fighters keep all of theirs. Equal gives everyone the full amount and first lifts everybody to the most experience anyone has. Members who are knocked out get nothing. Only fighters announce new levels.",
            ("0", "Off"), ("1", "Half"), ("2", "Full"), ("3", "Equal")),
        Choice("de.uncap_damage", "Definitive", "Uncapped damage", "Gameplay", "UncapDamage", "0",
            "A hit can do up to 9999 instead of 999, and the number shows four digits.", ("0", "Off"), ("1", "On")),
        Choice("de.uncap_stats", "Definitive", "Uncapped stats", "Gameplay", "UncapStats", "0",
            "Attack, defence, agility and AP of your members go up to 999 instead of 511. Wisdom and luck stay at 255 at most, and enemies keep the old limit. Turning it off again cuts what is above 511.", ("0", "Off"), ("1", "On")),
        Choice("de.enemies", "Definitive", "Enemies", "Gameplay", "DeEnemies", "0",
            "Definitive numbers for HP, attack, defence, agility, wisdom, experience and zenny of enemies, their weaknesses, and how strong their own attacks are.", ("0", "Off"), ("1", "On")),
        Choice("de.items", "Definitive", "Items and gear", "Gameplay", "DeItems", "0",
            "Definitive strengths, prices, wearers and effects of weapons, armour and items. Three new items come with it: an apple, a sword of the Goo King and the weapon Ouroboros. Turning it off leaves items you own in your bag, with the original numbers.", ("0", "Off"), ("1", "On")),
        Choice("de.spells", "Definitive", "Spells", "Gameplay", "DeSpells", "0",
            "Definitive strength, AP cost and element of spells. Dragons cost a fixed amount of AP instead of all of it.", ("0", "Off"), ("1", "On")),
        Choice("de.learn", "Definitive", "Spell learning", "Gameplay", "DeLearn", "0",
            "Who learns which spell at which level, as in the Definitive Edition: Nina gets Warp and Jean gets Exit. Spells already learned stay.", ("0", "Off"), ("1", "On")),
        Choice("de.start", "Definitive", "Starting members", "Gameplay", "DeStart", "0",
            "Members who join from now on start with the Definitive stats and gear. Those who already joined do not change.", ("0", "Off"), ("1", "On")),
        Choice("de.levels", "Definitive", "Experience and level gains", "Gameplay", "DeLevels", "0",
            "Definitive experience for each level, and what each level gives. Levels already reached stay as they are, and progress to the next level is carried over both ways.", ("0", "Off"), ("1", "On")),
        Choice("de.drops", "Definitive", "Item drops", "Gameplay", "DeDrops", "0",
            "What enemies leave behind, and how often.", ("0", "Off"), ("1", "On")),
        Choice("de.shops", "Definitive", "Shop goods", "Gameplay", "DeShops", "0",
            "One shop sells another helmet.", ("0", "Off"), ("1", "On")),
        Choice("de.wisdom", "Definitive", "Spells hurt enemies more", "Gameplay", "DeWisdom", "0",
            "Wisdom no longer shields enemies: every spell does about 124% of its base damage to them, instead of 88 to 116%. Your members keep the protection of their own wisdom.", ("0", "Off"), ("1", "On")),
        Choice("de.status", "Definitive", "Status spells hit more", "Gameplay", "DeStatus", "0",
            "Sleep, silence and the like work more often, for you and for enemies. Holy light never misses the undead.", ("0", "Off"), ("1", "On")),
        Choice("de.elements", "Definitive", "Element guards add up", "Gameplay", "DeElements", "0",
            "Each piece of gear against an element takes more off a hit: half with one, a quarter with two, nothing gets through three.", ("0", "Off"), ("1", "On")),
        Choice("de.gear", "Definitive", "Stronger gear effects", "Gameplay", "DeGear", "0",
            "DreamBR halves AP costs. DmndBR and KingHT stop instant death. LifeBR halves elemental spells, and with SacredSH and SilverHT halves the chance of status spells. LoveBR, LifeBR and life armour each give back 1 HP a step, and Spar regains 1 HP a step.", ("0", "Off"), ("1", "On")),
        Choice("de.skills", "Definitive", "Better skills", "Gameplay", "DeSkills", "0",
            "Wake, Nature and Will succeed more often.", ("0", "Off"), ("1", "On")),
        Choice("de.fusion", "Definitive", "Fusion lasts", "Gameplay", "DeFusion", "0",
            "A member united with shamans stays so at low HP. Only a knockout parts them.", ("0", "Off"), ("1", "On")),
        Choice("de.smoke", "Definitive", "Smoke stops battles", "Gameplay", "DeSmoke", "0",
            "The Smoke spell and item keep all random battles away for 128 steps. In the original they only make them rarer, for 64.", ("0", "Off"), ("1", "On")),
        Choice("de.warp", "Definitive", "Warp to Dologany", "Gameplay", "DeWarp", "0",
            "Dologany is on the Warp list once you have been there.", ("0", "Off"), ("1", "On")),
        Choice("de.boombada", "Definitive", "Easier Boombada", "Gameplay", "DeBoombada", "0",
            "Twenty lessons are enough to learn the spell. In the original it takes luck as well.", ("0", "Off"), ("1", "On")),
        Choice("de.names", "Definitive", "Definitive names", "Gameplay", "DeNames", "0",
            "Items, gear and monsters have the names of the Definitive Edition, shortened to the eight letters that fit the original's windows. A small sign in front of each weapon and piece of armor shows its kind: sword, dagger, bow, claws, staff, ring, whip, armor, clothes, helmet, shield or gloves. The story text keeps the old names, and so do people in it.", ("0", "Off"), ("1", "On")),
        Choice("de.ending", "Definitive", "Play on after the ending", "Gameplay", "DeEnding", "0",
            "When the last picture of the ending stands still, any button takes the party back to the world, before the last battle. Ryu keeps the strength of Infinity: 300 attack, 250 defence, 150 agility and 100 wisdom more. Save as usual. In the original the game stops at that picture.", ("0", "Off"), ("1", "On")),

        // ---- Language (src/bof2_lang.c, docs/LANGUAGES.md)
        Choice(LanguageId, "Language", "Language", "Language", "Language", Translations.English,
            "Ryusui's English is installed. The others need your own download: see the Translations and mods page. Each language has its own saves. RetroAchievements work in the original English only. Takes effect the next time the game starts.",
            Translations.All.Select(entry => (entry.Code, entry.Name)).Prepend((Translations.English, "English")).ToArray()),

        // ---- Widescreen (src/bof2_widescreen.c)
        Bool("wide.enabled", "Widescreen", "Widescreen", "Widescreen", "Enabled", false,
            "Shows more of towns, dungeons and the world map at the sides instead of black bars. Menus and story pictures keep their original width. Also in the in-game settings."),
        Choice("wide.shape", "Widescreen", "Shape", "Widescreen", "Shape", "fit",
            "How wide the picture gets. Fit fills the window or screen you have, up to 32:9.",
            ("fit", "Fit the screen"), ("16:9", "16:9"), ("21:9", "21:9"), ("32:9", "32:9")),
        Choice("wide.battle", "Widescreen", "Battle sides", "Widescreen", "BattleSides", "art",
            "Battle grounds were drawn only as wide as the original screen. Art carries the ground on with its own tiles, Blur fills the sides with a soft blur, and Black leaves them empty.",
            ("art", "Art"), ("blur", "Blur"), ("black", "Black")),

        // ---- Display
        Choice("video.fullscreen", "Display", "Window or fullscreen", "Graphics", "Fullscreen", "0",
            "How the game opens. Alt+Enter switches while you play.",
            ("0", "Window"), ("1", "Fullscreen"), ("2", "Fullscreen, changing the display mode")),
        Int("video.scale", "Display", "Window scale", "Graphics", "WindowScale", 3, 1, 10,
            "How many times the SNES picture's size the window opens at. Ctrl+Up and Ctrl+Down change it while you play.") with { Absent = OptionValue.From(2) },
        new("Graphics", "WindowSize", new(WindowSizeId, "Display", "Exact window size", OptionKind.Text, OptionValue.From("Auto"),
            "Auto uses the window scale above. For an exact size, type width x height, such as 1280x960.")),
        Choice("video.aspect", "Display", "Pixel shape", "Graphics", "DisplayAspect", "4:3",
            "4:3 stretches the picture the way a TV did. 8:7 keeps every pixel square.",
            ("4:3", "4:3 (as on a TV)"), ("8:7", "8:7 (square pixels)"), ("1:1", "1:1 (square picture)")) with { Spelling = Aspect },
        Bool("video.stretch", "Display", "Stretch to fill the window", "Graphics", "IgnoreAspectRatio", false,
            "Fills the whole window whatever its shape, instead of keeping the picture's shape."),
        Bool("video.integer", "Display", "Whole-number scaling", "Graphics", "IntegerScaling", false,
            "Enlarges the picture only by whole steps, so every pixel is the same size. Leaves a border on most screens."),
        Bool("video.borders", "Display", "Blurred borders", "Graphics", "BlurBorders", false,
            "Fills the space beside the picture with a blurred copy of it instead of black."),
        Bool("video.sprites", "Display", "Remove sprite flicker", "Graphics", "NoSpriteLimits", true,
            "The console could draw only so many sprites on a line, so crowded scenes flickered. On draws them all.") with { Absent = OptionValue.From(false) },

        // ---- Smooth motion (src/bof2_motion.c, docs/SMOOTH_MOTION.md)
        Bool("video.motion", "Display", "Smooth motion", "Gameplay", "SmoothMotion", false,
            "For screens faster than 60 Hz (75, 120, 144, 240 Hz or variable refresh). Draws pictures between the game's frames in which everything has moved part of the way, so walking glides. Nothing is blended. It adds one frame of input lag; set Run-ahead frames to 1 to take it away. Not used together with a shader.") with { NumberOnly = true },
        // ---- Palette packs (src/bof2_palette.c, docs/PALETTE_PACKS.md); the packs folder fills the list
        Choice(PalettePackId, "Display", "Palette pack", "Gameplay", "PalettePack", PalettePacks.Off,
            "Other colours for characters and enemies, made by people. Only the picture changes; the game, its saves and achievements do not. None comes with the game: add one below.",
            (PalettePacks.Off, "Off")) with { Open = true },

        // ---- Filters
        Bool("video.smooth", "Filters", "Smooth the picture", "Graphics", "LinearFiltering", false,
            "Blends pixel edges when the picture is enlarged. Off keeps every pixel sharp."),
        new("Graphics", "Shader", ShaderPath()) { Open = true },
        Bool("video.shader_warmup", "Filters", "Prepare the shader before the game shows", "Graphics", "ShaderWarmup", true,
            "Avoids a stutter in the first seconds when a shader is on."),
        Bool("video.blend", "Filters", "Blend frames", "Graphics", "FrameBlend", false,
            "Mixes each frame with the one before, so flickering effects look see-through as they did on a TV."),
        Choice("video.color_filter", "Filters", "Colour filter", "Graphics", "ColorFilter", "none",
            "Shifts colours that are hard to tell apart with a colour vision deficiency. The simulations show what others see.",
            ("none", "None"), ("protanopia", "Protanopia (red)"), ("deuteranopia", "Deuteranopia (green)"), ("tritanopia", "Tritanopia (blue)"),
            ("protanopia-sim", "Simulate protanopia"), ("deuteranopia-sim", "Simulate deuteranopia"), ("tritanopia-sim", "Simulate tritanopia")) with { Spelling = ColorFilter },
        Int("video.color_filter_strength", "Filters", "Colour filter strength (%)", "Graphics", "ColorFilterStrength", 70, 0, 100,
            "How far the colour filter moves colours. 0 leaves them as they are."),

        // ---- Performance
        Choice("video.renderer", "Performance", "Renderer", "Graphics", "Renderer", "auto",
            "Which graphics system draws the picture. Automatic suits most computers. Shaders need Automatic or OpenGL.",
            ("auto", "Automatic"), ("opengl", "OpenGL"), ("direct3d11", "Direct3D 11"), ("direct3d12", "Direct3D 12"), ("vulkan", "Vulkan"), ("direct3d", "Direct3D 9"), ("software", "Software (no graphics card)")) with { Open = true, Spelling = Lower },
        Choice("video.vsync", "Performance", "Vertical sync", "Graphics", "VSync", "1",
            "Stops tearing. Adaptive lets a late frame tear rather than stutter, where the graphics driver supports it.",
            ("1", "On"), ("0", "Off"), ("adaptive", "Adaptive")) with { Spelling = VSync },
        Choice("video.pacing", "Performance", "Frame pacing", "Graphics", "FramePacing", "auto",
            "How frames meet your monitor. Automatic suits every screen. Locked is for 60 Hz screens. Variable refresh is for G-Sync and FreeSync monitors.",
            ("auto", "Automatic"), ("lock", "Locked (60 Hz screens)"), ("vrr", "Variable refresh (G-Sync, FreeSync)")) with { Spelling = Lower },
        Int("video.runahead", "Performance", "Run-ahead frames", "General", "RunAhead", 0, 0, 4,
            "Cuts this many frames of input lag. 0 is off. Each frame costs more processor time."),
        Bool("video.autodelay", "Performance", "Read the controller later in each frame", "General", "AutoFrameDelay", false,
            "Waits as long as your computer can afford before each frame, so button presses show sooner."),
        Bool("input.thread", "Performance", "Read controllers on their own thread", "General", "ControllerThread", false,
            "Can shorten input lag a little with some controllers."),
        Bool("video.nodelay", "Performance", "No waiting between frames", "General", "DisableFrameDelay", false,
            "Only for a screen set to exactly 60 Hz with vertical sync on. On any other screen the game runs at the wrong speed."),
        Bool("video.fps", "Performance", "Show the frame rate", "General", "DisplayPerfInTitle", false,
            "Shows the frame rate from the start. The Show speed key turns it on and off while you play."),
        Bool("video.frametimes", "Performance", "Show the frame time graph", "General", "FrameTimePanel", false,
            "Draws how long each frame takes, for tracking down stutter."),

        // ---- Audio
        Bool("audio.enabled", "Audio", "Sound", "Sound", "EnableAudio", true,
            "Off plays the game silently."),
        Int("audio.volume", "Audio", "Volume (%)", "Sound", "Volume", 100, 0, 100,
            "The game's own volume. Keypad + and - change it in 5% steps while you play."),
        Choice("audio.channels", "Audio", "Stereo or mono", "Sound", "AudioChannels", "2",
            "Mono plays the same sound in both ears.",
            ("2", "Stereo"), ("1", "Mono")),
        Choice("audio.rate", "Audio", "Sample rate", "Sound", "AudioFreq", "32000",
            "32000 Hz is the console's own rate. Try 48000 Hz if your sound device crackles.",
            ("32000", "32000 Hz (as the SNES)"), ("44100", "44100 Hz"), ("48000", "48000 Hz")) with { Open = true },
        Choice("audio.buffer", "Audio", "Sound buffer", "Sound", "AudioSamples", "512",
            "Smaller is quicker to react; larger stops crackling on a busy computer.",
            ("256", "256 samples (quickest)"), ("512", "512 samples"), ("1024", "1024 samples"), ("2048", "2048 samples (safest)")) with { Open = true },
        Choice("music.after_battle", "Audio", "Music pack after a battle", "Sound", "AfterBattle", "0",
            "What a music pack's song does when the battle is over.",
            ("0", "Go on where it was"), ("1", "Start again")),
        Choice("music.fast_forward", "Audio", "Music while fast-forwarding", "Sound", "FastForwardMusic", "0",
            "Normal tempo keeps music and sounds at their own speed while the game runs faster. A music pack always plays at its own speed.",
            ("0", "Normal tempo"), ("1", "Sped up"), ("2", "Mute")),

        // ---- Music (kept short, so that Import is in view) and Reading (src/bof2_sound.c; docs/MUSIC.md, docs/READ_ALOUD.md)
        Bool("music.original", "Music", "Use original music", "Sound", "OriginalMusic", false,
            "Plays the game's own music and leaves your music pack where it is."),
        Choice("music.volume", "Music", "Pack volume", "Sound", "PackVolume", "0",
            "How loud the pack's music is beside the game's own sounds.",
            Enumerable.Range(0, 10).Select(n => ($"{n}", $"{100 - 10 * n}%")).ToArray()),
        Bool("read.aloud", "Reading", "Read text aloud", "Sound", "ReadAloud", false,
            "A Windows voice reads each page of dialogue, battle messages and shop talk. The game never waits for it."),
        new("Sound", "Voice", new("read.voice", "Reading", "Voice", OptionKind.Choice, OptionValue.From(""),
            "The voices installed in Windows. More can be added in Windows Settings, under Speech.", Choices: Voices.Choices())) { Open = true },
        Choice("read.speed", "Reading", "Voice speed", "Sound", "VoiceSpeed", "1",
            "How fast the voice reads.",
            ("0", "Slow"), ("1", "Normal"), ("2", "Fast"), ("3", "Fastest")),
        Choice("read.volume", "Reading", "Voice volume", "Sound", "VoiceVolume", "0",
            "How loud the voice is.",
            Enumerable.Range(0, 10).Select(n => ($"{n}", $"{100 - 10 * n}%")).ToArray()),
        Bool("read.captions", "Reading", "Captions", "Sound", "Captions", false,
            "Shows each page again in large plain capitals at the top of the picture, with or without the voice."),

        // ---- Input
        Choice("input.confirm", "Input", "Confirm button", "Gameplay", "ConfirmButton", "0",
            "Which face button confirms on a controller. B (Nintendo layout): the right button confirms and the bottom one cancels, as on a Super Nintendo pad. A (Xbox layout): the bottom button confirms and the right one cancels. It swaps whatever you set for SNES A and B; the keyboard is unchanged.",
            ("0", "B (Nintendo layout)"), ("1", "A (Xbox layout)")),
        Bool("input.pad_enabled", "Input", "Play with a controller", "GamepadMap", "EnableGamepad1", true,
            "Off ignores controllers, so only the keyboard plays. Buttons are set on the Controller page."),
        Choice(PadId, "Input", "Which controller", "Controller", "GuidP1", "",
            "Any takes the first one connected. Choose one if the game picks the wrong one. To see a controller here, connect it before opening this launcher.",
            ("", "Any controller")) with { Open = true, Spelling = text => text.ToLowerInvariant() },
        Choice("input.keyboard", "Input", "Play with the keyboard", "Controller", "SourceP1", "1",
            "Off stops the keys on the Keyboard page from playing the game. Hotkeys still work.",
            ("1", "On"), ("2", "Off")) with { Spelling = text => text == "0" ? "2" : text },
        Choice("input.rewind_gesture", "Input", "Open rewind from the controller", "Controller", "RewindGesture", "Select+R3",
            "Buttons held together to open the rewind strip. L3 and R3 are the stick clicks.",
            ("Select+R3", "Select + R3"), ("Select+L3", "Select + L3"), ("L3+R3", "L3 + R3"), ("none", "None")) with { Open = true },

        Choice("input.settings_gesture", "Input", "Open the in-game settings from the controller", "Controller", "SettingsGesture", "Select+L",
            "Buttons held together to open the settings menu while you play. L3 and R3 are the stick clicks.",
            ("Select+L", "Select + L"), ("Select+L3", "Select + L3"), ("L3+R3", "L3 + R3"), ("none", "None")) with { Open = true },

        // ---- Mouse (src/bof2_mouse.c, docs/MOUSE.md)
        Bool("mouse.enabled", "Input", "Mouse in the game's menus", "Gameplay", "Mouse", false,
            "Point at a menu row, an item, an enemy or a letter and the game's own cursor goes there. Left click chooses, right click goes back, the wheel scrolls. In dialogue, a click turns the page.") with { NumberOnly = true },
        Choice("mouse.pointer", "Input", "Show the mouse pointer", "Gameplay", "MousePointer", "0",
            "Automatic shows it while you move the mouse and for three seconds after. Only counts with the mouse switched on.",
            ("0", "Automatic"), ("1", "Always"), ("2", "Never")),

        // ---- Hotkeys
        Hotkey("key.settings", "In-game settings", "SettingsMenu", "Escape", "Opens the settings menu over the game."),
        Hotkey("key.turbo", "Fast-forward (hold)", "Turbo", "Tab", "Hold to run the game faster."),
        Hotkey("key.rewind", "Rewind", "Rewind", "F8", "Opens the rewind strip, to step back a few seconds."),
        Hotkey("key.statemenu", "Save-state menu", "SaveStateMenu", "F7", "Opens the save-state menu, with a picture of each slot. It loads and saves every slot, also those without a key."),
        Hotkey("key.report", "Report a problem", "ReportProblem", "F9", "Saves one file that shows what went wrong, for you to send. It is also in the in-game settings."),
        Hotkey("key.pause", "Pause", "Pause", "Shift+P", "Pauses the game."),
        Hotkey("key.pausedim", "Pause and dim", "PauseDimmed", "P", "Pauses and darkens the picture."),
        Hotkey("key.reset", "Reset", "Reset", "Ctrl+R", "Restarts the game, like the console's Reset button."),
        Hotkey("key.fullscreen", "Window or fullscreen", "Fullscreen", "Alt+Enter", "Switches between a window and fullscreen."),
        Hotkey("key.bigger", "Bigger window", "WindowBigger", "Ctrl+Up", "Makes the window one size bigger.") with { Absent = OptionValue.From(KeyNames.None) },
        Hotkey("key.smaller", "Smaller window", "WindowSmaller", "Ctrl+Down", "Makes the window one size smaller.") with { Absent = OptionValue.From(KeyNames.None) },
        Hotkey("key.volup", "Volume up", "VolumeUp", "Keypad +", "Raises the volume by 5%."),
        Hotkey("key.voldown", "Volume down", "VolumeDown", "Keypad -", "Lowers the volume by 5%."),
        Hotkey("key.screenshot", "Screenshot", "Screenshot", "PrintScreen", "Saves a picture of the screen. Needs the Automatic or OpenGL renderer."),
        Hotkey("key.perf", "Show speed", "DisplayPerf", "F", "Shows or hides the frame rate."),
        Hotkey("key.renderer", "Picture code test", "ToggleRenderer", "R", "A developer's test key with no visible effect in this version. Clear it to free the key."),
        Hotkey("key.vsync", "Vertical sync on/off", "ToggleVSync", KeyNames.None, "Switches vertical sync."),
        Hotkey("key.blend", "Blend frames on/off", "ToggleFrameBlend", KeyNames.None, "Switches frame blending."),
        Hotkey("key.runahead", "Run-ahead frames", "ToggleRunAhead", KeyNames.None, "Steps through the run-ahead settings."),

        // ---- RetroAchievements (shown on that page)
        Bool(RetroAchievementsId, "RetroAchievements", "Use RetroAchievements", "General", "RetroAchievements", true,
            "The game signs in with the saved token and awards Casual (softcore) achievements while you play. Without a sign-in it does nothing."),
    };

    // ---------------------------------------------------------------- keys kept in lists and in keybinds.ini

    /// <summary>[KeyMap] Load/Save: one comma list each. The game has keys for slots 1 to 4 only; a list's further entries are kept as they are.</summary>
    private static readonly OptionDefinition[] LoadSlots = Enumerable.Range(1, 4).Select(n =>
        OptionDefinition.KeyBinding($"key.load{n}", "Save states", $"Load slot {n}", $"F{n}", $"Loads save-state slot {n}.", chords: true)).ToArray();
    private static readonly OptionDefinition[] SaveSlots = Enumerable.Range(1, 4).Select(n =>
        OptionDefinition.KeyBinding($"key.save{n}", "Save states", $"Save slot {n}", $"Shift+F{n}", $"Saves the moment into slot {n}.", chords: true)).ToArray();

    /// <summary>keybinds.ini [player1]: the SNES pad on the keyboard.</summary>
    private static readonly (string Key, string Label, string Fallback)[] PadKeys =
    {
        ("up", "Up", "Up"), ("down", "Down", "Down"), ("left", "Left", "Left"), ("right", "Right", "Right"),
        ("a", "A", "X"), ("b", "B", "Z"), ("x", "X", "S"), ("y", "Y", "A"),
        ("l", "L", "C"), ("r", "R", "V"), ("start", "Start", "Return"), ("select", "Select", "Right Shift"),
    };
    private static readonly OptionDefinition[] PadKeyOptions = PadKeys.Select(k =>
        OptionDefinition.KeyBinding("pad." + k.Key, "Keyboard", k.Label, k.Fallback, "The key for the SNES " + k.Label + " button. Click, then press a key.")).ToArray();

    /// <summary>config.ini [Controller] Action2Key: the port's own Change party button (src/bof2_party.c), an SDL scancode.
    /// The game gives a missing key its default (E); 0 is no key.</summary>
    public const string PartyKeyId = "party.key", PartyKeySetting = "Action2Key", PartyPadSetting = "Action2Pad";
    private static readonly OptionDefinition PartyKey = OptionDefinition.KeyBinding(PartyKeyId, "Keyboard", "Change party", "E",
        "Opens the party screen while you walk, when Change party is on (Definitive page). It is the port's own button, not one of the SNES pad's. Click, then press a key.");

    /// <summary>SDL scancodes of the key names the launcher writes (SDL_scancode.h).</summary>
    private static readonly Dictionary<string, int> Scancodes = BuildScancodes();
    private static Dictionary<string, int> BuildScancodes()
    {
        var map = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);
        for (var c = 'A'; c <= 'Z'; c++) map[c.ToString()] = 4 + (c - 'A');
        for (var c = '1'; c <= '9'; c++) map[c.ToString()] = 30 + (c - '1');
        map["0"] = 39;
        string[] run = { "Return", "Escape", "Backspace", "Tab", "Space", "-", "=", "[", "]", "\\", "#", ";", "'", "`", ",", ".", "/", "CapsLock" };
        for (var i = 0; i < run.Length; i++) map[run[i]] = 40 + i;
        for (var i = 1; i <= 12; i++) map["F" + i] = 57 + i;
        string[] nav = { "PrintScreen", "ScrollLock", "Pause", "Insert", "Home", "PageUp", "Delete", "End", "PageDown", "Right", "Left", "Down", "Up", "Numlock",
            "Keypad /", "Keypad *", "Keypad -", "Keypad +", "Keypad Enter", "Keypad 1", "Keypad 2", "Keypad 3", "Keypad 4", "Keypad 5", "Keypad 6",
            "Keypad 7", "Keypad 8", "Keypad 9", "Keypad 0", "Keypad ." };
        for (var i = 0; i < nav.Length; i++) map[nav[i]] = 70 + i;
        map["Application"] = 101; map["Keypad ="] = 103; map["Menu"] = 118;
        for (var i = 13; i <= 24; i++) map["F" + i] = 104 + (i - 13);
        string[] mods = { "Left Ctrl", "Left Shift", "Left Alt", "Left GUI", "Right Ctrl", "Right Shift", "Right Alt", "Right GUI" };
        for (var i = 0; i < mods.Length; i++) map[mods[i]] = 224 + i;
        return map;
    }
    private static int ScancodeOf(string name) => Scancodes.TryGetValue(name, out var code) ? code : 0;
    private static string? KeyNameOf(int scancode) => scancode <= 0 ? KeyNames.None : Scancodes.FirstOrDefault(pair => pair.Value == scancode).Key;

    // ---------------------------------------------------------------- the rows for one game folder

    /// <summary>Every row, in page order. The folder decides three things: the shaders beside the game, the controllers
    /// connected (through the game's SDL3 library), and values in config.ini that no list has.</summary>
    public static IReadOnlyList<OptionDefinition> Options(string gameFolder, IEnumerable<ControllerDeviceInfo>? controllers = null)
    {
        IniDocument? document = null;
        try { if (Directory.Exists(gameFolder)) (document, _) = new NativeFileStore(Path.Combine(gameFolder, ConfigFile)).ReadIni(); }
        catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException or DecoderFallbackException) { }
        var rows = Fields.Select(field =>
        {
            var option = field.Option;
            if (option.Id == ShaderId && Shaders(gameFolder) is { Length: > 0 } shaders)
                option = new(ShaderId, option.Section, option.Label, OptionKind.Choice, option.DefaultValue, "A look for the picture, such as an old TV or smoother pixel art.",
                    Choices: shaders.Prepend(new ChoiceItem("", "None")).ToArray());
            if (option.Id == "video.renderer" && !OperatingSystem.IsWindows())
                option = option with { Choices = option.Choices!.Where(c => !c.Value.StartsWith("direct3d", StringComparison.Ordinal)).ToArray() };
            if (option.Id == PadId && controllers is not null)
                option = option with { Choices = option.Choices!.Concat(controllers.Where(c => PadGuid().IsMatch(c.Guid)).DistinctBy(c => c.Guid.ToLowerInvariant())
                    .Select(c => new ChoiceItem(c.Guid.ToLowerInvariant(), c.Name))).ToArray() };
            if (option.Id == PalettePackId)   // a list that grows when a pack is added (GameAdapter.Palettes.cs)
                option = option with { Choices = option.Choices!.Concat(PalettePacks.Installed(gameFolder).Select(PalettePacks.Choice)).ToList() };
            // A value the file has and the list has not.
            if (field.Open && option.Kind == OptionKind.Choice && document?.Get(field.Section, field.Key) is { } raw && Normalize(field, StripComment(raw)) is { Length: > 0 } text
                && Accepts(option.Id, text) && !option.Choices!.Any(c => c.Value.Equals(text, StringComparison.OrdinalIgnoreCase)))
                option = option with { Choices = option.Choices!.Append(new ChoiceItem(text, option.Id == PadId ? "The one saved before (not connected)" : text + " (set in the file)")).ToList() };
            return option;
        }).ToList();
        rows.InsertRange(rows.FindIndex(o => o.Section == "Language"), SideOptions);
        // Keyboard before Hotkeys, save states after them.
        rows.InsertRange(rows.FindIndex(o => o.Section == "Hotkeys"), PadKeyOptions.Append(PartyKey));
        rows.InsertRange(rows.FindLastIndex(o => o.Section == "Hotkeys") + 1, LoadSlots.Concat(SaveSlots));
        return rows;
    }

    /// <summary>Which unlisted values the game itself would accept.</summary>
    private static bool Accepts(string id, string text)
    {
        int? number = int.TryParse(text, NumberStyles.None, CultureInfo.InvariantCulture, out var n) ? n : null;
        return id switch
        {
            "game.turbo_speed" => number is >= 2 and <= 16,
            "audio.rate" => number is >= 11025 and <= 48000,
            "audio.buffer" => number is >= 64 and <= 32768 && (number & (number - 1)) == 0,
            PadId => PadGuid().IsMatch(text),
            _ => true,
        };
    }

    private static OptionDefinition ShaderPath() => OptionDefinition.FilePath(ShaderId, "Filters", "Shader", "", PathPicker.File("Shaders", "glslp", "glsl", "slangp"),
        "A .glslp, .glsl or .slangp shader file, for looks such as an old TV. Leave it empty for none. Needs the Automatic or OpenGL renderer.");

    /// <summary>The shaders shipped beside the game, assets\shaders\*.glslp and, with librashader.dll there to run them,
    /// *.slangp, stored as the relative path the game expects.</summary>
    private static ChoiceItem[] Shaders(string gameFolder)
    {
        try
        {
            var folder = Path.Combine(gameFolder, "assets", "shaders");
            return Path.IsPathFullyQualified(gameFolder) && Directory.Exists(folder)
                ? Directory.GetFiles(folder, "*.glslp").Concat(File.Exists(Path.Combine(gameFolder, "librashader.dll")) ? Directory.GetFiles(folder, "*.slangp") : Array.Empty<string>()).Select(Path.GetFileName).OrderBy(name => name, StringComparer.OrdinalIgnoreCase)
                    .Select(name => new ChoiceItem("assets/shaders/" + name, Path.GetFileNameWithoutExtension(name)!.Replace('-', ' '))).ToArray()
                : Array.Empty<ChoiceItem>();
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException) { return Array.Empty<ChoiceItem>(); }
    }

    // ---------------------------------------------------------------- reading

    public static (Dictionary<string, JsonElement> Values, string Revision) Read(string gameFolder, IReadOnlyList<OptionDefinition> options)
    {
        var values = new Dictionary<string, JsonElement>(StringComparer.Ordinal);
        var (document, configRevision) = new NativeFileStore(Path.Combine(gameFolder, ConfigFile)).ReadIni();
        foreach (var field in Fields)
        {
            var option = options.FirstOrDefault(o => o.Id == field.Option.Id) ?? field.Option;   // a row this system does not show
            var text = document?.Get(field.Section, field.Key);
            // The renderer has an older key, OutputMethod, that decides while Renderer is missing or empty.
            if (field.Key == "Renderer" && string.IsNullOrWhiteSpace(text is null ? null : StripComment(text)))
                text = document?.Get("Graphics", "OutputMethod") is not { } method ? null : StripComment(method).ToLowerInvariant() switch { "opengl" => "opengl", "sdl-software" => "software", _ => null };
            values[option.Id] = text is null ? (document is null ? null : field.Absent) ?? option.DefaultValue.Clone()
                : Parse(field, option, StripComment(text)) ?? option.DefaultValue.Clone();
        }
        ReadSlots(document, "Load", LoadSlots, values);
        ReadSlots(document, "Save", SaveSlots, values);
        if (document is not null && KeysAreOld(document))
            foreach (var (id, old) in OldStateKeys)
            {
                var now = Fields.First(field => field.Option.Id == id).Option.DefaultValue;
                if (old.Contains(values[id].GetString(), StringComparer.OrdinalIgnoreCase)
                    && !Fields.Any(field => field.Section == "KeyMap" && field.Option.Id != id && values[field.Option.Id].GetString() == now.GetString())
                    && !LoadSlots.Concat(SaveSlots).Any(slot => values[slot.Id].GetString() == now.GetString()))
                    values[id] = now.Clone();
            }
        // A file from before the report key: the game leaves F9 to whatever the file already uses it for.
        if (document is not null && document.Get("KeyMap", "ReportProblem") is null && KeyInUse(document, values, ReportKey)) values[ReportKeyId] = OptionValue.From(KeyNames.None);
        values[PartyKeyId] = document?.Get("Controller", PartyKeySetting) is { } party && int.TryParse(StripComment(party), NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out var code)
            && KeyNameOf(code) is { } keyName ? OptionValue.From(keyName) : PartyKey.DefaultValue.Clone();
        var (pad, padRevision) = new NativeFileStore(Path.Combine(gameFolder, KeybindsFile)).ReadIni();
        for (var i = 0; i < PadKeys.Length; i++)
            values[PadKeyOptions[i].Id] = pad?.Get("player1", PadKeys[i].Key) is { } raw && KeyNames.Normalize(StripComment(raw), false) is { } key
                ? OptionValue.From(key) : PadKeyOptions[i].DefaultValue.Clone();
        return (values, configRevision + "+" + padRevision + ReadSideFiles(gameFolder, values));
    }

    /// <summary>The keys the save-state menu and rewind had before F7 and F8. The game moves them once in a file without
    /// KeyMapVersion 2, so the rows show the new keys already; a key saved here comes with that version, and stays.</summary>
    private static readonly (string Id, string[] Old)[] OldStateKeys = { ("key.statemenu", new[] { "F11" }), ("key.rewind", new[] { "Backspace", "F12" }) };
    private static bool KeysAreOld(IniDocument document) => !(document.Get("KeyMap", "KeyMapVersion") is { } text && int.TryParse(StripComment(text), out var version) && version >= 2);

    private static bool KeyInUse(IniDocument document, Dictionary<string, JsonElement> values, string name) =>
        Fields.Any(field => field.Section == "KeyMap" && field.Option.Id != ReportKeyId && values[field.Option.Id].GetString() == name)
        || new[] { "Load", "Save" }.Any(key => document.Get("KeyMap", key) is { } raw && KeyNames.SplitList(StripComment(raw)).Any(k => KeyNames.Normalize(k, true) == name));

    private static void ReadSlots(IniDocument? document, string key, OptionDefinition[] slots, Dictionary<string, JsonElement> values)
    {
        var list = document?.Get("KeyMap", key) is { } raw ? KeyNames.SplitList(StripComment(raw)) : null;
        for (var i = 0; i < slots.Length; i++)
            values[slots[i].Id] = list is null ? slots[i].DefaultValue.Clone()
                : i < list.Count && KeyNames.Normalize(list[i], true) is { } name ? OptionValue.From(name) : OptionValue.From(KeyNames.None);
    }

    // ---------------------------------------------------------------- writing

    /// <summary>What is wrong with these values, beyond what each row's kind already checks.</summary>
    public static IEnumerable<string> Problems(IReadOnlyDictionary<string, JsonElement> values)
    {
        if (values.TryGetValue(WindowSizeId, out var size) && !IsWindowSize(size.GetString() ?? ""))
            yield return "Exact window size: type Auto, or a width and height such as 1280x960 (at least 256x224).";
        if (values.TryGetValue(ShaderId, out var shader) && shader.GetString() is { Length: > 0 } path)
        {
            if (path.Contains('#')) yield return "Shader: the game cannot read a path with # in it. Rename the folder or file.";
            else if (Path.GetExtension(path).ToLowerInvariant() is not (".glslp" or ".glsl" or ".slangp")) yield return "Shader: choose a .glslp, .glsl or .slangp file.";
        }
    }

    /// <summary>A hotkey the game cannot read, or null: in [KeyMap] a comma parts two keys and # starts a comment. Only what changed is judged.</summary>
    public static string? KeyProblem(IReadOnlyDictionary<string, JsonElement> before, IReadOnlyDictionary<string, JsonElement> after) =>
        Fields.Where(field => field.Section == "KeyMap").Select(field => field.Option).Concat(LoadSlots).Concat(SaveSlots)
            .FirstOrDefault(row => after[row.Id].GetString() is { } key && (key.EndsWith(',') || key.EndsWith('#')) && key != before[row.Id].GetString()) is { } wrong
            ? $"{wrong.Label}: the game cannot read the key {after[wrong.Id].GetString()} there. Choose another one." : null;

    private static bool IsWindowSize(string text) => text.Trim() is var t && (t.Equals("Auto", StringComparison.OrdinalIgnoreCase)
        || WindowSize().Match(t) is { Success: true } m && int.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture) is >= 256 and <= 16384
            && int.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture) is >= 224 and <= 16384);

    /// <summary>The file writes for the changed values.</summary>
    public static IReadOnlyList<FileEdit> Plan(string gameFolder, IReadOnlyDictionary<string, JsonElement> before, IReadOnlyDictionary<string, JsonElement> after)
    {
        bool Changed(string id) => after[id].GetRawText() != before[id].GetRawText();
        var edits = new List<FileEdit>();
        var changed = Fields.Where(field => Changed(field.Option.Id)).ToList();
        var loadChanged = LoadSlots.Any(slot => Changed(slot.Id));
        var saveChanged = SaveSlots.Any(slot => Changed(slot.Id));
        var partyChanged = Changed(PartyKeyId);
        if (changed.Count > 0 || loadChanged || saveChanged || partyChanged)
        {
            var store = new NativeFileStore(Path.Combine(gameFolder, ConfigFile));
            var (bytes, revision) = store.Read();
            var document = IniDocument.FromBytes(bytes ?? StartingConfig(gameFolder));
            foreach (var field in changed) Write(document, field, after[field.Option.Id]);
            if (loadChanged) WriteSlots(document, "Load", LoadSlots, after);
            if (saveChanged) WriteSlots(document, "Save", SaveSlots, after);
            if ((loadChanged || saveChanged || changed.Any(field => field.Section == "KeyMap")) && KeysAreOld(document))
            {
                foreach (var field in Fields.Where(field => OldStateKeys.Any(old => old.Id == field.Option.Id) && document.Get(field.Section, field.Key) is not null))
                    Write(document, field, after[field.Option.Id]);
                document.Set("KeyMap", "KeyMapVersion", "2");
            }
            if (partyChanged) document.Set("Controller", PartyKeySetting, ScancodeOf(after[PartyKeyId].GetString()!).ToString(CultureInfo.InvariantCulture));
            edits.Add(new(store.FilePath, bytes, revision, document.ToBytes()));
        }
        if (PadKeyOptions.Any(option => Changed(option.Id)))
        {
            var store = new NativeFileStore(Path.Combine(gameFolder, KeybindsFile));
            var (bytes, revision) = store.Read();
            // The game writes keybinds.ini on its first run; until then start from the same defaults.
            var document = IniDocument.FromBytes(bytes ?? Encoding.UTF8.GetBytes("# SNES Controller Keybinds\n"));
            for (var i = 0; i < PadKeys.Length; i++)
                if (bytes is null || Changed(PadKeyOptions[i].Id)) document.Set("player1", PadKeys[i].Key, after[PadKeyOptions[i].Id].GetString()!);
            edits.Add(new(store.FilePath, bytes, revision, document.ToBytes()));
        }
        edits.AddRange(PlanSideFiles(gameFolder, Changed, after));
        return edits;
    }

    private static void Write(IniDocument document, Field field, JsonElement value)
    {
        var raw = document.Get(field.Section, field.Key);
        var old = raw is null ? null : StripComment(raw);
        var comment = raw?.IndexOf('#') is int cut and >= 0 ? " " + raw[cut..] : "";
        document.Set(field.Section, field.Key, (value.ValueKind switch
        {
            JsonValueKind.True or JsonValueKind.False => BoolText(value.GetBoolean(), field.NumberOnly ? null : old),
            JsonValueKind.Number => value.GetInt32().ToString(CultureInfo.InvariantCulture),
            _ => value.GetString()!.Trim(),
        } + comment).TrimEnd());
    }

    private static void WriteSlots(IniDocument document, string key, OptionDefinition[] slots, IReadOnlyDictionary<string, JsonElement> values)
    {
        var kept = document.Get("KeyMap", key) is { } raw ? KeyNames.SplitList(StripComment(raw)).Skip(slots.Length) : Array.Empty<string>();
        document.Set("KeyMap", key, KeyNames.JoinList(slots.Select(slot => values[slot.Id].GetString()!).Concat(kept)));
    }

    /// <summary>
    /// What a config.ini starts from when the game has not made one yet: the release's config.default.ini, else a complete
    /// file with every row's own default. It has to be complete, because the game does not add keys to a file it finds.
    /// </summary>
    public static byte[] StartingConfig(string gameFolder)
    {
        var shipped = Path.Combine(gameFolder, DefaultConfigFile);
        if (File.Exists(shipped)) return File.ReadAllBytes(shipped);
        var document = IniDocument.Parse("# Breath of Fire II settings, read by the game when it starts.\n");
        foreach (var field in Fields)
            if (field.Option.DefaultValue is not { ValueKind: JsonValueKind.String } text || text.GetString() is { Length: > 0 }) Write(document, field, field.Option.DefaultValue);
        document.Set("GamepadMap", "Controls", "DpadUp, DpadDown, DpadLeft, DpadRight, Back, Start, B, A, Y, X, Lb, Rb");
        var defaults = LoadSlots.Concat(SaveSlots).ToDictionary(o => o.Id, o => o.DefaultValue);
        WriteSlots(document, "Load", LoadSlots, defaults);
        WriteSlots(document, "Save", SaveSlots, defaults);
        document.Set("KeyMap", "KeyMapVersion", "2");
        return document.ToBytes();
    }

    // ---------------------------------------------------------------- values

    private static string? Normalize(Field field, string text) => field.Spelling is { } spelling ? spelling(text) : text;

    private static JsonElement? Parse(Field field, OptionDefinition option, string text)
    {
        switch (option.Kind)
        {
            case OptionKind.Boolean:
                if (field.NumberOnly) return OptionValue.From(int.TryParse(Digits().Match(text).Value, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out var flag) && flag != 0);
                return ParseBool(text) is { } on ? OptionValue.From(on) : null;
            case OptionKind.Integer:
                return int.TryParse(text, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out var number)
                    ? OptionValue.From(Math.Clamp(number, option.Minimum ?? int.MinValue, option.Maximum ?? int.MaxValue)) : null;   // the game clamps too
            case OptionKind.Key:
                return text.Length == 0 ? OptionValue.From(KeyNames.None) : KeyNames.Normalize(text, option.KeyChords) is { } key ? OptionValue.From(key) : null;
            case OptionKind.Choice:
                var spelled = Normalize(field, text);
                return option.Choices!.FirstOrDefault(c => c.Value.Equals(spelled, StringComparison.OrdinalIgnoreCase)) is { } choice ? OptionValue.From(choice.Value) : null;
            default:
                return OptionValue.From(text);
        }
    }

    private static string? Lower(string text) => text.ToLowerInvariant();
    private static string? VSync(string text) => text.Equals("adaptive", StringComparison.OrdinalIgnoreCase) || text == "2" ? "adaptive" : ParseBool(text) is { } on ? (on ? "1" : "0") : null;
    private static string? Aspect(string text) => text.ToLowerInvariant() switch
    {
        "4:3" or "crt" or "0" => "4:3", "8:7" or "squarepixels" or "1" => "8:7", "1:1" or "squareframe" or "2" => "1:1", _ => null,
    };
    private static string? ColorFilter(string text) => text.ToLowerInvariant() switch
    {
        "" or "none" or "off" => "none",
        "protan" => "protanopia", "deutan" => "deuteranopia", "tritan" => "tritanopia",
        "protan-sim" => "protanopia-sim", "deutan-sim" => "deuteranopia-sim", "tritan-sim" => "tritanopia-sim",
        var other => other,
    };

    /// <summary>The runner's ParseBool: 0/1, true/false, yes/no, on/off, any case.</summary>
    private static bool? ParseBool(string text) => text.ToLowerInvariant() switch
    {
        "1" or "true" or "yes" or "on" => true,
        "0" or "false" or "no" or "off" => false,
        _ => null,
    };

    /// <summary>Writes a Boolean the way the file already spells it (true/false or 1/0).</summary>
    private static string BoolText(bool value, string? old) =>
        old?.ToLowerInvariant() is "true" or "false" ? (value ? "true" : "false") : (value ? "1" : "0");

    /// <summary>A value without its comment. The game's config.ini knows # only.</summary>
    public static string StripComment(string value)
    {
        var cut = value.IndexOf('#');
        return (cut < 0 ? value : value[..cut]).Trim();
    }

    [GeneratedRegex(@"^(\d{3,5})x(\d{3,5})$")] private static partial Regex WindowSize();
    [GeneratedRegex(@"^[+-]?\d+")] private static partial Regex Digits();
    [GeneratedRegex("^[0-9a-fA-F]{32}$")] private static partial Regex PadGuid();
}
