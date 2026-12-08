package main

// Input is the parsed puzzle input. TODO: describe it.
type Input []byte

// Answer is the type returned by Part1 and Part2; fold feeds it into the benchmark's anti-optimisation sink.
type Answer = int64

func fold(a Answer) int64 { return a }

// Parse TODO.
func Parse(data []byte) Input { return Input(data) }

// Part1 solves part 1.
func Part1(in Input) Answer { return 0 }

// Part2 solves part 2.
func Part2(in Input) Answer { return 0 }
