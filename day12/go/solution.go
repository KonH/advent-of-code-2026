package main

// Day 12: Unfathomable Workshop.
//
// The map is room "T" expanded recursively eight times and then built from mundane rooms, each with one door in
// the middle of every wall. A recursively expanded block also has its doors exactly in the middle of its sides, so
// every room type gets a 4x4 door-to-door distance matrix per level: level 0 by BFS inside the mundane diagram,
// level k by Dijkstra over the n x n grid of sub-blocks (node = sub-block + side) using the level k-1 matrices
// and one step per doorway. The answer is the root's left-door -> right-door distance after 1 + 8 levels.

import (
	"container/heap"
	"strings"
)

// Side indices of a door.
const (
	Top = iota
	Bottom
	Left
	Right
)

const (
	inf        = int64(1) << 62
	root       = 'T'
	expansions = 8
)

// step[side] = row step, column step and the side of the neighbour that faces us.
var step = [4][3]int{{-1, 0, Bottom}, {1, 0, Top}, {0, -1, Right}, {0, 1, Left}}

// Room is one room type: its recursive grid of names and its mundane wall diagram.
type Room struct {
	Names []string
	Walls []string
}

// Input maps room names to rooms.
type Input map[byte]Room

// Matrix holds door-to-door distances (inf = not connected).
type Matrix [4][4]int64

// Parse reads the "Room "X":" blocks: n lines of names, then n lines of walls.
func Parse(text string) Input {
	rooms := Input{}
	var name byte
	var grid []string
	flush := func() {
		if grid != nil {
			n := len(grid) / 2
			rooms[name] = Room{grid[:n], grid[n:]}
		}
	}
	for _, line := range strings.Split(text, "\n") {
		line = strings.TrimSpace(line)
		switch {
		case strings.HasPrefix(line, `Room "`):
			flush()
			name, grid = line[6], []string{}
		case line != "":
			grid = append(grid, line)
		}
	}
	flush()
	return rooms
}

func doorCells(n int) [4][2]int {
	m := n / 2
	return [4][2]int{{0, m}, {n - 1, m}, {m, 0}, {m, n - 1}}
}

// MundaneDistances runs a BFS from every door cell of a wall diagram.
func MundaneDistances(walls []string) Matrix {
	n := len(walls)
	doors := doorCells(n)
	var out Matrix
	for a, start := range doors {
		dist := make([]int64, n*n)
		for i := range dist {
			dist[i] = inf
		}
		dist[start[0]*n+start[1]] = 0
		queue := [][2]int{start}
		for len(queue) > 0 {
			c := queue[0]
			queue = queue[1:]
			for _, d := range [4][2]int{{1, 0}, {-1, 0}, {0, 1}, {0, -1}} {
				y, x := c[0]+d[0], c[1]+d[1]
				if y >= 0 && y < n && x >= 0 && x < n && walls[y][x] == '.' && dist[y*n+x] == inf {
					dist[y*n+x] = dist[c[0]*n+c[1]] + 1
					queue = append(queue, [2]int{y, x})
				}
			}
		}
		for b, d := range doors {
			out[a][b] = dist[d[0]*n+d[1]]
		}
	}
	return out
}

type item struct {
	dist int64
	node int // (i*n + j)*4 + side
}

type pq []item

func (q pq) Len() int           { return len(q) }
func (q pq) Less(a, b int) bool { return q[a].dist < q[b].dist }
func (q pq) Swap(a, b int)      { q[a], q[b] = q[b], q[a] }
func (q *pq) Push(x any)        { *q = append(*q, x.(item)) }
func (q *pq) Pop() any {
	old := *q
	it := old[len(old)-1]
	*q = old[:len(old)-1]
	return it
}

// Expand computes the door matrix of a block whose sub-blocks have the matrices in dist.
func Expand(names []string, dist map[byte]Matrix) Matrix {
	n, m := len(names), len(names)/2
	entry := [4]int{(0*n+m)*4 + Top, ((n-1)*n+m)*4 + Bottom, (m*n+0)*4 + Left, (m*n+n-1)*4 + Right}
	var out Matrix
	best := make([]int64, n*n*4)
	for a, source := range entry {
		for i := range best {
			best[i] = inf
		}
		best[source] = 0
		q := &pq{{0, source}}
		for q.Len() > 0 {
			cur := heap.Pop(q).(item)
			if cur.dist > best[cur.node] {
				continue
			}
			cell, side := cur.node/4, cur.node%4
			i, j := cell/n, cell%n
			relax := func(node int, d int64) {
				if d < best[node] {
					best[node] = d
					heap.Push(q, item{d, node})
				}
			}
			inner := dist[names[i][j]][side]
			for other := range 4 {
				if other != side && inner[other] < inf {
					relax(cell*4+other, cur.dist+inner[other])
				}
			}
			s := step[side]
			if ni, nj := i+s[0], j+s[1]; ni >= 0 && ni < n && nj >= 0 && nj < n {
				relax((ni*n+nj)*4+s[2], cur.dist+1)
			}
		}
		for b, target := range entry {
			out[a][b] = best[target]
		}
	}
	return out
}

// Solve returns the fewest steps across the map after the given number of recursive expansions (-1 if none).
func Solve(in Input, expansions int) int64 {
	dist := make(map[byte]Matrix, len(in))
	for name, room := range in {
		dist[name] = MundaneDistances(room.Walls)
	}
	for range expansions + 1 { // +1: the root itself is deployed in recursive mode
		next := make(map[byte]Matrix, len(in))
		for name, room := range in {
			next[name] = Expand(room.Names, dist)
		}
		dist = next
	}
	if d := dist[root][Left][Right]; d < inf {
		return d
	}
	return -1
}

// Part1 solves part 1.
func Part1(in Input) int64 { return Solve(in, expansions) }

// Part2: day 12 has no second puzzle (the last star is awarded for all the others).
func Part2(in Input) int64 { return 0 }
