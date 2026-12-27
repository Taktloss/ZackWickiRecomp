using System.IO;
using System.Linq;
using Translator.Core;
using Xunit;

namespace Translator.Tests;

public sealed class NativeSourceParsingTests
{
    [Theory]
    [InlineData("constexpr auto a = 1'000'000'000 / 60;")] // odd number of separators
    [InlineData("constexpr auto a = 0xFF'FF;")]
    [InlineData("char a = 'x', b = u8'\\'', c = '\"';")]
    [InlineData("case 1:'a';")]
    public void NativesAfterNumbersAndCharactersAreFound(string line)
    {
        var folder = Directory.CreateTempSubdirectory("native-source").FullName;
        try
        {
            File.WriteAllText(Path.Combine(folder, "a.cpp"),
                line + "\nPPC_NATIVE_OVERRIDE_VOID(801B90F4, Example, (uint32_t a), (a));\n");
            var index = RuntimeNativeIndexBuilder.Build(folder);
            Assert.Equal(0x801B90F4u, index.Registrations.Single().Address);
        }
        finally
        {
            Directory.Delete(folder, true);
        }
    }
}
