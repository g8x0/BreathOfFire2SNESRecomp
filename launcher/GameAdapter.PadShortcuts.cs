using Companion.Launcher.Core;
using Companion.Launcher.Input;


/// <summary>
/// More buttons on the Controllers page: fast-forward, rewind, the in-game settings, the save-state menu, and saving and loading slot 1, each on
/// one button or on two held together. They come on top of the game's own pairs (Select+L, Select+R, Select+R3; Input page) and are none until the
/// player picks one. The host reads them from config.ini [GamepadMap] (snesrecomp config.c, ParseGamepadArray).
/// Also a handheld's back buttons, on Android only (C and Z; which side each is on differs between handhelds): SDL has no name for them, so the
/// game's Android screen reads them itself (GameActivity.java, src/bof2_touch.c). [Controller] ExtraButtonC and ExtraButtonZ hold one word each:
/// a command, or a Super Nintendo button. Change party and the Field Guide keep their own keys (Action2Pad and Action1Pad: 18 is C, 17 is Z).
/// </summary>
public sealed partial class GameAdapter
{
    private sealed record PadShortcut(string Id, string Label, string Command);

    /// <summary>In a class of its own: GameAdapter.cs builds its action list from it, and field order across partial files is not fixed.</summary>
    private static class PadShortcuts
    {
        internal static readonly PadShortcut[] All =
        {
            new("bof2.pad.turbo", "Fast-forward (hold)", "Turbo"),
            new("bof2.pad.rewind", "Rewind", "Rewind"),
            new("bof2.pad.settings", "In-game settings", "SettingsMenu"),
            new("bof2.pad.states", "Save-state list", "SaveStateMenu"),
            // The host's own quick keys (Shift+F1 and F1): the first name on the line is slot 1.
            new("bof2.pad.save", "Save state (slot 1)", "Save"),
            new("bof2.pad.load", "Load state (slot 1)", "Load"),
        };
        internal static readonly (PhysicalControl Control, string Key)[] Back = { (PhysicalControl.LeftPaddle1, "ExtraButtonC"), (PhysicalControl.RightPaddle1, "ExtraButtonZ") };
    }

    private static IEnumerable<InputActionDefinition> ShortcutActions => PadShortcuts.All
        .Select(s => new InputActionDefinition(s.Id, s.Label, "Shortcuts, besides the Select pairs", Array.Empty<PadBinding>(), AllowChord: true, MaximumBindings: 1));

    private static bool IsRear(PhysicalControl? control) => control is PhysicalControl.LeftPaddle1 or PhysicalControl.RightPaddle1 or PhysicalControl.LeftPaddle2 or PhysicalControl.RightPaddle2;
    private static string? BackKey(PadBinding? binding) => binding is null ? null : PadShortcuts.Back.FirstOrDefault(b => b.Control == binding.Control).Key;
    /// <summary>What config.ini calls an action on a back button: the host's command, or the Super Nintendo button ("snes.a" is A).</summary>
    private static IEnumerable<(string Id, string Word)> BackWords =>
        PadShortcuts.All.Select(s => (s.Id, s.Command)).Concat(SnesRecompGamepadMap.SnesActionIds().Select(id => (id, id["snes.".Length..])));
    /// <summary>Whether this system's game reads back buttons itself. Settable for the tests, which run on a computer.</summary>
    public bool ReadsBackButtons { get; set; } = HostPlatform.Mobile;

    /// <summary>Refuses a button the game would ignore, before anything is written.</summary>
    private void CheckButtons(ControllerProfile profile)
    {
        foreach (var action in Actions)
            foreach (var binding in profile.BindingsFor(action.Id))
            {
                var rear = IsRear(binding.Control) || IsRear(binding.Modifier);
                if (rear && ReadsBackButtons)
                {
                    if (binding.Modifier is not null || BackKey(binding) is null)
                        throw new InvalidOperationException($"{action.Label} cannot use that. A back button works on its own, not held together with another one.");
                }
                else if (action.Id == PartyAction) continue;      // read by the host itself, back buttons of a computer's pad included
                else if (new[] { binding.Control, binding.Modifier ?? binding.Control }.FirstOrDefault(control => !SnesRecompGamepadMap.Supports(control), PhysicalControl.South) is var control && control != PhysicalControl.South)
                    throw new InvalidOperationException($"{action.Label} cannot use {PhysicalControls.PositionName(control)}. " + (rear
                        ? "Back buttons work here for Change party. For anything else, give them another button's job in the controller's own settings."
                        : "Pick a face button, the D-pad, a shoulder button, a trigger, a stick click, Select, Start or Guide."));
            }
    }

    /// <summary>A [GamepadMap] line's first entry, and the rest with its comma.</summary>
    private static (string First, string Others) FirstOf(IniDocument document, string command)
    {
        var line = NativeConfig.StripComment(document.Get("GamepadMap", command) ?? "");
        var comma = line.IndexOf(',');
        return comma < 0 ? (line, "") : (line[..comma].Trim(), line[comma..].Trim(',', ' ').Length == 0 ? "" : line[comma..]);
    }

    private static void ReadShortcuts(IniDocument document, ControllerProfile profile)
    {
        foreach (var shortcut in PadShortcuts.All)
        {
            var mapped = FirstOf(document, shortcut.Command).First;
            profile.Bindings[shortcut.Id] = mapped.Length == 0 || mapped.Equals("None", StringComparison.OrdinalIgnoreCase) ? new() : new() { SnesRecompGamepadMap.ParseBinding(mapped).ToString() };
        }
        foreach (var (rear, key) in PadShortcuts.Back)
            if (NativeConfig.StripComment(document.Get("Controller", key) ?? "") is { Length: > 0 } word
                && BackWords.FirstOrDefault(w => w.Word.Equals(word, StringComparison.OrdinalIgnoreCase)).Id is { } id)
                profile.Bindings[id] = new() { new PadBinding(rear).ToString() };
    }

    /// <summary>Writes the shortcuts and the back buttons. Returns the profile without the back buttons: [GamepadMap] has no name for them.</summary>
    private static ControllerProfile WriteShortcuts(IniDocument document, ControllerProfile profile, bool shoulderAsLb)
    {
        foreach (var (_, key) in PadShortcuts.Back) document.Remove("Controller", key);
        var rest = new Dictionary<string, List<string>>(profile.Bindings, StringComparer.Ordinal);
        foreach (var (id, word) in BackWords)
            if (BackKey(profile.BindingsFor(id).FirstOrDefault()) is { } key) { document.Set("Controller", key, word); rest[id] = new(); }
        var mapped = profile with { Bindings = rest };
        foreach (var shortcut in PadShortcuts.All)
        {
            // Save and Load take a list, one entry a slot; slots 2-4 set by hand stay. No line at all when nothing is left.
            var others = FirstOf(document, shortcut.Command).Others;
            var written = mapped.BindingsFor(shortcut.Id).FirstOrDefault() is { } binding ? SnesRecompGamepadMap.Format(binding, shoulderAsLb) : "";
            if (written.Length + others.Length == 0) document.Remove("GamepadMap", shortcut.Command);
            else document.Set("GamepadMap", shortcut.Command, written + others);
        }
        return mapped;
    }
}
