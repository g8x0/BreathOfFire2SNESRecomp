using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.LogicalTree;
using Avalonia.Threading;
using Companion.Launcher.Avalonia;
using Button = Avalonia.Controls.Button;   // Android has one too

/// <summary>The same as windows/ToolWords.cs for the window on Linux and Android: the translation buttons get their words.</summary>
internal static class ToolWords
{
    private static GameAdapter? adapter;
    private static WeakReference<Button>? last;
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
        Control.LoadedEvent.AddClassHandler<Button>((button, _) => Apply(button));
        return watched;
    }

    private static void Refresh()
    {
        if (last is null || !last.TryGetTarget(out var seen) || seen.FindLogicalAncestorOfType<CompanionView>() is not { } view) return;
        foreach (var button in view.GetLogicalDescendants().OfType<Button>().ToArray()) Apply(button);
    }

    private static void Apply(Button button)
    {
        if (adapter is null || button.Name is not { } name || !name.StartsWith("tool-run:", StringComparison.Ordinal)) return;
        last = new(button);
        if (adapter.ButtonFor(name["tool-run:".Length..]) is { } words) button.Content = words;
    }
}
