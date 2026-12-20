//! Benchmark harness for the Rattle FlashRadixTree, matching the C++ harness's output.
//!
//! bench -f <file> [-m mult] [-r passes] [-c cycles] [-i tree_exact|tree_prefix|walk_exact|walk_prefix|all] [-o first|sorted]
//!
//! The workload spec is the header comment of FlashRadixTree/bench/bench_linux.cpp. One line per phase on stdout:
//! `<impl> <phase> <n> <total_ns> <ns_per_op> <checksum>`. Errors go to stderr, with exit status 1.
//!
//! This is a `.rs` file, so it is in the Rust dialect and is unconfined (it prints). Build it with `--unproved`.

use flash_radix_tree::FlashRadixTree;
use flash_radix_tree_walk::FlashRadixTree as WalkTree;
use std::process::exit;
use std::time::Instant;

fn fatal(message: &str) -> ! {
    eprintln!("bench: {message}");
    exit(1);
}

struct Options {
    file: String,
    mult: usize,
    passes: usize,
    cycles: usize,
    sorted: bool,
    // which impls to run: tree_exact, tree_prefix, walk_exact, walk_prefix
    which: [bool; 4],
}

fn parse_args() -> Options {
    let mut file = None;
    let (mut mult, mut passes, mut cycles) = (1usize, 100usize, 1000usize);
    let mut sorted = false;
    let mut which = [true; 4];
    let mut args = std::env::args().skip(1);
    while let Some(flag) = args.next() {
        let value = match args.next() {
            Some(value) => value,
            None => fatal(&format!("{flag} needs a value")),
        };
        match flag.as_str() {
            "-f" => file = Some(value),
            "-m" => mult = value.parse().unwrap_or_else(|_| fatal("bad -m")),
            "-r" => passes = value.parse().unwrap_or_else(|_| fatal("bad -r")),
            "-c" => cycles = value.parse().unwrap_or_else(|_| fatal("bad -c")),
            "-o" => match value.as_str() {
                "first" => sorted = false,
                "sorted" => sorted = true,
                _ => fatal("-o takes first or sorted"),
            },
            "-i" => match value.as_str() {
                "exact" | "tree_exact" => which = [true, false, false, false],
                "prefix" | "tree_prefix" => which = [false, true, false, false],
                "walk_exact" => which = [false, false, true, false],
                "walk_prefix" => which = [false, false, false, true],
                "all" => which = [true; 4],
                _ => fatal("-i takes tree_exact (exact), tree_prefix (prefix), walk_exact, walk_prefix or all"),
            },
            _ => fatal(&format!("unknown option {flag}")),
        }
    }
    match file {
        Some(file) => Options { file, mult, passes, cycles, sorted, which },
        None => fatal("usage: bench -f <file> [-m mult] [-r passes] [-c cycles] [-i tree_exact|tree_prefix|walk_exact|walk_prefix|all] [-o first|sorted]"),
    }
}

/// The non-empty lines in file order, each with its trailing '\r' (one) removed and each byte repeated `mult` times.
fn load(path: &str, mult: usize) -> Vec<Vec<u8>> {
    let bytes = match std::fs::read(path) {
        Ok(bytes) => bytes,
        Err(error) => fatal(&format!("can't read {path}: {error}")),
    };
    let mut symbols = Vec::new();
    for line in bytes.split(|&byte| byte == b'\n') {
        let line = match line.last() {
            Some(&b'\r') => &line[..line.len() - 1],
            _ => line,
        };
        if line.is_empty() {
            continue;
        }
        let mut symbol = Vec::with_capacity(line.len() * mult);
        for &byte in line {
            for _ in 0..mult {
                symbol.push(byte);
            }
        }
        symbols.push(symbol);
    }
    symbols
}

fn now_ns() -> Instant {
    Instant::now()
}

fn fold(h: u64, v: u64) -> u64 {
    h.wrapping_mul(1000003).wrapping_add(v.wrapping_add(1))
}

fn report(name: &str, phase: &str, n: u64, total_ns: u64, checksum: u64) {
    let per_op = if n == 0 { 0.0 } else { total_ns as f64 / n as f64 };
    println!("{name} {phase} {n} {total_ns} {per_op:.2} {checksum}");
}

/// Runs the C++ harness's `run_impl` for one tree. `prefix_mode` picks `get_prefix` for the find phase and
/// `find_exact` otherwise. Returns (find sum, iterate checksum).
fn run_tree(name: &str, prefix_mode: bool, symbols: &[Vec<u8>], unique: &[Vec<u8>], passes: usize, cycles: usize) -> (u64, u64) {
    let mut tree: FlashRadixTree<u64> = FlashRadixTree::new();
    let count = unique.len();
    let (mut ins_ns, mut it_ns, mut er_ns, mut first_h) = (0u64, 0u64, 0u64, 0u64);

    for cycle in 0..cycles {
        let t0 = now_ns();
        for (index, key) in unique.iter().enumerate() {
            tree.insert(key, index as u64);
        }
        ins_ns += t0.elapsed().as_nanos() as u64;
        if tree.len() != count {
            fatal(&format!("{name}: size mismatch after insert"));
        }

        let (mut h, mut visited) = (0u64, 0usize);
        let t0 = now_ns();
        let mut words = tree.words();
        while let Some(&value) = words.next() {
            h = fold(h, value);
            visited = visited.wrapping_add(1);
        }
        it_ns += t0.elapsed().as_nanos() as u64;
        if visited != count {
            fatal(&format!("{name}: iterate count mismatch"));
        }
        if cycle == 0 {
            first_h = h;
            let mut words = tree.words();
            let mut previous: Vec<u8> = Vec::new();
            let mut first = true;
            while let Some(_) = words.next() {
                let key = words.key();
                if !first && key.as_slice() <= previous.as_slice() {
                    fatal(&format!("{name}: iteration order not strictly increasing"));
                }
                previous = key;
                first = false;
            }
        } else if h != first_h {
            fatal(&format!("{name}: iterate checksum differs between cycles"));
        }

        let t0 = now_ns();
        for key in unique {
            tree.erase(key);
        }
        er_ns += t0.elapsed().as_nanos() as u64;
        if !tree.is_empty() || tree.words().next().is_some() {
            fatal(&format!("{name}: not empty after erase"));
        }
    }

    // find phase: untimed insert, timed passes, untimed erase
    for (index, key) in unique.iter().enumerate() {
        tree.insert(key, index as u64);
    }
    if tree.len() != count {
        fatal(&format!("{name}: size mismatch after insert"));
    }
    let mut sum = 0u64;
    let mut misses = 0usize;
    let t0 = now_ns();
    if prefix_mode {
        for _ in 0..passes {
            for key in symbols {
                match tree.get_prefix(key) {
                    Some(&value) => sum = sum.wrapping_add(value),
                    None => misses = misses.wrapping_add(1),
                }
            }
        }
    } else {
        for _ in 0..passes {
            for key in symbols {
                match tree.find_exact(key) {
                    Some(&value) => sum = sum.wrapping_add(value),
                    None => misses = misses.wrapping_add(1),
                }
            }
        }
    }
    let find_ns = t0.elapsed().as_nanos() as u64;
    if misses != 0 {
        fatal(&format!("{name}: find miss"));
    }
    for key in unique {
        tree.erase(key);
    }
    if !tree.is_empty() {
        fatal(&format!("{name}: not empty after final erase"));
    }

    let n = (cycles * count) as u64;
    report(name, "insert", n, ins_ns, 0);
    report(name, "find", (passes * symbols.len()) as u64, find_ns, sum);
    report(name, "iterate", n, it_ns, first_h);
    report(name, "erase", n, er_ns, 0);
    (sum, first_h)
}


/// Runs the C++ harness's `run_impl` for one tree. `prefix_mode` picks `get_prefix` for the find phase and
/// `find_exact` otherwise. Returns (find sum, iterate checksum).
fn run_walk(name: &str, prefix_mode: bool, symbols: &[Vec<u8>], unique: &[Vec<u8>], passes: usize, cycles: usize) -> (u64, u64) {
    let mut tree: WalkTree<u64> = WalkTree::new();
    let count = unique.len();
    let (mut ins_ns, mut it_ns, mut er_ns, mut first_h) = (0u64, 0u64, 0u64, 0u64);

    for cycle in 0..cycles {
        let t0 = now_ns();
        for (index, key) in unique.iter().enumerate() {
            tree.insert(key, index as u64);
        }
        ins_ns += t0.elapsed().as_nanos() as u64;
        if tree.len() != count {
            fatal(&format!("{name}: size mismatch after insert"));
        }

        let (mut h, mut visited) = (0u64, 0usize);
        let t0 = now_ns();
        let mut values = tree.values();
        while let Some(&value) = values.next() {
            h = fold(h, value);
            visited = visited.wrapping_add(1);
        }
        it_ns += t0.elapsed().as_nanos() as u64;
        if visited != count {
            fatal(&format!("{name}: iterate count mismatch"));
        }
        if cycle == 0 {
            first_h = h;
            let mut cursor = tree.cursor();
            let mut previous: Vec<u8> = Vec::new();
            let mut first = true;
            while let Some((key, _)) = cursor.next() {
                if !first && key <= previous.as_slice() {
                    fatal(&format!("{name}: iteration order not strictly increasing"));
                }
                previous.clear();
                previous.extend_from_slice(key);
                first = false;
            }
        } else if h != first_h {
            fatal(&format!("{name}: iterate checksum differs between cycles"));
        }

        let t0 = now_ns();
        for key in unique {
            tree.erase(key);
        }
        er_ns += t0.elapsed().as_nanos() as u64;
        if !tree.is_empty() || tree.cursor().next().is_some() {
            fatal(&format!("{name}: not empty after erase"));
        }
    }

    // find phase: untimed insert, timed passes, untimed erase
    for (index, key) in unique.iter().enumerate() {
        tree.insert(key, index as u64);
    }
    if tree.len() != count {
        fatal(&format!("{name}: size mismatch after insert"));
    }
    let mut sum = 0u64;
    let mut misses = 0usize;
    let t0 = now_ns();
    if prefix_mode {
        for _ in 0..passes {
            for key in symbols {
                match tree.get_prefix(key) {
                    Some(&value) => sum = sum.wrapping_add(value),
                    None => misses = misses.wrapping_add(1),
                }
            }
        }
    } else {
        for _ in 0..passes {
            for key in symbols {
                match tree.find_exact(key) {
                    Some(&value) => sum = sum.wrapping_add(value),
                    None => misses = misses.wrapping_add(1),
                }
            }
        }
    }
    let find_ns = t0.elapsed().as_nanos() as u64;
    if misses != 0 {
        fatal(&format!("{name}: find miss"));
    }
    for key in unique {
        tree.erase(key);
    }
    if !tree.is_empty() {
        fatal(&format!("{name}: not empty after final erase"));
    }

    let n = (cycles * count) as u64;
    report(name, "insert", n, ins_ns, 0);
    report(name, "find", (passes * symbols.len()) as u64, find_ns, sum);
    report(name, "iterate", n, it_ns, first_h);
    report(name, "erase", n, er_ns, 0);
    (sum, first_h)
}

fn main() {
    let options = parse_args();
    if options.mult < 1 || options.cycles < 1 {
        fatal("-m and -c must be at least 1");
    }
    let symbols = load(&options.file, options.mult);
    if symbols.is_empty() {
        fatal("no keys loaded");
    }
    // The distinct keys, in order of first appearance, or sorted bytewise. A key's value is its index here.
    let mut unique: Vec<Vec<u8>> = Vec::new();
    {
        let mut seen: std::collections::HashSet<&[u8]> = std::collections::HashSet::new();
        for symbol in &symbols {
            if seen.insert(symbol.as_slice()) {
                unique.push(symbol.clone());
            }
        }
    }
    if options.sorted {
        unique.sort();
    }

    let mut results = Vec::new();
    if options.which[0] {
        results.push(run_tree("rt_tree_exact", false, &symbols, &unique, options.passes, options.cycles));
    }
    if options.which[1] {
        results.push(run_tree("rt_tree_prefix", true, &symbols, &unique, options.passes, options.cycles));
    }
    if options.which[2] {
        results.push(run_walk("rt_walk_exact", false, &symbols, &unique, options.passes, options.cycles));
    }
    if options.which[3] {
        results.push(run_walk("rt_walk_prefix", true, &symbols, &unique, options.passes, options.cycles));
    }
    for result in &results {
        if *result != results[0] {
            eprintln!("checksum mismatch between implementations");
            exit(1);
        }
    }
}
