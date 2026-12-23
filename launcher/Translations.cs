using System.IO.Compression;
using System.Security.Cryptography;
using Companion.Launcher.Languages;

/// <summary>
/// The translations the game knows, mirroring the table in src/bof2_lang.c: a patch counts only when applying it to the
/// player's USA ROM gives the pinned image, tried for a ROM without and with a 512-byte copier header. The game applies
/// the patch itself each time it starts; nothing here writes a ROM.
/// </summary>
public static class Translations
{
    /// <param name="Headered">The release is made for a ROM with a copier header (tried first).</param>
    /// <param name="OwnCode">Brings its own text engine, so some options do not work in it.</param>
    public sealed record Entry(string Code, string Name, string Credit, bool Headered, bool OwnCode, string ImageSha256);

    public const string English = "en", Folder = "languages";

    public static readonly IReadOnlyList<Entry> All = new Entry[]
    {
        new("es", "Español", "Vegetal Translations, v1.2", true, false, "d03323f1f496d62a29c4e9a71b2779ebe92d736df2bdef067d6681424270665e"),
        new("en-ryusui", "English (Ryusui)", "Ryusui and d4s, v1.2b", false, true, "30e2983cc3c53780009793ca69ef7ba03160e2240cfd012895c8794f747c36e5"),
        new("en-definitive", "English (Definitive Edition)", "ThegreatBen, v2.3, with Ryusui and d4s's script", false, true, "405c0dbd1b0f4e1be89995367cef763f79b2891affac8d1f4ba35a7f1a94e377"),
        new("pt-BR", "Português (Brasil)", "Dindo, denim, Taihen, Saty and Venom Snake, v1.01", false, true, "257624e3263acbebd9ac9980b26bebc77fd7aa2e6f7809bdac01aff3ab436167"),
        new("de", "Deutsch", "Team BOF2, v1.0", true, true, "60c4565e3369b9eb5ebc1ed1066c6bfae3c73660fa04122ba518c91fab2d45c2"),
    };

    public static Entry? Find(string code) => All.FirstOrDefault(entry => entry.Code == code);
    public static string NameOf(string code) => Find(code)?.Name ?? "English";

    private const int CopierHeader = 0x200, LargestImage = 16 * 1024 * 1024;

    /// <summary>Which translation <paramref name="patch"/> makes from <paramref name="rom"/> (USA data without a copier header), or null.</summary>
    public static Entry? Identify(byte[] rom, byte[] patch)
    {
        foreach (var header in new[] { false, true })
        {
            byte[] image;
            try { image = Apply(header ? new byte[CopierHeader].Concat(rom).ToArray() : rom, patch); }
            catch (InvalidDataException) { continue; }   // a BPS names the size of its source, so one of the two never fits
            if (header) image = image.Length < CopierHeader ? Array.Empty<byte>() : image[CopierHeader..];
            var digest = Convert.ToHexString(SHA256.HashData(image));
            if (All.FirstOrDefault(entry => digest.Equals(entry.ImageSha256, StringComparison.OrdinalIgnoreCase)) is { } found) return found;
        }
        return null;
    }

    public static byte[] Apply(byte[] source, byte[] patch)
    {
        try
        {
            if (patch.AsSpan().StartsWith("PATCH"u8)) return ApplyIps(source, patch);
            if (patch.AsSpan().StartsWith("BPS1"u8)) return ApplyBps(source, patch);
        }
        catch (Exception error) when (error is IndexOutOfRangeException or ArgumentException or OverflowException) { throw new InvalidDataException("The patch is damaged.", error); }
        throw new InvalidDataException("This is not an IPS or BPS patch.");
    }

    private static byte[] ApplyIps(byte[] source, byte[] patch)
    {
        var output = new byte[LargestImage];
        source.CopyTo(output, 0);
        var length = source.Length;
        int Number(int at, int bytes) { var value = 0; for (var i = 0; i < bytes; i++) value = value << 8 | patch[at + i]; return value; }
        for (var at = 5; ; )
        {
            var offset = Number(at, 3);
            at += 3;
            if (offset == 0x454F46)   // "EOF", then perhaps the final size
            {
                if (at + 3 <= patch.Length) length = Math.Min(length, Number(at, 3));
                return output[..length];
            }
            var count = Number(at, 2);
            at += 2;
            if (count > 0) { patch.AsSpan(at, count).CopyTo(output.AsSpan(offset, count)); at += count; }
            else { count = Number(at, 2); output.AsSpan(offset, count).Fill(patch[at + 2]); at += 3; }
            length = Math.Max(length, offset + count);
        }
    }

    private static byte[] ApplyBps(byte[] source, byte[] patch)
    {
        var at = 4;
        int Number()
        {
            long value = 0, shift = 1;
            while (true)
            {
                var part = patch[at++];
                value += (part & 0x7F) * shift;
                if ((part & 0x80) != 0) return checked((int)value);
                shift <<= 7;
                value += shift;
                if (shift > 1L << 35) throw new InvalidDataException("The patch is damaged.");
            }
        }
        if (Number() != source.Length) throw new InvalidDataException("The patch is for a file of another size.");
        var size = Number();
        if (size is <= 0 or > LargestImage) throw new InvalidDataException("The patch is damaged.");
        var notes = Number();   // on its own line: Number moves "at"
        at += notes;
        var output = new byte[size];
        int done = 0, from = 0, back = 0, end = patch.Length - 12;   // three checksums; the caller checks the result's SHA-256
        while (at < end)
        {
            var action = Number();
            var count = (action >> 2) + 1;
            switch (action & 3)
            {
                case 0: source.AsSpan(done, count).CopyTo(output.AsSpan(done, count)); done += count; break;
                case 1: patch.AsSpan(at, count).CopyTo(output.AsSpan(done, count)); at += count; done += count; break;
                default:
                    var move = Number();
                    move = (move & 1) != 0 ? -(move >> 1) : move >> 1;
                    if ((action & 3) == 2) { from += move; source.AsSpan(from, count).CopyTo(output.AsSpan(done, count)); from += count; done += count; }
                    else { back += move; while (count-- > 0) output[done++] = output[back++]; }   // may read what it just wrote
                    break;
            }
        }
        return output;
    }

    /// <summary>By what is in it: a browser or the phone's file picker may have given the file another name.</summary>
    public static bool IsSevenZip(string path)
    {
        using var file = File.OpenRead(path);
        var start = new byte[6];
        return file.ReadAtLeast(start, 6, throwOnEndOfStream: false) == 6 && SevenZip.Is(start) && file.Length <= LanguagePatches.MaximumBytes;
    }

    public static bool IsPatchName(string name) => Path.GetExtension(name).ToLowerInvariant() is ".ips" or ".bps";

    private static readonly object Gate = new();
    private static readonly Dictionary<string, Entry?> Known = new(StringComparer.OrdinalIgnoreCase);   // by path, size and time: checking a patch takes a moment

    /// <summary>The translations whose patch is in <paramref name="folder"/>, by code, with the file that provides each.</summary>
    public static IReadOnlyDictionary<string, string> Installed(string folder, string? romPath)
    {
        var found = new Dictionary<string, string>(StringComparer.Ordinal);
        if (!Directory.Exists(folder) || romPath is null || RomCheck.Check(romPath).Kind != RomCheck.Kind.Usa) return found;
        byte[]? rom = null;
        foreach (var file in new DirectoryInfo(folder).EnumerateFiles().Where(file => IsPatchName(file.Name)).OrderBy(file => file.Name, StringComparer.OrdinalIgnoreCase))
        {
            try
            {
                if (file.Length > LanguagePatches.MaximumBytes) continue;
                var key = $"{file.FullName}|{file.Length}|{file.LastWriteTimeUtc.Ticks}";
                Entry? entry;
                bool known;
                lock (Gate) known = Known.TryGetValue(key, out entry);
                if (!known)
                {
                    entry = Identify(rom ??= RomCheck.ReadData(romPath), File.ReadAllBytes(file.FullName));
                    lock (Gate) Known[key] = entry;
                }
                if (entry is not null) found.TryAdd(entry.Code, file.Name);
            }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
        }
        return found;
    }

    /// <summary>The patches in a downloaded .zip that the game knows. Throws InvalidDataException with a plain reason when there is none.</summary>
    public static IReadOnlyList<(string Name, byte[] Patch, Entry Entry)> ReadZip(string zipPath, string romPath)
    {
        var found = new List<(string, byte[], Entry)>();
        var rom = RomCheck.ReadData(romPath);
        if (IsSevenZip(zipPath))
        {
            foreach (var (name, patch) in SevenZip.Read(File.ReadAllBytes(zipPath)).Where(item => IsPatchName(item.Name) && item.Data.Length > 0).Take(16))
                if (Identify(rom, patch) is { } entry) found.Add((Path.GetFileName(name), patch, entry));
        }
        else
        using (var zip = ZipFile.OpenRead(zipPath))
            foreach (var item in zip.Entries.Where(item => IsPatchName(item.Name) && item.Length is > 0 and <= LanguagePatches.MaximumBytes).Take(16))
            {
                using var stream = item.Open();
                using var copy = new MemoryStream();
                stream.CopyTo(copy);
                if (Identify(rom, copy.ToArray()) is { } entry) found.Add((Path.GetFileName(item.Name), copy.ToArray(), entry));
            }
        return found.Count > 0 ? found : throw new InvalidDataException("This zip holds no translation patch the game knows. " + Accepted);
    }

    public const string Accepted = "It takes exactly the versions listed on the Language page; patches for the Japanese ROM or other versions do not work.";
}
