using Companion.Launcher.Core;

/// <summary>The voices installed on this computer, plus Default: the SAPI "Desktop" voices and the OneCore voices
/// added in Windows Settings > Time &amp; language > Speech. The game lists the same two registry keys
/// (src/bof2_tts.c). The value is the token's name (the last part of its registry path); a name in both keys is listed once.</summary>
public static class Voices
{
    public static readonly string[] Keys =
    {
        @"SOFTWARE\Microsoft\Speech\Voices\Tokens",
        @"SOFTWARE\Microsoft\Speech_OneCore\Voices\Tokens",
    };

    public static ChoiceItem[] Choices()
    {
        var list = new List<ChoiceItem> { new("", "Default") };
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
#if WINDOWS
        foreach (var path in Keys)
        {
            try
            {
                using var key = Microsoft.Win32.Registry.LocalMachine.OpenSubKey(path);
                foreach (var name in key?.GetSubKeyNames() ?? Array.Empty<string>())
                {
                    if (!seen.Add(name)) continue;
                    using var token = key!.OpenSubKey(name);
                    using var attrs = token?.OpenSubKey("Attributes");
                    list.Add(new(name, Label(name, token?.GetValue("") as string, attrs?.GetValue("Name") as string)));
                }
            }
            catch (Exception) { /* no registry access: this key's voices are left out */ }
        }
#endif
        return list.ToArray();
    }

    /// <summary>"Microsoft Maria - Portuguese (Brazil)" (the token's description) and "Microsoft Maria" (its Name
    /// attribute) -> "Microsoft Maria (Portuguese, Brazil)".</summary>
    public static string Label(string tokenName, string? description, string? attributeName)
    {
        var desc = description ?? "";
        var cut = desc.IndexOf(" - ", StringComparison.Ordinal);
        var name = !string.IsNullOrWhiteSpace(attributeName) ? attributeName : cut > 0 ? desc[..cut] : desc.Length > 0 ? desc : tokenName;
        if (cut < 0) return name;
        var language = desc[(cut + 3)..].Replace(" (", ", ").Replace("(", "").Replace(")", "").Trim();
        return language.Length > 0 ? $"{name} ({language})" : name;
    }
}
