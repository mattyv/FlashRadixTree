use flash_radix_tree::FlashRadixTree;
use flash_radix_tree_walk::FlashRadixTree as WalkTree;
use std::collections::BTreeMap;
use std::process::exit;

fn fatal(message: &str) -> ! {
    eprintln!("fuzz: {message}");
    exit(1);
}

struct Rng(u64);
impl Rng {
    fn next(&mut self) -> u64 {
        self.0 = self.0.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        self.0 >> 33
    }
}

fn key(rng: &mut Rng, alphabet: u64, max_len: u64) -> Vec<u8> {
    let len = rng.next() % (max_len + 1);
    let mut k = Vec::new();
    for _ in 0..len {
        let b = rng.next() % alphabet;
        // include bytes >= 0x80 to test unsigned order
        k.push(if b == 0 { 0xF0u8 } else { b'a' + (b as u8) });
    }
    k
}

fn check_tree(tree: &FlashRadixTree<u64>, model: &BTreeMap<Vec<u8>, u64>, step: u64) {
    if tree.len() != model.len() {
        fatal(&format!("len differs at step {step}"));
    }
    if tree.is_empty() != model.is_empty() {
        fatal("is_empty differs");
    }
    let mut words = tree.words();
    let mut n = 0usize;
    for (k, v) in model.iter() {
        match words.next() {
            Some(cv) => {
                if words.key().as_slice() != k.as_slice() || cv != v {
                    fatal(&format!("iteration differs at step {step} item {n}"));
                }
            }
            None => fatal(&format!("iteration short at step {step}")),
        }
        n += 1;
    }
    if words.next().is_some() || words.next().is_some() {
        fatal(&format!("iteration long at step {step}"));
    }
    for (k, v) in model.iter() {
        if tree.find_exact(k) != Some(v) {
            fatal(&format!("find_exact present differs at step {step}"));
        }
        if tree.get_prefix(k) != Some(v) {
            fatal(&format!("get_prefix present differs at step {step}"));
        }
    }
}

fn run_tree() {
    let mut total = 0u64;
    for seed in 0..300u64 {
        let mut rng = Rng(seed * 7919 + 1);
        let alphabet = 2 + seed % 3;
        let max_len = 1 + seed % 7;
        let mut tree: FlashRadixTree<u64> = FlashRadixTree::new();
        let mut model: BTreeMap<Vec<u8>, u64> = BTreeMap::new();
        for step in 0..400u64 {
            let k = key(&mut rng, alphabet, max_len);
            let op = rng.next() % 10;
            if op < 4 {
                let expect = !k.is_empty() && !model.contains_key(&k);
                let got = tree.insert(&k, step);
                if got != expect {
                    fatal(&format!("insert result differs seed {seed} step {step}"));
                }
                if expect {
                    model.insert(k.clone(), step);
                }
            } else if op < 8 {
                let expect = model.remove(&k).is_some();
                if tree.erase(&k) != expect {
                    fatal(&format!("erase result differs seed {seed} step {step}"));
                }
            } else {
                if tree.find_exact(&k) != model.get(&k) {
                    fatal(&format!("find_exact differs seed {seed} step {step}"));
                }
                // absent keys: must not crash; result must be a stored value or None
                let got = tree.get_prefix(&k);
                match model.get(&k) {
                    Some(v) => if got != Some(v) { fatal("get_prefix present differs"); },
                    None => if let Some(v) = got {
                        if !model.values().any(|x| x == v) { fatal("get_prefix returned a value not stored"); }
                    },
                }
            }
            if step % 16 == 0 {
                check_tree(&tree, &model, step);
            }
            total += 1;
        }
        check_tree(&tree, &model, 9999);
        // erase all, in model order
        let keys: Vec<Vec<u8>> = model.keys().cloned().collect();
        for k in &keys {
            if !tree.erase(k) { fatal("final erase failed"); }
        }
        if !tree.is_empty() || tree.words().next().is_some() { fatal("not empty at end"); }
    }
    println!("fuzz tree ok {total} ops");
}

// `clear` at random points: the cleared tree must answer like an empty one, and `insert` must bring it back.
fn run_clear() {
    let mut total = 0u64;
    for seed in 0..100u64 {
        let mut rng = Rng(seed * 104729 + 7);
        let alphabet = 2 + seed % 3;
        let max_len = 1 + seed % 7;
        let mut tree: FlashRadixTree<u64> = FlashRadixTree::new();
        let mut model: BTreeMap<Vec<u8>, u64> = BTreeMap::new();
        for step in 0..400u64 {
            let k = key(&mut rng, alphabet, max_len);
            let op = rng.next() % 20;
            if op == 0 {
                tree.clear();
                model.clear();
                // Every member on a tree with no root.
                if tree.len() != 0 || !tree.is_empty() { fatal("cleared tree has a size"); }
                if tree.find_exact(&k).is_some() || tree.get_prefix(&k).is_some() { fatal("cleared tree found a key"); }
                if tree.erase(&k) { fatal("cleared tree erased a key"); }
                if tree.words().next().is_some() { fatal("cleared tree has a word"); }
                if seed % 2 == 0 { tree.clear(); }
            } else if op < 10 {
                let expect = !k.is_empty() && !model.contains_key(&k);
                if tree.insert(&k, step) != expect {
                    fatal(&format!("insert result differs after clear, seed {seed} step {step}"));
                }
                if expect { model.insert(k.clone(), step); }
            } else if op < 16 {
                let expect = model.remove(&k).is_some();
                if tree.erase(&k) != expect {
                    fatal(&format!("erase result differs after clear, seed {seed} step {step}"));
                }
            } else if tree.find_exact(&k) != model.get(&k) {
                fatal(&format!("find_exact differs after clear, seed {seed} step {step}"));
            }
            if step % 16 == 0 { check_tree(&tree, &model, step); }
            total += 1;
        }
        check_tree(&tree, &model, 9999);
        // Half the trees are dropped cleared, half with their entries.
        if seed % 2 == 1 { tree.clear(); }
    }
    println!("fuzz clear ok {total} ops");
}

fn check_walk(tree: &WalkTree<u64>, model: &BTreeMap<Vec<u8>, u64>, step: u64) {
    if tree.len() != model.len() {
        fatal(&format!("len differs at step {step}"));
    }
    if tree.is_empty() != model.is_empty() {
        fatal("is_empty differs");
    }
    let mut cursor = tree.cursor();
    let mut values = tree.values();
    let mut n = 0usize;
    for (k, v) in model.iter() {
        match (cursor.next(), values.next()) {
            (Some((ck, cv)), Some(vv)) => {
                if ck != k.as_slice() || cv != v || vv != v {
                    fatal(&format!("iteration differs at step {step} item {n}"));
                }
            }
            _ => fatal(&format!("iteration short at step {step}")),
        }
        n += 1;
    }
    if cursor.next().is_some() || cursor.next().is_some() || values.next().is_some() {
        fatal(&format!("iteration long at step {step}"));
    }
    for (k, v) in model.iter() {
        if tree.find_exact(k) != Some(v) {
            fatal(&format!("find_exact present differs at step {step}"));
        }
        if tree.get_prefix(k) != Some(v) {
            fatal(&format!("get_prefix present differs at step {step}"));
        }
    }
}

fn run_walk() {
    let mut total = 0u64;
    for seed in 0..300u64 {
        let mut rng = Rng(seed * 7919 + 1);
        let alphabet = 2 + seed % 3;
        let max_len = 1 + seed % 7;
        let mut tree: WalkTree<u64> = WalkTree::new();
        let mut model: BTreeMap<Vec<u8>, u64> = BTreeMap::new();
        for step in 0..400u64 {
            let k = key(&mut rng, alphabet, max_len);
            let op = rng.next() % 10;
            if op < 4 {
                let expect = !k.is_empty() && !model.contains_key(&k);
                let got = tree.insert(&k, step);
                if got != expect {
                    fatal(&format!("insert result differs seed {seed} step {step}"));
                }
                if expect {
                    model.insert(k.clone(), step);
                }
            } else if op < 8 {
                let expect = model.remove(&k).is_some();
                if tree.erase(&k) != expect {
                    fatal(&format!("erase result differs seed {seed} step {step}"));
                }
            } else {
                if tree.find_exact(&k) != model.get(&k) {
                    fatal(&format!("find_exact differs seed {seed} step {step}"));
                }
                // absent keys: must not crash; result must be a stored value or None
                let got = tree.get_prefix(&k);
                match model.get(&k) {
                    Some(v) => if got != Some(v) { fatal("get_prefix present differs"); },
                    None => if let Some(v) = got {
                        if !model.values().any(|x| x == v) { fatal("get_prefix returned a value not stored"); }
                    },
                }
            }
            if step % 16 == 0 {
                check_walk(&tree, &model, step);
            }
            total += 1;
        }
        check_walk(&tree, &model, 9999);
        // erase all, in model order
        let keys: Vec<Vec<u8>> = model.keys().cloned().collect();
        for k in &keys {
            if !tree.erase(k) { fatal("final erase failed"); }
        }
        if !tree.is_empty() || tree.cursor().next().is_some() { fatal("not empty at end"); }
    }
    println!("fuzz walk ok {total} ops");
}

fn main() {
    run_tree();
    run_clear();
    run_walk();
}
