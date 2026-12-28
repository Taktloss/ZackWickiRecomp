using System.Diagnostics;
using System.Text;
using System.Text.Json;

namespace Einrichtung;

/// <summary>Was beim Spieler noch zu bauen ist. Schreibt tools/paket/plan.py. {P} ist der Paketordner, {S} das Systemabbild.</summary>
public sealed record Plan(string Fassung, string[] Vorkopf, string[] Teile, string[] Daten, string[] Binden);

/// <summary>
/// Baut Zack & Wiki aus der eigenen Disc: lesen, uebersetzen, kompilieren, binden. Braucht nur das Paket, nichts vom System.
/// Meldungen auf der Standardausgabe: "PROZENT|Text", bei einem Fehler "FEHLER|Text".
/// </summary>
public static class Programm
{
    private const string Hilfe =
        "einrichtung --paket ORDNER --ziel ORDNER [--disc DATEI] [--kerne N] [--trotzdem] [--pruefen]\n" +
        "  --begleitet: samt Compilern aufhören, sobald die Eingabe endet (für das Startfenster)\n" +
        "  --sprache de|en|fr|it|es\n" +
        "  --nur-disc: nach dem Lesen der Disc aufhören (für Tests)\n" +
        "  --pruefen: 0, wenn das Spiel fertig und aktuell ist, sonst 3 (Disc nötig) oder 4 (nur neu bauen)";

    private static readonly string Exe = OperatingSystem.IsWindows() ? ".exe" : "";
    private static StreamWriter? _log;

    public static int Main(string[] arguments)
    {
        if (arguments is ["--uebersetzer", ..])
        {
            var result = System.Reflection.Assembly.Load("Translator.Cli").EntryPoint!.Invoke(null, [arguments[1..]]);
            return result is int code ? code : Environment.ExitCode;
        }
        Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
        Console.OutputEncoding = new UTF8Encoding(false);
        string? paket = null, ziel = null, disc = null;
        var kerne = 0;
        bool anyway = false, check = false, onlyDisc = false;
        try
        {
            for (var i = 0; i < arguments.Length; i++)
            {
                string Next() => ++i < arguments.Length ? arguments[i] : throw new Meldung($"{arguments[i - 1]} braucht einen Wert.");
                switch (arguments[i])
                {
                    case "--paket": paket = Path.GetFullPath(Next()); break;
                    case "--ziel": ziel = Path.GetFullPath(Next()); break;
                    case "--disc": disc = Next(); break;
                    case "--kerne": if (!int.TryParse(Next(), out kerne) || kerne < 1) throw new Meldung("--kerne: Zahl ab 1"); break;
                    case "--trotzdem": anyway = true; break;
                    case "--sprache": Texte.Load(Next()); break;
                    case "--begleitet": StopWithInput(); break;
                    case "--nur-disc": onlyDisc = true; break;
                    case "--pruefen": check = true; break;
                    default: Console.WriteLine(Hilfe); return 2;
                }
            }
            if (paket is null || ziel is null) { Console.WriteLine(Hilfe); return 2; }
            var plan = JsonSerializer.Deserialize<Plan>(File.ReadAllText(Path.Combine(paket, "plan.json")))!;
            var stamp = Path.Combine(ziel, "spiel", "fassung.txt");
            var done = File.Exists(stamp) && File.ReadAllText(stamp) == plan.Fassung && File.Exists(Path.Combine(ziel, "spiel", "WiiCompiled" + Exe));
            var haveDisc = File.Exists(Path.Combine(ziel, "work", "disc", "sys", "main.dol"));
            if (check) return !haveDisc ? 3 : done ? 0 : 4;
            Directory.CreateDirectory(ziel);
            using var single = Lock(ziel);
            using (_log = new StreamWriter(Path.Combine(ziel, "einrichtung.log"), false) { AutoFlush = true })
                try { Install(plan, paket, ziel, disc, haveDisc, kerne, anyway, onlyDisc, stamp); }
                catch (Exception error) 
                {
                    try { lock (_log) _log.WriteLine(error is Meldung ? error.Message : error.ToString()); } catch (IOException) { /* Platte voll: die eigentliche Meldung zaehlt */ }
                    throw;
                }
            return 0;
        }
        catch (Exception error) when (error is Meldung or IOException or UnauthorizedAccessException)
        {
            Console.WriteLine((error is Abweichung ? "ABWEICHUNG|" : "FEHLER|") + (error is Meldung ? error.Message
                : Texte.T("Eine Datei lässt sich nicht lesen oder schreiben. Bitte Rechte und freien Platz prüfen. Meldung des Systems: {0}", error.Message)).ReplaceLineEndings(" "));
            return 1;
        }
    }

    private static readonly HashSet<Process> Running = [];
    private static bool _stopping;

    private static void StopWithInput() => new Thread(() =>
    {
        using (var input = Console.OpenStandardInput()) while (input.ReadByte() >= 0) { }
        lock (Running)
        {
            _stopping = true;
            foreach (var process in Running)
                try { process.Kill(true); process.WaitForExit(2000); } catch (Exception) { /* gerade fertig geworden */ }
        }
        Environment.Exit(5);
    }) { IsBackground = true }.Start();

    private static FileStream Lock(string ziel)
    {
        try { return new FileStream(Path.Combine(ziel, "einrichtung.sperre"), FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None, 1, FileOptions.DeleteOnClose); }
        catch (IOException) { throw new Meldung("Die Einrichtung läuft schon."); }
    }

    private static void Say(int percent, string text, params object[] values)
    {
        text = Texte.T(text, values);
        Console.WriteLine($"{percent}|{text}");
        lock (_log!) _log.WriteLine($"=== {percent} % {text}");
    }

    private static void Install(Plan plan, string paket, string ziel, string? disc, bool haveDisc, int kerne, bool anyway, bool onlyDisc, string stamp)
    {
        string At(params string[] parts) => Path.Combine([ziel, .. parts]);
        var drive = new DriveInfo(Path.GetPathRoot(ziel)!);
        try { drive = new DriveInfo(ziel); } catch (ArgumentException) { }
        var needed = haveDisc && disc is null ? 2L : 6L; // ohne neue Disc nur uebersetzter Code und Teile, zusammen unter 1 GB
        if (drive.AvailableFreeSpace < needed << 30) throw new Meldung("Zu wenig Platz in {0}: nötig sind {1} GB.", ziel, needed);

        if (disc is not null || !haveDisc)
        {
            if (disc is null) throw new Meldung("Es fehlt die Disc.");
            Say(1, "Disc lesen und prüfen");
            Disc.Read(disc, At("work", "disc"), Path.Combine(paket, "werkzeug", "nodtool" + Exe), Path.Combine(paket, "quellen", "projects", "rtzp08", "dateien.sha1"), anyway, ziel);
        }

        if (onlyDisc) return;

        Say(8, "Spielcode umwandeln");
        if (File.Exists(stamp)) File.Delete(stamp);
        // Der Uebersetzer liest auch die Quellen der Laufzeit und schreibt neben die Projektdatei, deshalb eine Kopie.
        foreach (var name in new[] { "engine", "projects", Path.Combine("work", "rtzp08") })
            if (Directory.Exists(At(name))) Directory.Delete(At(name), true);
        foreach (var file in Directory.EnumerateFiles(Path.Combine(paket, "quellen"), "*", SearchOption.AllDirectories))
        {
            var copy = At(Path.GetRelativePath(Path.Combine(paket, "quellen"), file));
            Directory.CreateDirectory(Path.GetDirectoryName(copy)!);
            File.WriteAllBytes(copy, File.ReadAllBytes(file)); // ohne den Schreibschutz des Pakets
        }
        var translator = Environment.ProcessPath!;
        const string generated = "work/rtzp08/generated";
        Step(translator, ["--uebersetzer", "translate-recursive", "0x8000403C", "--project", "projects/rtzp08/recomp.yml", "--output-metadata", generated + "/base_translation_output.json",
            "--emit-build-shards", generated + "/build_shards", "--native-source-dir", "engine/wiicompiled/runtime/src", "--production-source-bundle", "work/rtzp08/generated/base_translation_sources.bin", "--no-function-files"], ziel, "Das Umwandeln des Spielcodes ist fehlgeschlagen.");
        Step(translator, ["--uebersetzer", "generate-data-init", "--project", "projects/rtzp08/recomp.yml"], ziel, "Das Umwandeln der Spieldaten ist fehlgeschlagen.");

        Say(15, "Spiel bauen");
        var objects = At("work", "teile");
        if (Directory.Exists(objects)) Directory.Delete(objects, true);
        Directory.CreateDirectory(objects);
        string Fill(string text) => text.Replace("{P}", paket.Replace('\\', '/')).Replace("{S}", paket.Replace('\\', '/') + "/system");
        var clang = Path.Combine(paket, "llvm", "bin", "clang++" + Exe);
        Step(clang, [.. plan.Vorkopf.Select(Fill), "-o", "work/teile/vorkopf.pch"], ziel, "Der Compiler ließ sich nicht starten.");
        var jobs = new List<(string Source, string[] Flags, string Output)>();
        foreach (var group in new[] { "base_common", "base_registration", "base_dispatch" })
            foreach (var file in Directory.EnumerateFiles(At("work", "rtzp08", "generated", "build_shards", group), "*.cpp").Order(StringComparer.Ordinal))
                jobs.Add((file, plan.Teile, group + "_" + Path.GetFileNameWithoutExtension(file) + ".o"));
        foreach (var name in new[] { "data_sections_init.cpp", "guest_symbol_table.cpp", "data_sections_init_blobs.S" })
            jobs.Add((At("work", "rtzp08", "generated", name), plan.Daten, name + ".o"));

        // Etwa 1,2 GB je Lauf, 1,5 GB bleiben frei
        var memory = GC.GetGCMemoryInfo();
        var free = FreeMemory() ?? memory.TotalAvailableMemoryBytes - memory.MemoryLoadBytes;
        if (kerne == 0) kerne = Math.Max(1, Environment.ProcessorCount > 4 ? Environment.ProcessorCount - 1 : Environment.ProcessorCount);
        kerne = Math.Clamp((int)((free / 1e9 - 1.5) / 1.2), 1, kerne);
        _log!.WriteLine($"{jobs.Count} Teile, {kerne} gleichzeitig, {free / 1e9:F1} GB frei");
        var finished = 0;
        try
        {
            Parallel.ForEach(jobs.OrderByDescending(job => new FileInfo(job.Source).Length), new ParallelOptions { MaxDegreeOfParallelism = kerne }, job =>
            {
                var source = Path.GetRelativePath(ziel, job.Source).Replace('\\', '/');
                var language = job.Source.EndsWith(".S") ? job.Flags.Where(flag => !flag.StartsWith("-std")) : job.Flags;
                Step(clang, [.. language.Select(Fill), "-c", source, "-o", "work/teile/" + job.Output], ziel, "Das Bauen ist fehlgeschlagen.");
                var count = Interlocked.Increment(ref finished);
                Say(16 + 80 * count / jobs.Count, "Spiel bauen ({0} von {1})", count, jobs.Count);
            });
        }
        catch (AggregateException error) when (error.InnerException is Meldung or IOException or UnauthorizedAccessException) { System.Runtime.ExceptionServices.ExceptionDispatchInfo.Throw(error.InnerException); }

        Say(97, "Spiel zusammensetzen");
        string game = At("spiel"), fresh = At("spiel.neu");
        if (Directory.Exists(fresh)) Directory.Delete(fresh, true);
        Directory.CreateDirectory(fresh);
        var link = new List<string>();
        foreach (var item in plan.Binden)
        {
            if (item.StartsWith("{G:")) link.AddRange(jobs.Where(job => job.Output.StartsWith(item[3..^1])).Select(job => "work/teile/" + job.Output));
            else link.Add(Fill(item));
        }
        var response = At("work", "teile", "binden.rsp");
        File.WriteAllLines(response, link.Select(item => "\"" + item.Replace("\\", "\\\\") + "\""));
        Step(clang, ["--rsp-quoting=posix", "@" + response, "-o", Path.Combine("spiel.neu", "WiiCompiled" + Exe)], ziel, "Das Zusammensetzen ist fehlgeschlagen.");
        foreach (var file in Directory.EnumerateFiles(Path.Combine(paket, "beilagen"), "*", SearchOption.AllDirectories))
        {
            var copy = Path.Combine(fresh, Path.GetRelativePath(Path.Combine(paket, "beilagen"), file));
            Directory.CreateDirectory(Path.GetDirectoryName(copy)!);
            File.WriteAllBytes(copy, File.ReadAllBytes(file));
        }
        if (Directory.Exists(game)) Directory.Delete(game, true);
        Directory.Move(fresh, game);
        File.WriteAllText(stamp, plan.Fassung);
        foreach (var folder in new[] { objects, At("engine"), At("projects"), At("work", "rtzp08") }) Directory.Delete(folder, true);
        Say(100, "Fertig");
    }

    private static double? FreeMemory()
    {
        if (!File.Exists("/proc/meminfo")) return null;
        var line = File.ReadLines("/proc/meminfo").FirstOrDefault(text => text.StartsWith("MemAvailable:"));
        return line is null ? null : 1024.0 * long.Parse(line.Split(' ', StringSplitOptions.RemoveEmptyEntries)[1]);
    }

    private static void Step(string program, string[] arguments, string folder, string failure)
    {
        var (code, text) = Run(program, arguments, folder);
        lock (_log!)
        {
            _log.WriteLine($"> {Path.GetFileName(program)} {string.Join(' ', arguments)}");
            if (text.Length != 0) _log.WriteLine(text);
        }
        if (code != 0) throw new Meldung($"{Texte.T(failure)} {Texte.T("Das Protokoll steht in {0}.", Path.Combine(folder, "einrichtung.log"))} {Tail(text, 2)}");
    }

    public static string Tail(string text, int lines) =>
        string.Join("\n", text.Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries).TakeLast(lines));

    public static (int Code, string Text) Run(string program, IEnumerable<string> arguments, string folder)
    {
        var start = new ProcessStartInfo(program, arguments) { WorkingDirectory = folder, RedirectStandardOutput = true, RedirectStandardError = true, UseShellExecute = false, CreateNoWindow = true };
        using var process = new Process { StartInfo = start };
        var text = new StringBuilder();
        void Add(object _, DataReceivedEventArgs line) { if (line.Data is not null) lock (text) text.AppendLine(line.Data); }
        process.OutputDataReceived += Add;
        process.ErrorDataReceived += Add;
        try
        {
            lock (Running)
            {
                if (_stopping) throw new Meldung("Abgebrochen.");
                process.Start();
                Running.Add(process);
            }
        }
        catch (System.ComponentModel.Win32Exception error) { throw new Meldung("{0} lässt sich nicht starten: {1}", Path.GetFileName(program), error.Message); }
        try { process.PriorityClass = ProcessPriorityClass.BelowNormal; } catch (Exception) { /* schon fertig oder nicht erlaubt */ }
        process.BeginOutputReadLine();
        process.BeginErrorReadLine();
        process.WaitForExit();
        lock (Running) Running.Remove(process);
        return (process.ExitCode, text.ToString());
    }
}
