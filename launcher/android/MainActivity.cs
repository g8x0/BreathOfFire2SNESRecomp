using Android.App;
using Android.Content;
using Android.Content.PM;
using Android.OS;
using Environment = System.Environment;
using Avalonia;
using Avalonia.Android;
using Avalonia.Controls;
using Avalonia.Platform.Storage;
using Companion.Launcher.Android;
using Companion.Launcher.Avalonia;
using Companion.Launcher.Core;

namespace BreathOfFire2.Companion;

/// <summary>The Companion on Android. The game folder is <c>files/game</c> in the app's private storage: the packaged data files
/// are laid out there on the first start of each version, beside the player's config.ini, saves, music, languages and palette packs.</summary>
[Activity(Label = "Breath of Fire II", MainLauncher = true, Exported = true, Theme = "@style/CompanionTheme", LaunchMode = LaunchMode.SingleTop,
    ConfigurationChanges = ConfigChanges.Orientation | ConfigChanges.ScreenSize | ConfigChanges.ScreenLayout | ConfigChanges.SmallestScreenSize | ConfigChanges.UiMode | ConfigChanges.Keyboard | ConfigChanges.KeyboardHidden | ConfigChanges.Density)]
[IntentFilter(new[] { Intent.ActionMain }, Categories = new[] { Intent.CategoryLeanbackLauncher })]
public sealed class MainActivity : AvaloniaMainActivity
{
    private static bool watching;
    private GameLauncher? launches;
    private AndroidControllers? controllers;

    protected override void OnCreate(Android.OS.Bundle? state)
    {
        var files = FilesDir!.AbsolutePath;
        var game = Path.Combine(files, "game");
        InstallGameFiles(game);
        launches = new GameLauncher(this);
        controllers ??= new AndroidControllers(this);
        HostPlatform.PackageGameRunning = GameRunning;
        HostPlatform.PickZip = PickZipAsync;
        HostPlatform.PickPatch = PickPatchAsync;
        TranslationFinder.OpenPage = page => StartActivity(new Intent(Intent.ActionView, Android.Net.Uri.Parse(page.AbsoluteUri)));
        HostPlatform.DescribeDevice = DescribeDevice;
        HostPlatform.ShareReport = Share;
        CompanionApp.AdapterFactory = () => ToolWords.Watch(new GameAdapter(Path.Combine(files, "companion"), game));
        CompanionApp.LaunchServiceFactory = () => launches;
        CompanionApp.ControllerBackendFactory = () => controllers.Backend;
        CompanionApp.SoundOutputFactory = () => new AndroidUiSoundOutput();
        base.OnCreate(state);
        if (watching) return;
        watching = true;
        // An error nobody expected is written down and shown; it does not take the app away. Settings are saved all or nothing.
        Avalonia.Threading.Dispatcher.UIThread.UnhandledException += (_, error) =>
        {
            ProblemReport.Write(game, error.Exception);
            error.Handled = true;
            Android.Widget.Toast.MakeText(this, "Something went wrong. Tools, Problem report has the details.", Android.Widget.ToastLength.Long)?.Show();
        };
        AppDomain.CurrentDomain.UnhandledException += (_, error) => ProblemReport.Write(game, error.ExceptionObject as Exception);
    }

    /// <summary>Copies the packaged data files out when this build has not done it yet. The player's own files have other names.</summary>
    private void InstallGameFiles(string folder)
    {
        var stamp = Path.Combine(folder, ".installed");
        var build = PackageManager!.GetPackageInfo(PackageName!, 0)!.LastUpdateTime.ToString(System.Globalization.CultureInfo.InvariantCulture);
        if (File.Exists(stamp) && File.ReadAllText(stamp) == build) return;
        Directory.CreateDirectory(folder);
        Copy("game", folder);
        File.WriteAllText(stamp, build);

        void Copy(string from, string to)
        {
            foreach (var name in Assets!.List(from) ?? Array.Empty<string>())
            {
                var asset = from + "/" + name;
                // Android's packer leaves out folders whose names begin with _, so package_android.sh puts a u before it.
                var target = Path.Combine(to, name.StartsWith("u_", StringComparison.Ordinal) ? name[1..] : name);
                if (Assets.List(asset) is { Length: > 0 }) { Directory.CreateDirectory(target); Copy(asset, target); continue; }
                using (var input = Assets.Open(asset))
                using (var output = File.Create(target + ".new")) input.CopyTo(output);
                File.Move(target + ".new", target, overwrite: true);
            }
        }
    }

    /// <summary>A picked document has no path here, so the tool gets a copy in the cache and deletes it.</summary>
    private Task<string?> PickZipAsync(object? owner, string title) =>
        PickAsync(owner, title, new FilePickerFileType("ZIP archives") { Patterns = new[] { "*.zip" }, MimeTypes = new[] { "application/zip" } });

    /// <summary>Android has no common type for .7z and .ips files, so every file can be picked and the tool checks it.</summary>
    private Task<string?> PickPatchAsync(object? owner, string title) => PickAsync(owner, title, FilePickerFileTypes.All);

    private async Task<string?> PickAsync(object? owner, string title, FilePickerFileType type)
    {
        if (owner is not TopLevel window) return null;
        var picked = await window.StorageProvider.OpenFilePickerAsync(new FilePickerOpenOptions
        {
            Title = title, FileTypeFilter = new[] { type },
        });
        if (picked.FirstOrDefault() is not { } file) return null;
        using (file)
        {
            // Its own name stays: the Music page says which file the pack came from.
            var folder = Path.Combine(CacheDir!.AbsolutePath, "picked");
            Directory.CreateDirectory(folder);
            var copy = Path.Combine(folder, Path.GetFileNameWithoutExtension(PickedImports.SafeName(file.Name, "music pack")) + (Translations.IsPatchName(file.Name) ? Path.GetExtension(file.Name) : ".zip"));
            try
            {
                await using var input = await file.OpenReadAsync();
                await using var output = File.Create(copy);
                await input.CopyToAsync(output);
            }
            catch { File.Delete(copy); throw; }
            return copy;
        }
    }

    private bool Share(string text)
    {
        var send = new Intent(Intent.ActionSend).SetType("text/plain")!.PutExtra(Intent.ExtraSubject, "Breath of Fire II: problem report")!.PutExtra(Intent.ExtraText, text)!;
        StartActivity(Intent.CreateChooser(send, "Send the problem report"));
        return true;
    }

    private string DescribeDevice()
    {
        var text = new System.Text.StringBuilder($"{Build.Manufacturer} {Build.Model}, Android {Build.VERSION.Release}, page size {Environment.SystemPageSize}");
        if (OperatingSystem.IsAndroidVersionAtLeast(30))
            foreach (var end in ((ActivityManager)GetSystemService(ActivityService)!).GetHistoricalProcessExitReasons(PackageName, 0, 5))
                text.Append($"\n{DateTimeOffset.FromUnixTimeMilliseconds(end.Timestamp).LocalDateTime:g} {(end.ProcessName?.EndsWith(GameLauncher.ProcessSuffix) == true ? "game" : "launcher")} ended: reason {end.Reason}, status {end.Status}, {end.Description}");
        return text.ToString();
    }

    private bool GameRunning() =>
        ((ActivityManager)GetSystemService(ActivityService)!).RunningAppProcesses?.Any(process => process.ProcessName == PackageName + GameLauncher.ProcessSuffix) == true
        && launches?.Playing == true;

    public override bool DispatchKeyEvent(Android.Views.KeyEvent? e) => controllers?.Handle(e) == true || base.DispatchKeyEvent(e);
    public override bool DispatchGenericMotionEvent(Android.Views.MotionEvent? e) => controllers?.Handle(e) == true || base.DispatchGenericMotionEvent(e);
    protected override void OnDestroy() { if (IsFinishing) { controllers?.Dispose(); controllers = null; } base.OnDestroy(); }
    protected override void OnActivityResult(int code, Result result, Intent? data)
    {
        if (launches?.Returned(code) != true) base.OnActivityResult(code, result, data);
    }
}

/// <summary>Starts java/GameActivity.java, which is not a .NET type, with the adapter's command line and the game folder.</summary>
internal sealed class GameLauncher(Activity owner) : IGameLaunchService
{
    public const string ProcessSuffix = ":game";
    private const int RequestCode = 17494;
    private TaskCompletionSource? pending;
    private string folder = "";
    private DateTime started;
    public bool Playing => pending is not null;

    public Task RunAsync(LaunchPlan plan, CancellationToken cancellationToken = default)
    {
        cancellationToken.ThrowIfCancellationRequested();
        if (pending is not null) throw new InvalidOperationException("The game is already running.");
        if (plan.Executable != HostPlatform.PackageRoute) throw new InvalidOperationException("This launch plan is not for the packaged game.");
        var intent = new Intent();
        intent.SetClassName(owner, "org.breathoffire2.companion.GameActivity");
        intent.PutExtra("companion.arguments", plan.Arguments.ToArray());
        intent.PutExtra("companion.sessionDirectory", plan.WorkingDirectory);
        var run = pending = new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
        (folder, started) = (plan.WorkingDirectory, DateTime.UtcNow);
        try { owner.StartActivityForResult(intent, RequestCode); }
        catch { pending = null; throw; }
        return run.Task;
    }

    public bool Returned(int code)
    {
        if (code != RequestCode) return false;
        var run = pending; pending = null;
        // The game is a process of its own, and Android passes no exit code on: its log says whether it ever got going.
        if (ProblemReport.WhyNotStarted(folder, started) is { } why) run?.TrySetException(new IOException(why));
        else run?.TrySetResult();
        return true;
    }
}

[Application]
public sealed class CompanionAndroidApp(nint reference, Android.Runtime.JniHandleOwnership ownership) : AvaloniaAndroidApplication<CompanionApp>(reference, ownership)
{
    protected override AppBuilder CustomizeAppBuilder(AppBuilder builder) => base.CustomizeAppBuilder(builder).WithInterFont();
}
