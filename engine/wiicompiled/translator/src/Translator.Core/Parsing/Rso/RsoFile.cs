using System.Buffers.Binary;
using System.Text;
using Translator.Core.IO;
using Translator.Core.Parsing.Rel;

namespace Translator.Core.Parsing.Rso;

/// <summary>One name a module offers: its section and the offset inside that section.</summary>
public readonly record struct RsoExport(string Name, uint Section, uint Offset);

/// <summary>A relocation. <paramref name="Offset"/> counts from the start of the module file.</summary>
public readonly record struct RsoRelocation(uint Offset, uint Symbol, RelocationType Type, uint Addend);

/// <summary>
/// The SDK's RSO module, and the SEL export list of the main program, which shares its layout.
/// Unlike a REL it names what it imports, and its relocations address the file directly.
/// </summary>
public sealed class RsoFile
{
    private const int HeaderSize = 0x58;
    private const uint AbsoluteSection = 0xFFF1; // ELF SHN_ABS

    private readonly byte[] _raw;

    private RsoFile(byte[] raw) => _raw = raw;

    public required IReadOnlyList<(uint Offset, uint Size)> Sections { get; init; }
    public required uint BssSize { get; init; }
    public required (byte Section, uint Offset) Unresolved { get; init; }
    public required IReadOnlyList<RsoRelocation> Internal { get; init; }
    public required IReadOnlyList<RsoRelocation> External { get; init; }
    public required IReadOnlyList<RsoExport> Exports { get; init; }
    public required IReadOnlyList<string> Imports { get; init; }

    public static RsoFile Load(string path) => Parse(TrackedFs.ReadAllBytes(path));

    public static RsoFile Parse(byte[] raw)
    {
        if (raw.Length < HeaderSize) throw new InvalidDataException("RSO header is truncated.");
        var count = U32(raw, 0x08);
        var sectionTable = U32(raw, 0x0C);
        if (count is 0 or > 256) throw new InvalidDataException($"RSO declares {count} sections.");

        var sections = Table(raw, sectionTable, count * 8, 8, "section table")
            .Select(at => (U32(raw, at) & ~1u, U32(raw, at + 4))).ToArray();
        foreach (var (offset, size) in sections)
            if (offset != 0 && (ulong)offset + size > (ulong)raw.Length)
                throw new InvalidDataException("RSO section extends beyond the file.");

        var exportNames = U32(raw, 0x48);
        var importNames = U32(raw, 0x54);
        return new RsoFile(raw)
        {
            Sections = sections,
            BssSize = U32(raw, 0x1C),
            Unresolved = (raw[0x22], U32(raw, 0x2C)),
            Internal = Relocations(raw, 0x30),
            External = Relocations(raw, 0x38),
            Exports = Table(raw, U32(raw, 0x40), U32(raw, 0x44), 16, "export table")
                .Select(at => new RsoExport(Name(raw, exportNames + U32(raw, at)), U32(raw, at + 8), U32(raw, at + 4)))
                .ToArray(),
            Imports = Table(raw, U32(raw, 0x4C), U32(raw, 0x50), 12, "import table")
                .Select(at => Name(raw, importNames + U32(raw, at))).ToArray()
        };
    }

    /// <summary>
    /// Binds the module ahead of time to the main program's exports. The bytes keep their file
    /// offsets, as the game loads the file unchanged; <paramref name="bssOffset"/> is where the
    /// game puts the zeroed block, counted from the module (null: right behind the file).
    /// </summary>
    /// <param name="program">The main program's export list.</param>
    /// <param name="programSections">Address of each program section the export list refers to.</param>
    public LinkedRso Link(RsoFile program, IReadOnlyDictionary<uint, uint> programSections, uint? bssOffset = null)
    {
        var codeSection = CodeSection();
        var bssAt = bssOffset ?? ((uint)_raw.Length + 0x1Fu) & ~0x1Fu;
        if (bssAt < (uint)_raw.Length)
            throw new InvalidDataException($"RSO BSS at offset 0x{bssAt:X} overlaps the module file.");

        var placed = new List<RelSection>(Sections.Count);
        for (var index = 0; index < Sections.Count; ++index)
        {
            var (offset, size) = Sections[index];
            if (offset == 0 && size != 0)
            {
                // The SDK gives every zeroed section the start of the one block.
                if (size > BssSize) throw new InvalidDataException("RSO BSS section exceeds the declared BSS size.");
                placed.Add(new RelSection(index, bssAt, size, false));
            }
            else
            {
                placed.Add(new RelSection(index, offset, size, index == codeSection));
            }
        }

        var programExports = new Dictionary<string, RsoExport>(StringComparer.Ordinal);
        foreach (var export in program.Exports) programExports.TryAdd(export.Name, export);

        // The SDK's loader leaves an empty section at address 0, so such a target is just the addend.
        ModuleFixup Bind(RsoRelocation relocation, uint section, uint offset)
        {
            if (section >= placed.Count) throw new InvalidDataException($"RSO refers to missing section {section}.");
            var home = placed[(int)section].FileOffset;
            return new ModuleFixup(relocation.Offset, relocation.Type, home == 0, unchecked(home + offset));
        }

        var fixups = new List<ModuleFixup>(Internal.Count + External.Count);
        foreach (var relocation in Internal)
            fixups.Add(Bind(relocation, relocation.Symbol, relocation.Addend));

        var unresolved = new SortedSet<string>(StringComparer.Ordinal);
        foreach (var relocation in External)
        {
            if (relocation.Symbol >= Imports.Count)
                throw new InvalidDataException($"RSO relocation refers to missing import {relocation.Symbol}.");
            var name = Imports[(int)relocation.Symbol];
            if (programExports.TryGetValue(name, out var export))
            {
                uint home = 0;
                if (export.Section != AbsoluteSection && !programSections.TryGetValue(export.Section, out home))
                    throw new InvalidDataException(
                        $"Import '{name}' is in program section {export.Section}, whose address is not configured.");
                fixups.Add(new ModuleFixup(relocation.Offset, relocation.Type, true,
                    unchecked(home + export.Offset + relocation.Addend)));
                continue;
            }
            // Nothing offers it: like the SDK, leave the module's own trap function in its place.
            unresolved.Add(name);
            fixups.Add(Bind(relocation, Unresolved.Section, unchecked(Unresolved.Offset + relocation.Addend)));
        }

        var module = RelFile.FromFixups(_raw, placed, fixups, checked(bssAt + BssSize));
        return new LinkedRso(module, FunctionStarts(codeSection), unresolved.ToArray());
    }

    private int CodeSection()
    {
        var found = Internal.Concat(External)
            .Where(static relocation => relocation.Type == RelocationType.R_PPC_REL24)
            .Select(relocation => SectionOf(relocation.Offset)).Distinct().ToArray();
        return found is [>= 0]
            ? found[0]
            : throw new InvalidDataException($"RSO has branch relocations in {found.Length} sections; expected one.");
    }

    private int SectionOf(uint offset)
    {
        for (var index = 0; index < Sections.Count; ++index)
            if (Sections[index].Offset != 0 && offset >= Sections[index].Offset &&
                offset - Sections[index].Offset < Sections[index].Size)
                return index;
        return -1;
    }

    /// <summary>
    /// Function starts by file offset: exports, call targets, and code pointers in data. Pointers
    /// into a function that dispatches through CTR can be labels of its jump table, which must
    /// not become functions, so those are only taken when a stack frame opens there.
    /// </summary>
    private SortedDictionary<uint, string?> FunctionStarts(int codeSection)
    {
        var (codeOffset, codeSize) = Sections[codeSection];
        var starts = new SortedDictionary<uint, string?>();
        bool InCode(uint offset) => offset < codeSize && (offset & 3) == 0;

        foreach (var export in Exports)
            if (export.Section == codeSection && InCode(export.Offset))
                starts[codeOffset + export.Offset] = export.Name;
        if (Unresolved.Section == codeSection && InCode(Unresolved.Offset))
            starts.TryAdd(codeOffset + Unresolved.Offset, "_unresolved");

        // Tail-merged code can also be branched into with "b", which is no evidence of a function.
        foreach (var relocation in Internal)
            if (relocation.Type == RelocationType.R_PPC_REL24 && relocation.Symbol == codeSection &&
                InCode(relocation.Addend) && (U32(_raw, relocation.Offset) & 1) != 0)
                starts.TryAdd(codeOffset + relocation.Addend, null);

        var known = starts.Keys.ToArray();
        foreach (var relocation in Internal)
        {
            if (relocation.Type != RelocationType.R_PPC_ADDR32 || relocation.Symbol != codeSection || !InCode(relocation.Addend))
                continue;
            var target = codeOffset + relocation.Addend;
            if (starts.ContainsKey(target)) continue;
            var opensFrame = U32(_raw, target) >> 16 == 0x9421; // stwu r1, -N(r1)
            if (opensFrame || !HasTableJump(known, target, codeOffset + codeSize)) starts.Add(target, null);
        }
        return starts;
    }

    private bool HasTableJump(uint[] known, uint target, uint codeEnd)
    {
        var index = Array.BinarySearch(known, target);
        index = index < 0 ? ~index : index;
        if (index == 0) return false;
        var end = index < known.Length ? known[index] : codeEnd;
        for (var at = known[index - 1]; at < end; at += 4)
            if (U32(_raw, at) == 0x4E800420) return true; // bctr
        return false;
    }

    private static IReadOnlyList<RsoRelocation> Relocations(byte[] raw, uint header) =>
        Table(raw, U32(raw, header), U32(raw, header + 4), 12, "relocation table")
            .Select(at => new RsoRelocation(
                U32(raw, at), U32(raw, at + 4) >> 8, (RelocationType)(U32(raw, at + 4) & 0xFF), U32(raw, at + 8)))
            .ToArray();

    private static IEnumerable<uint> Table(byte[] raw, uint offset, uint size, uint stride, string what)
    {
        if (size % stride != 0 || (ulong)offset + size > (ulong)raw.Length)
            throw new InvalidDataException($"RSO {what} is malformed.");
        return Enumerable.Range(0, (int)(size / stride)).Select(index => offset + (uint)index * stride);
    }

    private static string Name(byte[] raw, uint offset)
    {
        var end = offset < raw.Length ? Array.IndexOf(raw, (byte)0, (int)offset) : -1;
        return end >= 0
            ? Encoding.ASCII.GetString(raw, (int)offset, end - (int)offset)
            : throw new InvalidDataException("RSO name extends beyond the file.");
    }

    private static uint U32(byte[] raw, uint offset) => BinaryPrimitives.ReadUInt32BigEndian(raw.AsSpan(checked((int)offset), 4));
}

/// <summary>A module bound to the program. Function starts are offsets from the module's base.</summary>
public sealed record LinkedRso(
    RelFile Module,
    IReadOnlyDictionary<uint, string?> FunctionStarts,
    IReadOnlyList<string> UnresolvedImports);
