using System;
using System.Collections.Generic;
using System.Text;
using Translator.Core.Analysis.Representation;
using Translator.Core.Ir;
using Translator.Core.Representation;

namespace Translator.Core.CodeGen;

/// <summary>
/// A packed pair holds two singles, but ps0 of a guest FPR is a full double. A paired instruction that
/// reads the result of double arithmetic must use all its bits (the C operand is rounded to 25 bits, the
/// others not at all), so narrowing the operand to float first can be off by one ulp. This tracks, inside
/// one block, which registers hold such a double and evaluates lane 0 from it.
/// Doubles that cross a block boundary are not tracked: tools/check_wide_paired.py reports those.
/// </summary>
public sealed partial class CxxLinearCodeGenerator
{
    /// <summary>FPR number to the expression of its full ps0; empty when the register itself holds it.</summary>
    [ThreadStatic]
    private static Dictionary<int, string>? _wideScalars;

    private static void ResetWideScalars() => (_wideScalars ??= new()).Clear();

    private static bool IsWideScalar(IrValue value) =>
        _wideScalars is { Count: > 0 } wide && KnownSingleFprBit(value.RegisterName) is >= 0 and var bit && wide.ContainsKey(bit);

    /// <summary>The full ps0 of a register whose packed pair only has it narrowed to float, else null.</summary>
    private static string? MovedWideScalar(IrValue value) =>
        IsWideScalar(value) && _wideScalars![KnownSingleFprBit(value.RegisterName)] is { Length: > 0 } name ? name : null;

    private static void TrackWideScalars(IrInstruction ins)
    {
        var wide = _wideScalars ??= new();
        switch (ins)
        {
            case IrAssign assign:
                Set(assign.Destination, Find(assign.Value));
                break;
            case IrBinary bin:
                Set(bin.Destination, bin.Op switch
                {
                    "add" or "sub" or "mul" or "fdiv" or "fsqrt" => string.Empty,
                    "fneg" or "fabs" => Find(bin.Left) is null ? null : string.Empty,
                    _ => null
                });
                break;
            case IrLoad load:
                Set(load.Destination, null);
                break;
            case IrResolvedLoad load:
                Set(load.Destination, null);
                break;
            case IrResolvedPsqLoad load:
                Set(load.Destination, null);
                break;
            case IrResolvedLoadPair pair:
                Set(pair.FirstDestination, null);
                Set(pair.SecondDestination, null);
                break;
            case IrIndirectCall:
                wide.Clear();
                break;
            case IrCall call when IsGuestCallTarget(call.Target):
                wide.Clear();
                break;
            case IrCall call when !string.IsNullOrWhiteSpace(call.Destination):
                switch (call.Target.ToUpperInvariant())
                {
                    case "PPC_FMADD" or "PPC_FMSUB" or "PPC_FNMADD" or "PPC_FNMSUB" or "PPC_FRSQRTE" or "PPC_FSQRT":
                        Set(call.Destination, string.Empty);
                        break;
                    case "PPC_FSEL":
                        Set(call.Destination, IsWideScalar(call.Arguments[1]) || IsWideScalar(call.Arguments[2]) ? string.Empty : null);
                        break;
                    case "PPC_PSSEL" or "PPC_PSMR" or "PPC_PSNEG" or "PPC_PSABS" or "PPC_PSNABS" when _wideMoveResult is not null:
                        Set(call.Destination, _wideMoveResult);
                        break;
                    default:
                        Set(call.Destination, null);
                        break;
                }
                break;
        }
        _wideMoveResult = null;

        string? Find(IrValue value) =>
            KnownSingleFprBit(value.RegisterName) is >= 0 and var bit && wide.TryGetValue(bit, out var expression) ? expression : null;

        void Set(string? destination, string? expression)
        {
            var bit = KnownSingleFprBit(destination);
            if (bit < 0) return;
            if (expression is null) wide.Remove(bit);
            else wide[bit] = expression;
        }
    }

    /// <summary>Name of the full ps0 that the ps move just emitted produced.</summary>
    [ThreadStatic]
    private static string? _wideMoveResult;

    private static bool TryEmitWidePaired(
        IrCall call,
        StringBuilder sb,
        string pad,
        RepresentationEnvironment types,
        IReadOnlyDictionary<string, bool> localPaired)
    {
        var target = call.Target.ToUpperInvariant();
        if (!target.StartsWith("PPC_PS", StringComparison.Ordinal) || string.IsNullOrWhiteSpace(call.Destination))
            return false;
        var any = false;
        foreach (var argument in call.Arguments) any |= IsWideScalar(argument);
        if (!any) return false;
        if (target.EndsWith("NONI", StringComparison.Ordinal)) target = target[..^4];

        string Pair(int index) => ToPairedFloatExpression(call.Arguments[index], types, localPaired);
        string Ps0(int index)
        {
            var value = call.Arguments[index];
            if (!IsWideScalar(value)) return $"PPC_PsToScalarInline({Pair(index)})";
            var known = _wideScalars![KnownSingleFprBit(value.RegisterName)];
            return known.Length != 0 ? known : ToExpression(value, types);
        }
        string Ps1(int index) => $"static_cast<double>(PpcGetPs1Inline({Pair(index)}))";

        // Moves keep every bit of ps0.
        var moved = target switch
        {
            "PPC_PSSEL" => $"({Ps0(1)} >= -0.0 ? {Ps0(0)} : {Ps0(2)})",
            "PPC_PSMR" => Ps0(0),
            "PPC_PSNEG" => $"(-{Ps0(0)})",
            "PPC_PSABS" => $"std::fabs({Ps0(0)})",
            "PPC_PSNABS" => $"(-std::fabs({Ps0(0)}))",
            _ => null
        };
        if (moved is not null)
        {
            var name = $"wide_ps0_{sb.Length}";
            var pair = target switch
            {
                "PPC_PSSEL" => $"PPC_PsSel({Pair(0)}, {Pair(1)}, {Pair(2)})",
                "PPC_PSMR" => Pair(0),
                "PPC_PSNEG" => $"PPC_PsNegInline({Pair(0)})",
                "PPC_PSABS" => $"PPC_PsAbsInline({Pair(0)})",
                _ => $"PPC_PsNabs({Pair(0)})"
            };
            sb.AppendLine($"{pad}const double {name} = {moved};");
            sb.AppendLine($"{pad}{PairedAssignment(call.Destination, $"PpcReplacePs0Inline({pair}, static_cast<float>({name}))", types)}");
            _wideMoveResult = name;
            return true;
        }

        string Fused(string helper, string a, string c, string b) => $"static_cast<float>({helper}({a}, {c}, {b}))";
        string Product(string a, string c) => $"static_cast<float>(PpcFmulsInline({a}, {c}))";
        (string Ps0, string Ps1)? both = target switch
        {
            "PPC_PSMULS0" => (Product(Ps0(0), Ps0(1)), Product(Ps1(0), Ps0(1))),
            "PPC_PSMADDS0" => (Fused("PpcFmaddsInline", Ps0(0), Ps0(1), Ps0(2)), Fused("PpcFmaddsInline", Ps1(0), Ps0(1), Ps1(2))),
            _ => null
        };
        if (both is { } lanes)
        {
            sb.AppendLine($"{pad}{PairedAssignment(call.Destination, $"PpcPackPairedInline({lanes.Ps0}, {lanes.Ps1})", types)}");
            return true;
        }

        var (inline, lane0) = target switch
        {
            "PPC_PSADD" => ($"PPC_PsAddInline({Pair(0)}, {Pair(1)})", $"PpcForceSingleValueInline({Ps0(0)} + {Ps0(1)})"),
            "PPC_PSSUB" => ($"PPC_PsSubInline({Pair(0)}, {Pair(1)})", $"PpcForceSingleValueInline({Ps0(0)} - {Ps0(1)})"),
            "PPC_PSDIV" => ($"PPC_PsDivInline({Pair(0)}, {Pair(1)})", $"PpcForceSingleValueInline({Ps0(0)} / {Ps0(1)})"),
            "PPC_PSMUL" => ($"PPC_PsMulInline({Pair(0)}, {Pair(1)})", Product(Ps0(0), Ps0(1))),
            "PPC_PSMULS1" => ($"PPC_PsMuls1Inline({Pair(0)}, {Pair(1)})", Product(Ps0(0), Ps1(1))),
            "PPC_PSMADD" => ($"PPC_PsMaddInline({Pair(0)}, {Pair(1)}, {Pair(2)})", Fused("PpcFmaddsInline", Ps0(0), Ps0(1), Ps0(2))),
            "PPC_PSMSUB" => ($"PPC_PsMsubInline({Pair(0)}, {Pair(1)}, {Pair(2)})", Fused("PpcFmsubsInline", Ps0(0), Ps0(1), Ps0(2))),
            "PPC_PSNMADD" => ($"PPC_PsNmaddInline({Pair(0)}, {Pair(1)}, {Pair(2)})", Fused("PpcFnmaddsInline", Ps0(0), Ps0(1), Ps0(2))),
            "PPC_PSNMSUB" => ($"PPC_PsNmsubInline({Pair(0)}, {Pair(1)}, {Pair(2)})", Fused("PpcFnmsubsInline", Ps0(0), Ps0(1), Ps0(2))),
            "PPC_PSMADDS1" => ($"PPC_PsMadds1Inline({Pair(0)}, {Pair(1)}, {Pair(2)})", Fused("PpcFmaddsInline", Ps0(0), Ps1(1), Ps0(2))),
            "PPC_PSRES" => ($"PPC_PsRes({Pair(0)})", $"static_cast<float>(PpcApproximateReciprocalInline({Ps0(0)}))"),
            "PPC_PSRSQRTE" => ($"PPC_PsRsqrte({Pair(0)})", $"static_cast<float>(PpcApproximateReciprocalSquareRootInline({Ps0(0)}))"),
            _ => (string.Empty, string.Empty)
        };
        if (inline.Length == 0) return false;
        sb.AppendLine($"{pad}{PairedAssignment(call.Destination, $"PpcReplacePs0Inline({inline}, {lane0})", types)}");
        return true;
    }
}
