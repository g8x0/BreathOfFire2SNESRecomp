using System.Runtime.CompilerServices;
using Companion.Launcher.Windows;

/// <summary>
/// Greys out the rows Conflicts names, says why under each, and gives the translation buttons their words. The kit has no
/// such state for a row, so this looks the finished rows up by the names the kit gives them ("option:id", "option-conflict:id",
/// "tool-run:id"). A row whose name it does not find simply stays as it is.
/// </summary>
internal static class RowShade
{
    private static readonly ConditionalWeakTable<Control, object> Colours = new();   // a label's own colour, to put back
    private static readonly ConditionalWeakTable<LauncherForm, object> Watched = new();
    private static readonly Color Reason = Color.FromArgb(0xE0, 0xB1, 0x5A);

    /// <summary>For the launcher's window, whenever it opens: new rows at once, the ones on screen when a choice was saved.</summary>
    public static void Watch(GameAdapter adapter)
    {
        object? shown = null;
        Application.Idle += (_, _) =>
        {
            foreach (var form in Application.OpenForms.OfType<LauncherForm>().ToArray()) Attach(form, adapter);
            if (ReferenceEquals(shown, adapter.Now)) return;
            shown = adapter.Now;
            foreach (var form in Application.OpenForms.OfType<LauncherForm>().ToArray()) Apply(form, adapter);
        };
    }

    public static void Attach(LauncherForm form, GameAdapter adapter)
    {
        if (Watched.TryGetValue(form, out _)) return;
        Watched.Add(form, form);
        foreach (var list in Below(form).OfType<FlowLayoutPanel>().ToArray()) list.ControlAdded += (_, added) => { if (added.Control is { } row) Apply(row, adapter); };
        Apply(form, adapter);
    }

    public static void Apply(Control top, GameAdapter adapter)
    {
        foreach (var control in Below(top).Prepend(top).ToArray())
        {
            if (control.Name.StartsWith("option:", StringComparison.Ordinal)) Shade(control, Conflicts.Reason(control.Name["option:".Length..], adapter.Now));
            else if (control is Button && control.Name.StartsWith("tool-run:", StringComparison.Ordinal) && adapter.ButtonFor(control.Name["tool-run:".Length..]) is { } words) control.Text = words;
        }
    }

    private static void Shade(Control input, string? why)
    {
        var row = input.Parent;
        while (row is not null and not TableLayoutPanel) { input = row; row = row.Parent; }   // a path's box and button sit in a panel of their own
        if (row is null || row.Controls.OfType<FlowLayoutPanel>().FirstOrDefault() is not { } words) return;
        if (words.Controls.OfType<Label>().FirstOrDefault(label => label.Name.StartsWith("option-conflict:", StringComparison.Ordinal)) is not { } note) return;
        var off = why is not null;
        if (!off && input.Enabled) return;
        input.Enabled = !off;
        foreach (var label in row.Controls.OfType<Label>().Concat(words.Controls.OfType<Label>()).Where(label => label != note))
        {
            if (!Colours.TryGetValue(label, out var own)) Colours.Add(label, own = label.ForeColor);
            label.ForeColor = off ? Mix((Color)own, row.BackColor) : (Color)own;
        }
        note.ForeColor = Reason;
        note.Text = why ?? "";
        note.Visible = off;
    }

    private static Color Mix(Color a, Color b) => Color.FromArgb((a.R + b.R) / 2, (a.G + b.G) / 2, (a.B + b.B) / 2);

    private static IEnumerable<Control> Below(Control parent)
    {
        foreach (Control child in parent.Controls)
        {
            yield return child;
            foreach (var deeper in Below(child)) yield return deeper;
        }
    }
}
