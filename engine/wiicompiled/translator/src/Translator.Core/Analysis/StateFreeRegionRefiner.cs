namespace Translator.Core.Analysis;

/// <summary>
/// Refines the planned state-free signatures, callees before callers.
/// <para>Selection admits a function by its planned contract, but lowering its body can reveal more
/// inputs. A member that then exceeds the register budget has no usable clone, so neither has any
/// caller inside the region: its component and all transitive callers leave the region here, before
/// they are lowered, and keep their ordinary CpuContext bodies.</para>
/// </summary>
public static class StateFreeRegionRefiner
{
    private const int MaxPasses = 64;

    public static void Refine<TContract>(
        IReadOnlyList<IReadOnlyList<uint>> components,
        IReadOnlySet<int> eligibleComponents,
        Func<uint, IEnumerable<uint>> directCallTargets,
        IReadOnlySet<uint> members,
        IDictionary<uint, TContract> contracts,
        Func<uint, TContract> refine,
        Func<TContract, bool> fitsBudget,
        Action<uint> drop)
    {
        var componentByAddress = new Dictionary<uint, int>();
        foreach (var index in eligibleComponents)
            foreach (var address in components[index])
                componentByAddress[address] = index;

        // Components are strongly connected, so the graph between them is acyclic and every
        // ordinary component needs one lowering pass; recursive ones iterate to a fixed point.
        var callees = eligibleComponents.ToDictionary(
            static index => index,
            index => components[index]
                .SelectMany(directCallTargets)
                .Where(componentByAddress.ContainsKey)
                .Select(target => componentByAddress[target])
                .Where(target => target != index)
                .Distinct()
                .ToArray());
        var callers = eligibleComponents.ToDictionary(static index => index, static _ => new List<int>());
        foreach (var (caller, targets) in callees)
            foreach (var callee in targets)
                callers[callee].Add(caller);

        var pending = callees.ToDictionary(static pair => pair.Key, static pair => pair.Value.Length);
        var ready = new SortedSet<int>(pending.Where(static pair => pair.Value == 0).Select(static pair => pair.Key));
        var dropped = new HashSet<int>();
        var processed = 0;
        while (ready.Count != 0)
        {
            var index = ready.Min;
            ready.Remove(index);
            ++processed;

            var own = components[index].Where(members.Contains).Order().ToArray();
            if (callees[index].Any(dropped.Contains) || !Solve(own, index))
            {
                dropped.Add(index);
                foreach (var address in own)
                {
                    contracts.Remove(address);
                    drop(address);
                }
            }

            foreach (var caller in callers[index])
                if (--pending[caller] == 0)
                    ready.Add(caller);
        }
        if (processed != eligibleComponents.Count)
            throw new InvalidOperationException("State-free component graph was not acyclic after SCC condensation.");

        bool Solve(uint[] own, int index)
        {
            for (var pass = 0; pass < MaxPasses; ++pass)
            {
                var changed = false;
                foreach (var address in own)
                {
                    var refined = refine(address);
                    if (!fitsBudget(refined)) return false;
                    if (EqualityComparer<TContract>.Default.Equals(contracts[address], refined)) continue;
                    contracts[address] = refined;
                    changed = true;
                }
                if (!changed) return true;
            }
            throw new InvalidOperationException($"State-free ABI signatures did not converge for component {index}.");
        }
    }
}
