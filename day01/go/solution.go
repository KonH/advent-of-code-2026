package main

import (
	"cmp"
	"maps"
	"slices"
	"strconv"
	"strings"
)

// Input is the list of container IDs in file order.
type Input []int

// Parse reads one integer ID per line.
func Parse(text string) Input {
	fields := strings.Fields(text)
	ids := make(Input, 0, len(fields))
	for _, f := range fields {
		v, err := strconv.Atoi(f)
		if err != nil {
			panic(err)
		}
		ids = append(ids, v)
	}
	return ids
}

// Part1 multiplies the three most frequent IDs.
func Part1(ids Input) int64 { return productOfThree(ids, -1) }

// Part2 multiplies the three least frequent IDs.
func Part2(ids Input) int64 { return productOfThree(ids, +1) }

// productOfThree ranks IDs by count (order=+1 ascending, -1 descending; ties by smaller ID)
// and multiplies the first three.
func productOfThree(ids Input, order int) int64 {
	counts := make(map[int]int, len(ids))
	for _, id := range ids {
		counts[id]++
	}
	keys := slices.SortedFunc(maps.Keys(counts), func(a, b int) int {
		return cmp.Or(order*cmp.Compare(counts[a], counts[b]), cmp.Compare(a, b))
	})
	product := int64(1)
	for _, k := range keys[:3] {
		product *= int64(k)
	}
	return product
}
