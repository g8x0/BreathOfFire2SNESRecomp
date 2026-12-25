using System.IO.Compression;
#if WINDOWS
using System.Windows.Forms;
#endif
using Companion.Launcher.Core;
using Companion.Launcher.Music;

/// <summary>The songs, as src/bof2_jukebox.c and docs/MUSIC.md give them: track N is the game's song $10 + N. The jukebox
/// asks for them by song number.</summary>
public static class MusicTracks
{
    public static readonly IReadOnlyList<MusicTrack> All = new MusicTrack[]
    {
        new(1, "Capcom Logo Jingle", "The Capcom logo at power-on"),
        new(2, "A Voice Calling from the Darkness", "The prologue"),
        new(3, "My Home Sweet Home", "Towns, houses and shops"),
        new(4, "There's Something Here", "Caves and dungeons"),
        new(5, "White Wings", "Story scenes"),
        new(6, "The Destined Child", "The title screen, and story scenes"),
        new(7, "I'll Do It!", "Battles"),
        new(8, "Critical Moment", "Battles in late places"),
        new(9, "Creeping Shadow", "Story scenes"),
        new(10, "Memories", "The search for Yua, and story scenes"),
        new(11, "Kingdom", "The castle with the long halls, and a story scene"),
        new(12, "Breath of Fire", "The world map in the middle of the story, and story scenes"),
        new(13, "Fly Pudding", "The frogs' castle by the water"),
        new(14, "Please, God", "Churches"),
        new(15, "Our Journey", "The world map late in the story, and a story scene"),
        new(16, "Wanderer", "The old tower with the water running down it"),
        new(17, "Let Me Sleep So I May Dream", "The village of stone pillars"),
        new(18, "Don't Even Think About Dying", "Story scenes"),
        new(19, "Daybreak", "One room of a dungeon, and story scenes"),
        new(20, "Grab the Tail", "Green caves"),
        new(21, "Fishing Max", "Not found yet; the title suggests fishing"),
        new(22, "Hide-and-Seek", "Some boss battles, and a story scene"),
        new(23, "Century of the Patriarch", "A village's houses and shops"),
        new(24, "Clumsy Dance", "The town of waterfalls"),
        new(25, "Sandy Slumber", "The maze with the watching crowd"),
        new(26, "Treasures Won", "After a won battle"),
        new(27, "Left Unspoken", "Story scenes"),
        new(28, "Gimme a Chance", "A lost battle"),
        new(29, "God of Decadence", "The great church's dungeon, and a story scene"),
        new(30, "A Whale La-La-La", "Asked for by the field program; the title suggests the whale"),
        new(31, "Coliseum", "The arena"),
        new(32, "Crooked Ladder", "The dark fortress high up, and a story scene"),
        new(33, "Nightmare", "The last dungeon's living caves"),
        new(34, "We're Rangers!", "The world map early in the story"),
        new(35, "Cross Counter", "Boss battles"),
        new(36, "Lethal Dose", "A boss battle"),
        new(37, "Dying Corpse", "Three boss battles"),
        new(38, "Pincer Attack", "A story scene"),
        new(39, "No Way Out", "A story scene"),
        new(40, "No One Knows", "A story scene"),
        new(41, "The World is Trembling", "Not found yet"),
        new(42, "Approach", "Story scenes"),
        new(43, "Cold and Dark", "The cellar behind the ladder, and a story scene"),
        new(44, "Clean Hit", "Great boss battles"),
        new(45, "What it Takes to be a Hero", "A boss battle, and story scenes"),
        new(46, "Last Impact", "The world map in one part of the story"),
        new(47, "The Closing of the Dragon's Eye", "Not found yet"),
    };

    public static readonly IReadOnlyList<MusicTrack> Jukebox = All.Select(track => track with { Number = track.Number + 16 }).ToArray();

    /// <summary>Packs found on the web, in their authors' numbering, which is this game's. The launcher only opens the page.</summary>
    public static readonly IReadOnlyList<KnownMusicPack> Packs = new KnownMusicPack[]
    {
        new("nolan", "Breath of Fire 2 orchestral music", "Nolan", new("https://archive.org/details/breath-of-fire-2-nolan-music"), 726_976_654,
            Notes: "Orchestral. All 47 tracks in one ZIP: download that ZIP, then press Import ZIP."),
        new("jud6ment", "Orchestral PCM pack", "JUD6MENT, music by Nolan", new("https://www.zeldix.net/t2895-breath-of-fire-2"),
            Notes: "The forum page of the same music, with its maker's notes."),
        new("remastered", "Remastered songs", "Craig, looped with JUD6MENT", new("https://www.zeldix.net/t2423-breath-of-fire-ii"),
            Notes: "An older forum page. Its links may have moved."),
    };

    // ---- packs whose files carry song names instead of track numbers

    private static string Letters(string text) => new(text.Normalize(System.Text.NormalizationForm.FormD).Where(char.IsAsciiLetter).Select(char.ToLowerInvariant).ToArray());

    /// <summary>The track whose title is in the file's name. The longest title wins; null when none is there. "Breath of Fire" (12) is also the
    /// game's name, which many packs put first: it counts only when no other title is there.</summary>
    public static int? ByTitle(string fileName)
    {
        var name = Letters(Path.GetFileNameWithoutExtension(fileName));
        return All.Where(track => name.Contains(Letters(track.Title), StringComparison.Ordinal)).MaxBy(track => track.Number == 12 ? 0 : Letters(track.Title).Length)?.Number;
    }

    public static LauncherTool ByTitleTool(GameAdapter adapter) => new("music.by-title", "Music pack with song names",
        "For a pack whose files have song names and no track numbers. Choose its ZIP" + (HostPlatform.Mobile ? "" : ", or any track in its folder") + ". Packs with track numbers go on the Music page.",
        async context =>
        {
            string? source;
#if WINDOWS
            using (var dialog = new OpenFileDialog { Title = "Choose the ZIP, or any .pcm file in the pack's folder", Filter = "Music packs (*.zip;*.pcm)|*.zip;*.pcm" })
                source = dialog.ShowDialog(context.Owner as IWin32Window) == DialogResult.OK ? dialog.FileName : null;
#else
            source = HostPlatform.PickZip is { } pick ? await pick(context.Owner, "Choose the music pack's ZIP file") : null;
#endif
            if (source is null) return LauncherToolResult.Success("Nothing was changed.");
            try
            {
                var status = await Task.Run(() => ImportByTitleAsync(adapter, context.Profile, source, context.Progress, context.CancellationToken));
                return LauncherToolResult.Success(status.Summary(All.Count) + " The Music page lists them.");
            }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException or InvalidDataException) { return LauncherToolResult.Failure(error.Message + " The previous music was kept."); }
            finally { if (HostPlatform.Mobile) File.Delete(source); }   // the picker's private copy
        });

    /// <summary>Copies the tracks it can name into a temporary folder under their numbers and imports that.</summary>
    public static async Task<MusicPackStatus> ImportByTitleAsync(IMusicPackGame game, ProfileDescriptor profile, string source, IProgress<OperationProgress>? progress, CancellationToken cancel)
    {
        var parent = Path.GetDirectoryName(Path.GetFullPath(game.MusicDirectory(profile)))!;
        var pack = Path.GetFileNameWithoutExtension(source);
        var work = Path.Combine(parent, ".music-names-" + Guid.NewGuid().ToString("N")[..8]);
        var folder = Path.Combine(work, source.EndsWith(".zip", StringComparison.OrdinalIgnoreCase) ? pack : Path.GetFileName(Path.GetDirectoryName(Path.GetFullPath(source))!));
        Directory.CreateDirectory(folder);
        try
        {
            var copied = 0;
            void Take(string name, Action<string> copy)
            {
                cancel.ThrowIfCancellationRequested();
                if (!name.EndsWith(".pcm", StringComparison.OrdinalIgnoreCase) || ByTitle(name) is not { } number) return;
                var target = Path.Combine(folder, $"track-{number}.pcm");
                if (File.Exists(target)) return;
                progress?.Report(new OperationProgress($"Reading {name}", 0));
                copy(target);
                copied++;
            }
            if (source.EndsWith(".zip", StringComparison.OrdinalIgnoreCase))
            {
                using var zip = ZipFile.OpenRead(source);
                foreach (var entry in zip.Entries.Where(e => e.Name.Length > 0 && e.Length <= MusicPackImporter.MaximumTrackBytes)) Take(entry.Name, target => entry.ExtractToFile(target));
            }
            else
                foreach (var file in Directory.EnumerateFiles(Path.GetDirectoryName(Path.GetFullPath(source))!)) Take(Path.GetFileName(file), target => File.Copy(file, target));
            if (copied == 0) throw new InvalidDataException("None of the file names has the name of a song. The Music page lists the names.");
            return await MusicPackImporter.ImportAsync(game, profile, folder, progress, cancel);
        }
        finally { try { Directory.Delete(work, true); } catch (Exception error) when (error is IOException or UnauthorizedAccessException) { } }
    }
}
