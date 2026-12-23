using System.Runtime.CompilerServices;
using Companion.Launcher.Windows;

/// <summary>
/// Gives the translation buttons their words ("Turn on", "Get or add it"): the kit calls every tool's button "Open". This
/// looks the finished buttons up by the name the kit gives them ("tool-run:id"); one it does not find keeps the kit's word.
/// </summary>
internal static class ToolWords
{
    private static readonly ConditionalWeakTable<LauncherForm, object> Watched = new();

    /// <summary>For the launcher's window, whenever it opens: new buttons at once, the ones on screen when a choice was saved.</summary>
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

    private static void Apply(Control top, GameAdapter adapter)
    {
        foreach (var button in Below(top).Prepend(top).OfType<Button>().Where(button => button.Name.StartsWith("tool-run:", StringComparison.Ordinal)).ToArray())
            if (adapter.ButtonFor(button.Name["tool-run:".Length..]) is { } words) button.Text = words;
    }

    private static IEnumerable<Control> Below(Control parent)
    {
        foreach (Control child in parent.Controls)
        {
            yield return child;
            foreach (var deeper in Below(child)) yield return deeper;
        }
    }
}
