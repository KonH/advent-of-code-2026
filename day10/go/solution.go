package main

import (
	"container/heap"
	"errors"
	"math"
	"math/bits"
	"strings"
)

// Day 10: Icy Expanse. Every region is a grid maze with robots (@) and shelters (S).
//
// Part 1: the cheapest way to bring one robot to one shelter is its shortest path (BFS); a region then needs the
// cheapest one-to-one assignment of robots to shelters, a dynamic programme over subsets of used shelters.
//
// Part 2 (broadcast): every robot is alone in its walled-off maze, so a region is a product of small deterministic
// automata. A* searches the joint state with the admissible heuristic "max over all robot pairs of the exact
// remaining distance of that pair alone", precomputed by reverse BFS over each pair's product state space.

const inf = math.MaxInt32

// Point is a (row, column) tile position.
type Point struct{ R, C int }

// Region is one maze with its robot and shelter positions.
type Region struct {
	Rows     []string
	Robots   []Point
	Shelters []Point
}

// Input is the list of regions.
type Input []Region

// Parse splits the input into blank-line separated regions.
func Parse(text string) Input {
	var regions Input
	for _, block := range strings.Split(strings.TrimSpace(text), "\n\n") {
		var reg Region
		for r, line := range strings.Split(block, "\n") {
			line = strings.TrimRight(line, "\r ")
			reg.Rows = append(reg.Rows, line)
			for c, ch := range line {
				switch ch {
				case '@':
					reg.Robots = append(reg.Robots, Point{r, c})
				case 'S':
					reg.Shelters = append(reg.Shelters, Point{r, c})
				}
			}
		}
		regions = append(regions, reg)
	}
	return regions
}

// bfs returns the number of moves from start to every tile (inf if unreachable), indexed [row][col].
func bfs(rows []string, start Point) [][]int {
	dist := make([][]int, len(rows))
	for r := range rows {
		dist[r] = make([]int, len(rows[r]))
		for c := range dist[r] {
			dist[r][c] = inf
		}
	}
	dist[start.R][start.C] = 0
	queue := []Point{start}
	for len(queue) > 0 {
		p := queue[0]
		queue = queue[1:]
		for _, n := range [4]Point{{p.R - 1, p.C}, {p.R + 1, p.C}, {p.R, p.C - 1}, {p.R, p.C + 1}} {
			if n.R < 0 || n.R >= len(rows) || n.C < 0 || n.C >= len(rows[n.R]) || rows[n.R][n.C] == '#' || dist[n.R][n.C] != inf {
				continue
			}
			dist[n.R][n.C] = dist[p.R][p.C] + 1
			queue = append(queue, n)
		}
	}
	return dist
}

// minAssignment is the minimum total cost of giving every robot (row) its own shelter (column).
func minAssignment(cost [][]int, shelters int) int {
	robots := len(cost)
	best := make([]int, 1<<shelters)
	for i := range best {
		best[i] = inf
	}
	best[0] = 0
	result := inf
	for mask := range best {
		i := bits.OnesCount(uint(mask))
		if best[mask] == inf {
			continue
		}
		if i == robots {
			result = min(result, best[mask])
			continue
		}
		for j := range shelters {
			if mask>>j&1 == 0 && cost[i][j] != inf {
				next := mask | 1<<j
				best[next] = min(best[next], best[mask]+cost[i][j])
			}
		}
	}
	return result
}

// RegionCost is the fewest instructions that bring every robot of a region into its own shelter.
func RegionCost(reg Region) int {
	cost := make([][]int, len(reg.Robots))
	for i, robot := range reg.Robots {
		dist := bfs(reg.Rows, robot)
		cost[i] = make([]int, len(reg.Shelters))
		for j, s := range reg.Shelters {
			cost[i][j] = dist[s.R][s.C]
		}
	}
	return minAssignment(cost, len(reg.Shelters))
}

// Part1 multiplies the per-region minimum instruction counts.
func Part1(in Input) int64 {
	product := int64(1)
	for _, reg := range in {
		product *= int64(RegionCost(reg))
	}
	return product
}

var dirs = [4]Point{{-1, 0}, {1, 0}, {0, -1}, {0, 1}}

// Maze is one robot's connected component: Moves[tile][dir] -> tile, start tile 0, Goal[tile] for shelters.
type Maze struct {
	Moves [][4]int
	Goal  []bool
}

// Mazes splits a region into the components of its robots (each robot must be alone in its component).
func Mazes(reg Region) ([]Maze, error) {
	owner := make(map[Point]int)
	shelter := make(map[Point]bool, len(reg.Shelters))
	for _, s := range reg.Shelters {
		shelter[s] = true
	}
	open := func(p Point) bool {
		return p.R >= 0 && p.R < len(reg.Rows) && p.C >= 0 && p.C < len(reg.Rows[p.R]) && reg.Rows[p.R][p.C] != '#'
	}
	mazes := make([]Maze, 0, len(reg.Robots))
	for k, robot := range reg.Robots {
		if _, taken := owner[robot]; taken {
			return nil, errors.New("two robots share one maze")
		}
		index := map[Point]int{robot: 0}
		tiles := []Point{robot}
		owner[robot] = k
		for q := 0; q < len(tiles); q++ {
			for _, d := range dirs {
				n := Point{tiles[q].R + d.R, tiles[q].C + d.C}
				if _, seen := index[n]; open(n) && !seen {
					index[n] = len(tiles)
					owner[n] = k
					tiles = append(tiles, n)
				}
			}
		}
		m := Maze{Moves: make([][4]int, len(tiles)), Goal: make([]bool, len(tiles))}
		for i, t := range tiles {
			m.Goal[i] = shelter[t]
			for d, dd := range dirs {
				if j, ok := index[Point{t.R + dd.R, t.C + dd.C}]; ok {
					m.Moves[i][d] = j
				} else {
					m.Moves[i][d] = i
				}
			}
		}
		mazes = append(mazes, m)
	}
	return mazes, nil
}

// PairDistances is the exact broadcast distance to a joint goal for robots a and b alone, per state x*len(b)+y.
func PairDistances(a, b Maze) []int32 {
	preds := func(m Maze) [4][][]int {
		var p [4][][]int
		for d := range p {
			p[d] = make([][]int, len(m.Moves))
		}
		for t, row := range m.Moves {
			for d, n := range row {
				p[d][n] = append(p[d][n], t)
			}
		}
		return p
	}
	pa, pb := preds(a), preds(b)
	nb := len(b.Moves)
	dist := make([]int32, len(a.Moves)*nb)
	for i := range dist {
		dist[i] = math.MaxInt32
	}
	var queue []int
	for x := range a.Moves {
		for y := range b.Moves {
			if a.Goal[x] && b.Goal[y] {
				dist[x*nb+y] = 0
				queue = append(queue, x*nb+y)
			}
		}
	}
	for q := 0; q < len(queue); q++ {
		x, y := queue[q]/nb, queue[q]%nb
		nd := dist[queue[q]] + 1
		for d := range 4 {
			for _, px := range pa[d][x] {
				for _, py := range pb[d][y] {
					if dist[px*nb+py] == math.MaxInt32 {
						dist[px*nb+py] = nd
						queue = append(queue, px*nb+py)
					}
				}
			}
		}
	}
	return dist
}

type node struct {
	f, g  int
	state string
}

type frontier []node

func (h frontier) Len() int           { return len(h) }
func (h frontier) Less(i, j int) bool { return h[i].f < h[j].f }
func (h frontier) Swap(i, j int)      { h[i], h[j] = h[j], h[i] }
func (h *frontier) Push(x any)        { *h = append(*h, x.(node)) }
func (h *frontier) Pop() any {
	old := *h
	x := old[len(old)-1]
	*h = old[:len(old)-1]
	return x
}

// BroadcastCost is the fewest broadcast instructions after which every robot of a region sits in a shelter.
func BroadcastCost(reg Region) (int, error) {
	mazes, err := Mazes(reg)
	if err != nil || len(mazes) == 0 {
		return 0, err
	}
	type pair struct {
		i, j, nb int
		dist     []int32
	}
	var pairs []pair
	for i := range mazes {
		for j := i + 1; j < len(mazes); j++ {
			pairs = append(pairs, pair{i, j, len(mazes[j].Moves), PairDistances(mazes[i], mazes[j])})
		}
	}
	if len(pairs) == 0 { // a single robot: pair it with itself
		pairs = append(pairs, pair{0, 0, len(mazes[0].Moves), PairDistances(mazes[0], mazes[0])})
	}
	// a joint state is one position per robot, packed as 16-bit values into a string (usable as a map key)
	h := func(s []uint16) int {
		best := 0
		for _, p := range pairs {
			best = max(best, int(p.dist[int(s[p.i])*p.nb+int(s[p.j])]))
		}
		return best
	}
	pack := func(s []uint16) string {
		b := make([]byte, 2*len(s))
		for i, v := range s {
			b[2*i], b[2*i+1] = byte(v), byte(v>>8)
		}
		return string(b)
	}
	start := make([]uint16, len(mazes))
	best := map[string]int{pack(start): 0}
	open := &frontier{{h(start), 0, pack(start)}}
	cur, next := make([]uint16, len(mazes)), make([]uint16, len(mazes))
	for open.Len() > 0 {
		n := heap.Pop(open).(node)
		if n.g > best[n.state] {
			continue
		}
		done := true
		for i := range cur {
			cur[i] = uint16(n.state[2*i]) | uint16(n.state[2*i+1])<<8
			done = done && mazes[i].Goal[cur[i]]
		}
		if done {
			return n.g, nil
		}
		for d := range 4 {
			for i, m := range mazes {
				next[i] = uint16(m.Moves[cur[i]][d])
			}
			key := pack(next)
			if g, seen := best[key]; seen && g <= n.g+1 {
				continue
			}
			if hv := h(next); hv != math.MaxInt32 {
				best[key] = n.g + 1
				heap.Push(open, node{n.g + 1 + hv, n.g + 1, key})
			}
		}
	}
	return 0, errors.New("the robots can never all be in shelters at once")
}

// Part2 multiplies the per-region minimum broadcast instruction counts.
func Part2(in Input) int64 {
	product := int64(1)
	for _, reg := range in {
		cost, err := BroadcastCost(reg)
		if err != nil {
			panic(err)
		}
		product *= int64(cost)
	}
	return product
}
