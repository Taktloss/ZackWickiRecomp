using Translator.Core.Analysis;

namespace Translator.Tests;

public class StateFreeRegionRefinerTests
{
    // Contracts are plain input counts here; the register budget is six.
    private static (IReadOnlySet<uint> Dropped, Dictionary<uint, int> Contracts, List<uint> Lowered) Run(
        IReadOnlyList<IReadOnlyList<uint>> components,
        Dictionary<uint, uint[]> calls,
        Dictionary<uint, int> planned,
        Dictionary<uint, int> refined)
    {
        var contracts = new Dictionary<uint, int>(planned);
        var dropped = new HashSet<uint>();
        var lowered = new List<uint>();
        StateFreeRegionRefiner.Refine(
            components,
            Enumerable.Range(0, components.Count).ToHashSet(),
            address => calls.GetValueOrDefault(address, []),
            planned.Keys.ToHashSet(),
            contracts,
            address =>
            {
                lowered.Add(address);
                // The real emitter throws when a member calls something that has no usable clone.
                Assert.All(calls.GetValueOrDefault(address, []), target =>
                    Assert.True(contracts.TryGetValue(target, out var inputs) && inputs <= 6));
                return refined[address];
            },
            static inputs => inputs <= 6,
            address => dropped.Add(address));
        return (dropped, contracts, lowered);
    }

    [Fact]
    public void MemberOutgrowingTheBudgetLeavesWithItsTransitiveCallers()
    {
        // 1 -> 2 -> 3, and 4 -> 5 is unrelated. 3 fits when planned but not once refined.
        var (dropped, contracts, lowered) = Run(
            [[1], [2], [3], [4], [5]],
            new() { [1] = [2], [2] = [3], [4] = [5] },
            new() { [1] = 1, [2] = 1, [3] = 6, [4] = 1, [5] = 1 },
            new() { [1] = 1, [2] = 1, [3] = 7, [4] = 2, [5] = 1 });

        Assert.Equal([1u, 2u, 3u], dropped.Order());
        Assert.Equal([4u, 5u], contracts.Keys.Order());
        Assert.Equal(2, contracts[4]);
        Assert.DoesNotContain(1u, lowered);
        Assert.DoesNotContain(2u, lowered);
    }

    [Fact]
    public void RecursiveComponentLeavesAsAUnit()
    {
        var (dropped, contracts, _) = Run(
            [[1, 2], [3]],
            new() { [1] = [2], [2] = [1], [3] = [1] },
            new() { [1] = 1, [2] = 1, [3] = 1 },
            new() { [1] = 7, [2] = 1, [3] = 1 });

        Assert.Equal([1u, 2u, 3u], dropped.Order());
        Assert.Empty(contracts);
    }

    [Fact]
    public void FittingRegionIsKeptAndRefined()
    {
        var (dropped, contracts, lowered) = Run(
            [[1], [2]],
            new() { [1] = [2] },
            new() { [1] = 1, [2] = 1 },
            new() { [1] = 3, [2] = 6 });

        Assert.Empty(dropped);
        Assert.Equal(3, contracts[1]);
        Assert.Equal(6, contracts[2]);
        Assert.Equal(2u, lowered[0]);
    }
}
