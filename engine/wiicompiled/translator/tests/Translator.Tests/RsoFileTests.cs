using System.Buffers.Binary;
using System.Text;
using Translator.Core.Loading;
using Translator.Core.Parsing.Rel;
using Translator.Core.Parsing.Rso;

namespace Translator.Tests;

// Every module here is made up in the test; no game data is involved.
public class RsoFileTests
{
    private const uint Base = 0x81200000;
    private const uint TextAt = 0x100, DataAt = 0x140;
    private static readonly Dictionary<uint, uint> ProgramSections = new() { [2] = 0x80010000 };

    private static byte[] Build(
        (uint Offset, uint Size)[] sections, uint bssSize, (uint At, uint Word)[] words,
        (uint At, uint Symbol, RelocationType Type, uint Addend)[] inner,
        (uint At, uint Symbol, RelocationType Type, uint Addend)[] outer,
        (string Name, uint Section, uint Offset)[] exports, string[] imports, uint unresolved = 0)
    {
        var raw = new byte[0x800];
        void Put(uint at, uint value) => BinaryPrimitives.WriteUInt32BigEndian(raw.AsSpan((int)at), value);
        Put(0x08, (uint)sections.Length);
        Put(0x0C, 0x58);
        Put(0x1C, bssSize);
        raw[0x22] = 1;
        Put(0x2C, unresolved);
        for (var i = 0u; i < sections.Length; i++)
        {
            Put(0x58 + i * 8, sections[i].Offset);
            Put(0x5C + i * 8, sections[i].Size);
        }
        foreach (var (at, word) in words) Put(at, word);

        var cursor = 0x200u;
        void Directory(uint header, uint size) { Put(header, cursor); Put(header + 4, size); }
        void Relocations(uint header, (uint At, uint Symbol, RelocationType Type, uint Addend)[] list)
        {
            Directory(header, (uint)list.Length * 12);
            foreach (var r in list)
            {
                Put(cursor, r.At); Put(cursor + 4, r.Symbol << 8 | (uint)r.Type); Put(cursor + 8, r.Addend);
                cursor += 12;
            }
        }
        Relocations(0x30, inner);
        Relocations(0x38, outer);

        const uint names = 0x600;
        var nameCursor = 0u;
        uint AddName(string name)
        {
            var at = nameCursor;
            Encoding.ASCII.GetBytes(name).CopyTo(raw, (int)(names + at));
            nameCursor += (uint)name.Length + 1;
            return at;
        }
        Put(0x48, names);
        Put(0x54, names);
        Directory(0x40, (uint)exports.Length * 16);
        foreach (var e in exports)
        {
            Put(cursor, AddName(e.Name)); Put(cursor + 4, e.Offset); Put(cursor + 8, e.Section);
            cursor += 16;
        }
        Directory(0x4C, (uint)imports.Length * 12);
        foreach (var name in imports)
        {
            Put(cursor, AddName(name));
            cursor += 12;
        }
        return raw;
    }

    private static RsoFile Program(params (string, uint, uint)[] exports) =>
        RsoFile.Parse(Build([(0, 0), (0, 0), (0, 0)], 0, [], [], [], exports, []));

    private static RsoFile Module(
        (uint, uint)[]? words = null,
        (uint, uint, RelocationType, uint)[]? inner = null,
        (uint, uint, RelocationType, uint)[]? outer = null,
        string[]? imports = null) =>
        RsoFile.Parse(Build([(0, 0), (TextAt, 0x40), (DataAt, 0x20), (0, 0x10)], 0x10, words ?? [],
            [(TextAt, 1, RelocationType.R_PPC_REL24, 0x20), .. inner ?? []], outer ?? [],
            [("first", 1, 0)], imports ?? [], unresolved: 0x38));

    private static uint Word(byte[] data, uint at) => BinaryPrimitives.ReadUInt32BigEndian(data.AsSpan((int)at));

    [Fact]
    public void InternalRelocationsFollowTheLoadAddressAndBss()
    {
        var linked = Module(
            words: [(TextAt, 0x48000001), (TextAt + 4, 0x3C600000), (TextAt + 8, 0x38630000)],
            inner:
            [
                (DataAt, 2, RelocationType.R_PPC_ADDR32, 4),
                (DataAt + 4, 3, RelocationType.R_PPC_ADDR32, 8),
                (TextAt + 6, 2, RelocationType.R_PPC_ADDR16_HA, 0x8000),
                (TextAt + 10, 2, RelocationType.R_PPC_ADDR16_LO, 0x8000)
            ]).Link(Program(), ProgramSections, bssOffset: 0x1000);
        var image = linked.Module.BuildImage(Base);

        Assert.Equal(0x48000021u, Word(image.Data, TextAt));
        Assert.Equal(Base + DataAt + 4, Word(image.Data, DataAt));
        Assert.Equal(Base + 0x1008, Word(image.Data, DataAt + 4));
        // 0x81208140: the low half is negative, so the high half carries.
        Assert.Equal(0x3C608121u, Word(image.Data, TextAt + 4));
        Assert.Equal(0x38638140u, Word(image.Data, TextAt + 8));
        Assert.Equal(0x1010, image.Data.Length);
    }

    [Fact]
    public void ImportsResolveByNameIncludingAbsoluteOnes()
    {
        var linked = Module(
            words: [(TextAt + 4, 0x48000001)],
            outer: [(TextAt + 4, 0, RelocationType.R_PPC_REL24, 0), (DataAt, 1, RelocationType.R_PPC_ADDR32, 4)],
            imports: ["helper", "_SDA_BASE_"])
            .Link(Program(("helper", 2, 0x30), ("_SDA_BASE_", 0xFFF1, 0x80700000)), ProgramSections);
        var data = linked.Module.BuildImage(Base).Data;

        Assert.Equal(unchecked(0x48000001u | ((0x80010030u - (Base + TextAt + 4)) & 0x03FFFFFC)), Word(data, TextAt + 4));
        Assert.Equal(0x80700004u, Word(data, DataAt));
        Assert.Empty(linked.UnresolvedImports);
    }

    [Fact]
    public void EmptySectionStaysAtAddressZeroLikeInTheSdkLoader()
    {
        var linked = Module(inner: [(DataAt, 0, RelocationType.R_PPC_ADDR32, 0x68E8)]).Link(Program(), ProgramSections);
        Assert.Equal(0x68E8u, Word(linked.Module.BuildImage(Base).Data, DataAt));
    }

    [Fact]
    public void MissingImportIsReportedAndBoundToTheTrap()
    {
        var linked = Module(outer: [(DataAt, 0, RelocationType.R_PPC_ADDR32, 4)], imports: ["nowhere"])
            .Link(Program(), ProgramSections);

        Assert.Equal(["nowhere"], linked.UnresolvedImports);
        Assert.Equal(Base + TextAt + 0x3C, Word(linked.Module.BuildImage(Base).Data, DataAt));
    }

    [Fact]
    public void ImportFromUnplacedProgramSectionIsRejected()
    {
        var module = Module(outer: [(DataAt, 0, RelocationType.R_PPC_ADDR32, 0)], imports: ["helper"]);
        Assert.Throws<InvalidDataException>(() => module.Link(Program(("helper", 9, 0)), ProgramSections));
    }

    [Fact]
    public void BranchThatCannotReachIsRejected()
    {
        var linked = Module(outer: [(TextAt + 4, 0, RelocationType.R_PPC_REL24, 0)], imports: ["far"])
            .Link(Program(("far", 0xFFF1, 0x90000000)), ProgramSections);
        Assert.Throws<InvalidDataException>(() => linked.Module.BuildImage(Base));
    }

    [Fact]
    public void BssOverlappingTheFileIsRejected() =>
        Assert.Throws<InvalidDataException>(() => Module().Link(Program(), ProgramSections, bssOffset: 0x7F0));

    [Fact]
    public void JumpTableLabelsAreNotFunctionStarts()
    {
        // first() dispatches through CTR; the data holds a label of it, a framed function and nothing else.
        var linked = Module(
            words: [(TextAt, 0x48000001), (TextAt + 8, 0x4E800420), (TextAt + 0x10, 0x60000000), (TextAt + 0x18, 0x9421FFF0)],
            inner:
            [
                (DataAt, 1, RelocationType.R_PPC_ADDR32, 0x10),
                (DataAt + 4, 1, RelocationType.R_PPC_ADDR32, 0x18),
                (DataAt + 8, 1, RelocationType.R_PPC_ADDR32, 0x30)
            ]).Link(Program(), ProgramSections);

        Assert.Equal([TextAt, TextAt + 0x18, TextAt + 0x20, TextAt + 0x30, TextAt + 0x38], linked.FunctionStarts.Keys);
        Assert.Equal("first", linked.FunctionStarts[TextAt]);
    }

    [Fact]
    public void FunctionMapKeepsItsOwnNamesWhenExtended()
    {
        var map = FunctionMap.Parse(["80004000 main"], "map").With(
            new Dictionary<uint, string?> { [0x80004000] = "other", [0x81200100] = "first", [0x81200120] = null });

        Assert.Equal([0x80004000u, 0x81200100u, 0x81200120u], map.Addresses);
        Assert.Equal("main", map.NameOf(0x80004000));
        Assert.Equal("first", map.NameOf(0x81200100));
        Assert.Null(map.NameOf(0x81200120));
    }

    [Fact]
    public void TruncatedInputIsRejected() =>
        Assert.Throws<InvalidDataException>(() => RsoFile.Parse(new byte[0x20]));
}
