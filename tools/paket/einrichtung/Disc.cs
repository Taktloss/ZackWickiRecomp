using System.Buffers.Binary;
using System.Diagnostics;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Text;

namespace Einrichtung;

/// <summary>Fehler mit einer Meldung, die der Spieler lesen soll.</summary>
/// <summary>Meldung an den Spieler. text ist der deutsche Eintrag aus texte.tsv</summary>
public class Meldung(string text, params object[] values) : Exception(Texte.T(text, values));

/// <summary>Die Disc weicht nur vom Vorbild ab, der Spieler darf sie trotzdem nehmen</summary>
public sealed class Abweichung(string text, params object[] values) : Meldung(text, values);

public static class Texte
{
    private static readonly string[] Languages = ["de", "en", "fr", "it", "es"];
    private static Dictionary<string, string> _texts = [];

    public static void Load(string language)
    {
        var column = Math.Max(0, Array.IndexOf(Languages, language));
        _texts = File.ReadLines(Path.Combine(AppContext.BaseDirectory, "texte.tsv")).Select(line => line.Split('\t')).ToDictionary(parts => parts[0], parts => parts[column]);
    }

    public static string T(string text, params object[] values)
    {
        text = _texts.GetValueOrDefault(text, text);
        for (var i = 0; i < values.Length; i++) text = text.Replace($"{{{i}}}", values[i].ToString()); // kein Format: Pfade duerfen Klammern enthalten
        return text;
    }
}

/// <summary>Liest eine eigene Disc in jedem gaengigen Format. Wie tools/disc.py und tools/nkit.py, die Tests vergleichen beide.</summary>
public static class Disc
{
    private const string MainDol = "e6c041e393054df84bf3f5a737560ba22393847e4ed8178c7deea5d7dae72295";
    private const int MaxSystem = 64 << 20;
    private static ReadOnlySpan<byte> Wii => [0x5D, 0x1C, 0x9E, 0xA3];

    private interface IBild { long Size { get; } byte[] Read(long at, int size); }

    private sealed class Roh(FileStream stream) : IBild
    {
        public long Size { get; } = stream.Length;
        public byte[] Read(long at, int size)
        {
            if (at < 0 || size < 0 || at + size > Size) throw new Meldung("Das Image ist unvollständig: Ab 0x{0} fehlen Daten.", at.ToString("x"));
            var data = new byte[size];
            stream.Position = at;
            stream.ReadExactly(data);
            return data;
        }
    }

    /// <summary>GCZ: Kopf, Zeiger (Bit 63 = ungepackt), Adler-32 je Block, dann die Bloecke. Little-endian.</summary>
    private sealed class Gcz : IBild
    {
        public const uint Magic = 0xB10BC001;
        private readonly Roh _raw;
        private readonly int _block;
        private readonly long _start;
        private readonly ulong[] _pointers;
        private readonly uint[] _hashes;
        private int _cachedIndex = -1;
        private byte[] _cached = [];
        public long Size { get; }

        public Gcz(Roh raw)
        {
            _raw = raw;
            var head = raw.Read(0, 32);
            var packed = BinaryPrimitives.ReadInt64LittleEndian(head.AsSpan(8));
            Size = BinaryPrimitives.ReadInt64LittleEndian(head.AsSpan(16));
            _block = BinaryPrimitives.ReadInt32LittleEndian(head.AsSpan(24));
            var count = BinaryPrimitives.ReadInt32LittleEndian(head.AsSpan(28));
            if (_block <= 0 || _block > 1 << 26 || count <= 0 || count > 1 << 24 || Size <= 0 || Size > 9L << 30 ||
                count != (Size + _block - 1) / _block)
                throw new Meldung("Der GCZ-Kopf ist beschädigt.");
            _start = 32 + 12L * count;
            if (packed < 0 || raw.Size < _start + packed) throw new Meldung("Die GCZ-Datei ist unvollständig.");
            var table = raw.Read(32, 12 * count);
            _pointers = new ulong[count + 1];
            _hashes = new uint[count];
            for (var i = 0; i < count; i++)
            {
                _pointers[i] = BinaryPrimitives.ReadUInt64LittleEndian(table.AsSpan(8 * i));
                _hashes[i] = BinaryPrimitives.ReadUInt32LittleEndian(table.AsSpan(8 * count + 4 * i));
            }
            _pointers[count] = (ulong)packed;
        }

        private byte[] Block(int index)
        {
            if (_cachedIndex == index) return _cached;
            const ulong flag = 1UL << 63;
            long at = (long)(_pointers[index] & ~flag), end = (long)(_pointers[index + 1] & ~flag);
            var damaged = new Meldung("Die GCZ-Datei ist beschädigt (Block {0}).", index);
            if (end < at || end - at > 2L * _block) throw damaged;
            var data = _raw.Read(_start + at, (int)(end - at));
            uint a = 1, b = 0;
            foreach (var value in data) { a += value; if (a >= 65521) a -= 65521; b += a; if (b >= 65521) b -= 65521; }
            if ((b << 16 | a) != _hashes[index]) throw damaged;
            if ((_pointers[index] & flag) == 0)
            {
                try
                {
                    using var unpack = new ZLibStream(new MemoryStream(data), CompressionMode.Decompress);
                    var plain = new byte[_block];
                    unpack.ReadExactly(plain);
                    data = plain;
                }
                catch (Exception error) when (error is InvalidDataException or EndOfStreamException) { throw damaged; }
            }
            if (data.Length != _block) throw damaged;
            (_cachedIndex, _cached) = (index, data);
            return data;
        }

        public byte[] Read(long at, int size)
        {
            if (at < 0 || size < 0 || at + size > Size) throw new Meldung("Das Image ist unvollständig: Ab 0x{0} fehlen Daten.", at.ToString("x"));
            var result = new byte[size];
            for (var done = 0; done < size;)
            {
                var block = Block((int)((at + done) / _block));
                var offset = (int)((at + done) % _block);
                var part = Math.Min(size - done, _block - offset);
                block.AsSpan(offset, part).CopyTo(result.AsSpan(done));
                done += part;
            }
            return result;
        }
    }

    private static IBild Open(FileStream stream)
    {
        var raw = new Roh(stream);
        return raw.Size >= 32 && BinaryPrimitives.ReadUInt32LittleEndian(raw.Read(0, 4)) == Gcz.Magic ? new Gcz(raw) : raw;
    }

    private static uint U32(byte[] data, int at) => BinaryPrimitives.ReadUInt32BigEndian(data.AsSpan(at));

    private static int Small(long size) =>
        size is >= 0 and <= MaxSystem ? (int)size : throw new Meldung("Die Disc ist beschädigt: unsinnige Größe im Kopf.");

    public static string Format(string path)
    {
        if (Directory.Exists(path))
            return File.Exists(Path.Combine(path, "sys", "main.dol")) && Directory.Exists(Path.Combine(path, "files"))
                ? "Ordner"
                : throw new Meldung("Der Ordner ist keine entpackte Disc: sys/main.dol oder files/ fehlt.");
        using var stream = File.OpenRead(path);
        var image = new Roh(stream);
        var unknown = new Meldung("Das ist keine Wii-Disc in einem bekannten Format (ISO, WBFS, RVZ, WIA, CISO, GCZ, NFS, NKit).");
        if (image.Size < 0x440) throw unknown;
        var head = image.Read(0, 0x440);
        foreach (var (magic, name) in new[] { ("WBFS", "WBFS"), ("RVZ\x1", "RVZ"), ("WIA\x1", "WIA"), ("CISO", "CISO"), ("EGGS", "NFS") })
            if (head.AsSpan(0, 4).SequenceEqual(Encoding.ASCII.GetBytes(magic))) return name;
        var packed = BinaryPrimitives.ReadUInt32LittleEndian(head) == Gcz.Magic;
        if (packed) head = Open(stream).Read(0, 0x440);
        if (!head.AsSpan(0x18, 4).SequenceEqual(Wii)) throw unknown;
        return head.AsSpan(0x200, 8).SequenceEqual("NKIT v01"u8) ? "NKit 1" : packed ? "GCZ" : "ISO";
    }

    /// <summary>Pfad, Platz in der Partition und Groesse jeder Datei, in der Reihenfolge der Dateitabelle.</summary>
    public static List<(string Name, long At, uint Size)> Files(byte[] table)
    {
        var damaged = new Meldung("Die Dateitabelle ist beschädigt.");
        var count = table.Length >= 12 ? U32(table, 8) : 0;
        if (count == 0 || count * 12L > table.Length) throw damaged;
        var found = new List<(string, long, uint)>();
        var folders = new Stack<(uint End, string Path)>([(count, "")]);
        var encoding = Encoding.GetEncoding("shift_jis");
        for (uint index = 1; index < count; index++)
        {
            while (index >= folders.Peek().End) folders.Pop();
            var entry = (int)(12 * index);
            uint word = U32(table, entry), at = U32(table, entry + 4), size = U32(table, entry + 8);
            var begin = 12L * count + (word & 0xFFFFFF);
            var end = begin < table.Length ? Array.IndexOf(table, (byte)0, (int)begin) : -1;
            if (end < 0) throw damaged;
            var name = encoding.GetString(table, (int)begin, end - (int)begin);
            if (name is "" or "." or ".." || name.IndexOfAny(['/', '\\', ':']) >= 0)
                throw new Meldung("Unzulässiger Dateiname in der Dateitabelle: {0}", name);
            if (word >> 24 != 0)
            {
                if (size <= index || size > folders.Peek().End) throw damaged;
                folders.Push((size, folders.Peek().Path + name + "/"));
            }
            else found.Add((folders.Peek().Path + name, at * 4L, size));
        }
        return found;
    }

    /// <summary>NKit 1 legt die Partitionen unverschluesselt und ohne Pruefbloecke ab und entfernt Fuelldaten.</summary>
    private static void ReadNkit(string source, string target)
    {
        using var stream = File.OpenRead(source);
        var image = Open(stream);
        long start = 0;
        for (var group = 0; group < 4 && start == 0; group++)
        {
            var head = image.Read(0x40000 + 8 * group, 8);
            for (var index = 0; index < Math.Min(U32(head, 0), 64) && start == 0; index++)
            {
                var entry = image.Read(U32(head, 4) * 4L + 8 * index, 8);
                if (U32(entry, 4) == 0) start = U32(entry, 0) * 4L;
            }
        }
        if (start == 0) throw new Meldung("Die Disc enthält keine Spielpartition.");
        var info = image.Read(start + 0x2A4, 28);
        var data = start + U32(info, 20) * 4L;
        byte[] Part(long at, int size) => image.Read(data + at, size);

        var boot = Part(0, 0x440);
        if (!boot.AsSpan(0x18, 4).SequenceEqual(Wii)) throw new Meldung("Der Kopf der Spielpartition ist beschädigt.");
        long dolAt = U32(boot, 0x420) * 4L, tableAt = U32(boot, 0x424) * 4L;
        var table = Part(tableAt, Small(U32(boot, 0x428) * 4L));
        var dolHead = Part(dolAt, 0x100);
        var dolSize = Enumerable.Range(0, 18).Max(i => (long)U32(dolHead, 4 * i) + U32(dolHead, 0x90 + 4 * i));
        var loader = Part(0x2454, 8);
        // Die NKit-Kennung im Kopf stammt vom Umwandeln, auf der Disc stehen dort Nullen (Dolphin macht es genauso).
        boot.AsSpan(0x200, 0x1C).Clear();
        void Write(string name, byte[] bytes)
        {
            var path = Path.Combine(target, name);
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            File.WriteAllBytes(path, bytes);
        }
        Write("sys/boot.bin", boot);
        Write("sys/bi2.bin", Part(0x440, 0x2000));
        Write("sys/apploader.img", Part(0x2440, Small(0x20L + U32(loader, 0) + U32(loader, 4))));
        Write("sys/main.dol", Part(dolAt, Small(dolSize)));
        Write("sys/fst.bin", table);
        Write("ticket.bin", image.Read(start, 0x2A4));
        Write("tmd.bin", image.Read(start + U32(info, 4) * 4L, Small(U32(info, 0))));
        Write("cert.bin", image.Read(start + U32(info, 12) * 4L, Small(U32(info, 8))));
        Directory.CreateDirectory(Path.Combine(target, "files"));
        foreach (var (name, at, size) in Files(table))
        {
            var path = Path.Combine(target, "files", name);
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            using var output = File.Create(path);
            for (long done = 0; done < size; done += 1 << 20) output.Write(Part(at + done, (int)Math.Min(1 << 20, size - done)));
        }
    }

    /// <summary>nodtool kommt ohne Wii-Schluessel. Steht einer in einer Datei des Spielers, wird er in eine Kopie eingesetzt.</summary>
    private static string WithKey(string nodtool, string source, string format, string target, string data)
    {
        if (format is "RVZ" or "WIA") return nodtool; // darin liegen die Daten unverschluesselt
        var program = File.ReadAllBytes(nodtool);
        var at = program.AsSpan().IndexOf("ZackWiki-Platz-0"u8);
        if (at < 0) return nodtool; // selbst gebaut, mit Schluesseln
        var key = new[] { Path.GetDirectoryName(source)!, data }.Where(Directory.Exists)
            .SelectMany(folder => new[] { "common-key.bin", "keys.bin", "otp.bin" }.Select(name => Path.Combine(folder, name)))
            .Where(File.Exists).Select(FindKey).FirstOrDefault(found => found is not null)
            ?? throw new Meldung("Diese Disc-Datei ({0}) ist verschlüsselt, und dieses Paket enthält keine Wii-Schlüssel. Am einfachsten: Wandle sie in Dolphin in RVZ um oder entpacke dort die ganze Disc und wähle den Ordner. Oder lege die Schlüsseldatei deiner Wii (keys.bin oder common-key.bin) daneben.", format);
        key.CopyTo(program, at);
        var copy = Path.Combine(target, Path.GetFileName(nodtool));
        Directory.CreateDirectory(target);
        File.WriteAllBytes(copy, program);
        if (!OperatingSystem.IsWindows()) File.SetUnixFileMode(copy, UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.UserExecute);
        return copy;
    }

    /// <summary>Sucht den Schluessel an jeder Stelle der Datei, auch als Hexzahlen. Erkannt wird er an seiner Pruefsumme, er selbst steht nirgends.</summary>
    private static byte[]? FindKey(string path)
    {
        const string sum = "de38aeab4fe0c36d828a47e6fd315100e7ce234d3b00aa25e6ad6f5ff2824af8";
        if (new FileInfo(path).Length > 1 << 16) return null;
        var data = File.ReadAllBytes(path);
        var text = string.Concat(Encoding.ASCII.GetString(data).Where(c => !char.IsWhiteSpace(c)));
        if (text.Length == 32 && text.All(char.IsAsciiHexDigit)) data = Convert.FromHexString(text);
        for (var at = 0; at + 16 <= data.Length; at++)
            if (Convert.ToHexStringLower(SHA256.HashData(data.AsSpan(at, 16))) == sum) return data[at..(at + 16)];
        return null;
    }

    private static void ReadNod(string nodtool, string source, string target)
    {
        // Ohne --validate: Das prueft auch unbenutzte Bloecke und lehnt dadurch gesunde, verkleinerte WBFS-Dateien ab.
        var (code, text) = Programm.Run(nodtool, ["extract", "-q", source, target], Path.GetTempPath());
        if (code != 0 || !File.Exists(Path.Combine(target, "sys", "main.dol")))
            throw new Meldung(Texte.T("Die Disc lässt sich nicht vollständig lesen, sie ist beschädigt oder unvollständig. Bei geteilten Dateien müssen alle Teile (.wbf1, …) daneben liegen.") + "\n" + Programm.Tail(text, 3));
    }

    private static void CopyFolder(string source, string target)
    {
        foreach (var file in Directory.EnumerateFiles(source, "*", SearchOption.AllDirectories))
        {
            var copy = Path.Combine(target, Path.GetRelativePath(source, file));
            Directory.CreateDirectory(Path.GetDirectoryName(copy)!);
            File.Copy(file, copy);
        }
    }

    /// <summary>Entpackt nach target, das erst erscheint, wenn alles gelesen und geprueft ist.</summary>
    public static void Read(string source, string target, string nodtool, string checksums, bool anyway, string data)
    {
        source = Path.GetFullPath(source);
        if (!File.Exists(source) && !Directory.Exists(source)) throw new Meldung("Nicht gefunden: {0}", source);
        // Dolphin legt beim Entpacken der ganzen Disc alles in den Unterordner DATA
        if (!Directory.Exists(Path.Combine(source, "sys")) && Directory.Exists(Path.Combine(source, "DATA", "sys"))) source = Path.Combine(source, "DATA");
        var format = Format(source);
        var work = target + ".neu";
        if (Directory.Exists(work)) Directory.Delete(work, true);
        Directory.CreateDirectory(Path.GetDirectoryName(work)!);
        try { ReadAndCheck(source, format, work, nodtool, checksums, anyway, data); }
        catch
        {
            try { Directory.Delete(work, true); } catch (IOException) { /* die eigentliche Meldung zaehlt */ }
            throw;
        }
        if (Directory.Exists(target)) Directory.Delete(target, true);
        Directory.Move(work, target);
    }

    private static void ReadAndCheck(string source, string format, string work, string nodtool, string checksums, bool anyway, string data)
    {
        if (format == "Ordner") CopyFolder(source, work);
        else if (format == "NKit 1") ReadNkit(source, work);
        else
        {
            var tool = work + "-werkzeug";
            try { ReadNod(WithKey(nodtool, source, format, tool, data), source, work); }
            finally
            {
                try { if (Directory.Exists(tool)) Directory.Delete(tool, true); }
                catch (Exception error) when (error is IOException or UnauthorizedAccessException) { /* die eigentliche Meldung zaehlt */ }
            }
        }

        byte[] boot = File.ReadAllBytes(Path.Combine(work, "sys", "boot.bin")), dol = File.ReadAllBytes(Path.Combine(work, "sys", "main.dol"));
        if (boot.Length < 0x440) throw new Meldung("Der Disc-Kopf (sys/boot.bin) ist beschädigt.");
        if (Convert.ToHexStringLower(SHA256.HashData(dol)) != MainDol)
        {
            var found = $"{Encoding.ASCII.GetString(boot, 0, 6)} Revision {boot[7]}";
            throw found == "RTZP08 Revision 0"
                ? new Meldung("Diese Fassung wird nicht unterstützt, nur Zack & Wiki für Europa (RTZP08 Revision 0). Die main.dol ist verändert.")
                : new Meldung("Diese Fassung wird nicht unterstützt, nur Zack & Wiki für Europa (RTZP08 Revision 0). Gefunden: {0}.", found);
        }
        foreach (var (name, _, size) in Files(File.ReadAllBytes(Path.Combine(work, "sys", "fst.bin"))))
        {
            var file = new FileInfo(Path.Combine(work, "files", name));
            if (!file.Exists || file.Length != size) throw new Meldung("Datei fehlt oder ist unvollständig: {0}", name);
        }
        var damaged = File.ReadLines(checksums).Select(line => line.Split("  ", 2)).AsParallel().Where(line =>
        {
            var path = Path.Combine(work, "files", line[1]);
            if (!File.Exists(path)) return true;
            using var stream = File.OpenRead(path);
            return Convert.ToHexStringLower(SHA1.HashData(stream)) != line[0];
        }).Select(line => line[1]).Order(StringComparer.Ordinal).ToList();
        if (damaged.Count != 0 && !anyway)
            throw new Abweichung("Die Disc ist vermutlich beschädigt. Abweichende Dateien: {0} ({1}). Nimm am besten eine andere Kopie.", damaged.Count, string.Join(", ", damaged.Take(5)));
    }
}
