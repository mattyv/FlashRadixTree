# find_exact's functional contract: contract negatives and code mutations. Each must be refused.
import sys; import os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from mut import mut
L='flash_radix_tree/src/lib.rt'; T='flash_radix_tree/specs/Tree.antt'; M='flash_radix_tree/specs/Model.antt'
c='flash_radix_tree'; sv=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','results','mutations_find')
FE="            → elim result [ Some it ↦ Some it.now | None ↦ None ] ≡ specs.model.lookup key.now es\n"
N=[
("NEGATIVE a cleared tree may stand for any entries", T, "      ((root.address ≡ 0) × (first.address ≡ 0) × (ms ≡ []) × (es ≡ [])) ⊎ Stands root first ms es", "      ((root.address ≡ 0) × (first.address ≡ 0) × (ms ≡ [])) ⊎ Stands root first ms es"),
("NEGATIVE find_exact always misses", L, FE, "            → elim result [ Some it ↦ Some it.now | None ↦ None ] ≡ None\n"),
("NEGATIVE find_exact finds whenever the tree has the key or not: result is lookup of the empty key", L, FE, "            → elim result [ Some it ↦ Some it.now | None ↦ None ] ≡ specs.model.lookup [] es\n"),
("NEGATIVE Represents without sorted entries", T, "      × Listed (heap ms) key order es × Ascending es\n\n  -- What a caller sees", "      × Listed (heap ms) key order es × (es ≡ es)\n\n  -- What a caller sees"),
("NEGATIVE Represents without the root having no value", T, "      × ((re : Entry (TreeNode V)) → heap ms root.address ≡ some re → re.value.value ≡ none)\n      × AreSorted (heap ms)\n      × WordList", "      × AreSorted (heap ms)\n      × WordList"),
("NEGATIVE Represents without sorted child maps", T, "      × AreSorted (heap ms)\n      × WordList", "      × (root ≡ root)\n      × WordList"),
("NEGATIVE Represents without Threaded (a word node may be missing from the list)", T, "      × WordList ms first order × Threaded (heap ms) order 0\n      × Listed (heap ms) key order es × Ascending es\n\n  -- What a caller", "      × WordList ms first order × (root ≡ root)\n      × Listed (heap ms) key order es × Ascending es\n\n  -- What a caller"),
("find_exact: returns the value without comparing the edge to the rest of the key", L, "            } else if node.value.is_some() && remaining == edge {\n                return node.value.as_ref();\n            } else if key.len() > seen + edge.len() {\n                // Look below, for the next possible edge.", "            } else if node.value.is_some() {\n                return node.value.as_ref();\n            } else if key.len() > seen + edge.len() {\n                // Look below, for the next possible edge."),
("find_exact: does not check that the rest of the key starts with the edge", L, "            if !remaining.starts_with(edge) {\n                return None;\n            } else if node.value.is_some() && remaining == edge {", "            if false {\n                return None;\n            } else if node.value.is_some() && remaining == edge {"),
("find_exact: looks up the first byte again instead of the next", L, "                key_prefix = key[seen];\n                remaining = &key[seen..];", "                key_prefix = key[0];\n                remaining = &key[seen..];"),
("find_exact: misses when the key is one byte", L, "        if key.is_empty() {\n            return None;\n        }\n        let mut current = self.root;\n        let mut key_prefix = key[0];\n        let mut remaining = key;", "        if key.len() <= 1 {\n            return None;\n        }\n        let mut current = self.root;\n        let mut key_prefix = key[0];\n        let mut remaining = key;"),
]
only=sys.argv[1:]
for n,f,o,w in N:
    if only and not any(x in n for x in only): continue
    mut(n,f,o,w,crate=c,save=sv)
