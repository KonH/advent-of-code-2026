namespace AoC2026.Day01;

public static class Solution
{
    /// <summary>One container ID per line.</summary>
    public static int[] Parse(string text) =>
        text.Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries)
            .Select(int.Parse)
            .ToArray();

    /// <summary>Product of the three most frequent IDs.</summary>
    public static long Part1(int[] ids) => ProductOfThree(ids.CountBy(id => id).OrderByDescending(kv => kv.Value));

    /// <summary>Product of the three least frequent IDs.</summary>
    public static long Part2(int[] ids) => ProductOfThree(ids.CountBy(id => id).OrderBy(kv => kv.Value));

    // Ties (not present in real inputs) are broken by the smaller ID to keep the result deterministic.
    private static long ProductOfThree(IOrderedEnumerable<KeyValuePair<int, int>> ranked) =>
        ranked.ThenBy(kv => kv.Key).Take(3).Aggregate(1L, (product, kv) => product * kv.Key);
}
