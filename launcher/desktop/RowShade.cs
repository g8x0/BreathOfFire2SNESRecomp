using Avalonia;
using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.LogicalTree;
using Avalonia.Media;
using Avalonia.Threading;
using Companion.Launcher.Avalonia;
using Button = Avalonia.Controls.Button;   // Android has one too

/// <summary>The same as windows/RowShade.cs for the window on Linux and Android: rows Conflicts names are greyed out and say
/// why, and the translation buttons get their words. The kit switches a row's own control on and off while it saves, so
/// this switches the card around it.</summary>
internal static class RowShade
{
    private static readonly IBrush Reason = new SolidColorBrush(Color.FromRgb(0xE0, 0xB1, 0x5A));
    private static GameAdapter? adapter;
    private static WeakReference<Control>? last;
    private static bool watching;
    private static int queued;

    public static GameAdapter Watch(GameAdapter watched)
    {
        adapter = watched;
        watched.NowChanged += () =>
        {
            if (Interlocked.Exchange(ref queued, 1) == 0) Dispatcher.UIThread.Post(() => { queued = 0; Refresh(); });
        };
        if (watching) return watched;
        watching = true;
        Control.LoadedEvent.AddClassHandler<Control>((control, _) => Apply(control));
        return watched;
    }

    private static void Refresh()
    {
        if (last is null || !last.TryGetTarget(out var seen) || seen.FindLogicalAncestorOfType<CompanionView>() is not { } view) return;
        foreach (var control in view.GetLogicalDescendants().OfType<Control>().ToArray()) Apply(control);
    }

    private static void Apply(Control control)
    {
        if (adapter is null || control.Name is not { } name) return;
        if (name.StartsWith("option:", StringComparison.Ordinal)) { last = new(control); Shade(control, name["option:".Length..]); }
        else if (control is Button button && name.StartsWith("tool-run:", StringComparison.Ordinal)) { last = new(control); if (adapter.ButtonFor(name["tool-run:".Length..]) is { } words) button.Content = words; }
    }

    private static void Shade(Control input, string id)
    {
        if (input.GetLogicalAncestors().OfType<Border>().FirstOrDefault(border => border.Child is StackPanel) is not { Child: StackPanel card }) return;
        var why = Conflicts.Reason(id, adapter!.Now);
        var note = card.Children.OfType<TextBlock>().FirstOrDefault(block => block.Name == "option-off:" + id);
        if (why is null && note is null) return;
        if (note is null) card.Children.Add(note = new TextBlock { Name = "option-off:" + id, FontSize = 13, Foreground = Reason, TextWrapping = TextWrapping.Wrap });
        note.Text = why ?? "";
        note.IsVisible = why is not null;
        card.IsEnabled = why is null;
        foreach (var child in card.Children) if (child != note) child.Opacity = why is null ? 1 : .45;
    }
}
