package main

// Input is the list of container IDs in file order.
type Input []int

// maxDense is the largest (max−min) span for which counts are stored in a
// contiguous slice rather than a map. 1_000_000 ints is 8 MiB, cheap at these sizes;
// wider (or negative) ID ranges fall back to a map.
const maxDense = 1_000_000

type entry struct {
	id, count int
}

// Parse scans the text as bytes and accumulates each integer in place,
// without splitting into strings or calling strconv.
func Parse(text string) Input {
	ids := make(Input, 0, len(text)/4)
	i, n := 0, len(text)
	for i < n {
		for i < n && (text[i] < '0' || text[i] > '9') {
			i++
		}
		if i >= n {
			break
		}
		v := 0
		for i < n && text[i] >= '0' && text[i] <= '9' {
			v = v*10 + int(text[i]-'0')
			i++
		}
		ids = append(ids, v)
	}
	return ids
}

// Part1 multiplies the three most frequent IDs.
func Part1(ids Input) int64 { return productOfThree(ids, true) }

// Part2 multiplies the three least frequent IDs.
func Part2(ids Input) int64 { return productOfThree(ids, false) }

// productOfThree counts IDs, keeps the three best in one linear pass (no full sort),
// and multiplies them. Ties are broken by the smaller ID.
func productOfThree(ids Input, most bool) int64 {
	return pickProduct(tally(ids), most)
}

// tally returns (id, count) pairs. When the ID span is small and non-negative a
// dense slice is used; otherwise a map. The map path still materialises a slice
// of pairs so the ranking step never does map lookups in a comparator.
func tally(ids Input) []entry {
	if len(ids) == 0 {
		return nil
	}
	lo, hi := ids[0], ids[0]
	for _, id := range ids[1:] {
		if id < lo {
			lo = id
		}
		if id > hi {
			hi = id
		}
	}
	if lo >= 0 && hi-lo <= maxDense {
		counts := make([]int, hi-lo+1)
		for _, id := range ids {
			counts[id-lo]++
		}
		entries := make([]entry, 0, 64)
		for i, c := range counts {
			if c > 0 {
				entries = append(entries, entry{id: lo + i, count: c})
			}
		}
		return entries
	}
	counts := make(map[int]int, len(ids))
	for _, id := range ids {
		counts[id]++
	}
	entries := make([]entry, 0, len(counts))
	for id, c := range counts {
		entries = append(entries, entry{id: id, count: c})
	}
	return entries
}

// pickProduct keeps the three best entries with an insertion into a 3-slot list
// (O(n) in the number of distinct IDs). most=true ranks by descending count.
func pickProduct(entries []entry, most bool) int64 {
	var best [3]entry
	n := 0
	better := func(a, b entry) bool {
		if a.count != b.count {
			if most {
				return a.count > b.count
			}
			return a.count < b.count
		}
		return a.id < b.id
	}
	for _, e := range entries {
		if n < 3 || better(e, best[n-1]) {
			i := n
			if i > 2 {
				i = 2
			}
			for i > 0 && better(e, best[i-1]) {
				if i < 3 {
					best[i] = best[i-1]
				}
				i--
			}
			best[i] = e
			if n < 3 {
				n++
			}
		}
	}
	product := int64(1)
	for _, e := range best[:n] {
		product *= int64(e.id)
	}
	return product
}
